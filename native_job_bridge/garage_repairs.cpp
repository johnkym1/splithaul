// SplitHaul integration of Service At Garage (MIT, Copyright 2026 PicSoul).
// Upstream sources and notices are retained under vendor/service_at_garage.
#define GT_ENABLE_GARAGE_REPAIRS
#include "garage_repairs.h"
#include <cmath>
#include "MinHook.h"
#include "common.h"
#include "world.h"
#include "bay.h"
#include "icon.h"
#include "signatures.h"
#include "../dispatch_shared/garage_settings.h"

namespace gtGarage {
using namespace sag;
struct HookEntry { uintptr_t target; void* detour; bool enabled=false; };
static HookEntry hooks[6]{};
static size_t count=0;
static bool active=false, initialized=false;

static bool hook(uintptr_t target, void* detour, void* original) {
    if(!target || count>=6 || MH_CreateHook(reinterpret_cast<void*>(target),detour,static_cast<void**>(original))!=MH_OK)return false;
    hooks[count++]={target,detour};return true;
}
// Preserve hooks installed on top of ours, as upstream does at shutdown.
static bool stillOurs(const HookEntry& h) {
    uint8_t head[2],jump[5],relay[14];
    if(!SafeRead(reinterpret_cast<void*>(h.target),head,2))return false;
    const auto site=head[0]==0xeb&&head[1]==0xf9?h.target-5:h.target;
    if(!SafeRead(reinterpret_cast<void*>(site),jump,5)||jump[0]!=0xe9)return false;
    int32_t offset=0;memcpy(&offset,jump+1,4);
    if(!SafeRead(reinterpret_cast<void*>(site+5+offset),relay,14))return false;
    const uint8_t prefix[]={0xff,0x25,0,0,0,0};void* dest=nullptr;memcpy(&dest,relay+6,8);
    return !memcmp(relay,prefix,6)&&dest==h.detour;
}
void shutdown() noexcept {
    if(!initialized)return;
    g_passthrough=true;
    bool keep=false;
    for(size_t i=0;i<count;++i){
        if(!hooks[i].enabled)continue;
        if(!stillOurs(hooks[i])||MH_DisableHook(reinterpret_cast<void*>(hooks[i].target))!=MH_OK)keep=true;
        else hooks[i].enabled=false;
    }
    if(keep){HMODULE pinned=nullptr;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN|GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&shutdown),&pinned);}
    else {MH_Uninitialize();initialized=false;count=0;}
    active=false;
}
void initialize(scs_log_t logger,const std::filesystem::path& folder) noexcept {
    auto report=[logger](const std::string& message){if(logger)logger(SCS_LOG_TYPE_message,("[GT garage repairs] "+message).c_str());};
    try {
        if(initialized)return;
        if(!garageSettings::enabled(folder)){report("Disabled in SplitHaul Options.");return;}
        wchar_t exe[32768]{};if(!GetModuleFileNameW(nullptr,exe,32768))return;
        if(std::filesystem::exists(std::filesystem::path(exe).parent_path()/L"plugins/service_at_garage.dll")){
            report("Inactive: standalone service_at_garage.dll is present; avoiding duplicate hooks.");return;
        }
        g_base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        g_size=reinterpret_cast<IMAGE_NT_HEADERS64*>(g_base+reinterpret_cast<IMAGE_DOS_HEADER*>(g_base)->e_lfanew)->OptionalHeader.SizeOfImage;
        g_cfg=Config{};g_cfg.enabled=1;g_cfg.requireOwned=1;g_cfg.minLevel=3;g_cfg.carFuel=0;g_cfg.sleepIgnoreTrailer=0;
        g_passthrough=false;
        std::string summary;
        // Built-in signatures only; the enclosing DLL additionally verifies the host SHA-256.
        ResolveSignatures("",GameBuildId(),summary);
        if(!g_game.core||!g_game.triggers){report("Inactive: "+summary);return;}
        if(MH_Initialize()!=MH_OK){report("Inactive: hook library initialization failed.");return;}
        initialized=true;
        bool ok=hook(g_game.startActivation,reinterpret_cast<void*>(HookStartActivation),&OrigStartActivation)
            &&hook(g_game.stopActivation,reinterpret_cast<void*>(HookStopActivation),&OrigStopActivation)
            &&hook(g_game.performActivation,reinterpret_cast<void*>(HookPerformActivation),&OrigPerformActivation)
            &&hook(g_game.garageItemUpdate,reinterpret_cast<void*>(HookGarageItemUpdate),&OrigGarageItemUpdate)
            &&hook(g_game.triggerUpdate,reinterpret_cast<void*>(HookTriggerUpdate),&OrigTriggerUpdate);
        if(ok&&g_game.icon&&!hook(g_game.garageItemDraw,reinterpret_cast<void*>(HookGarageItemDraw),&OrigGarageItemDraw))g_game.icon=false;
        if(!ok){shutdown();report("Inactive: could not prepare garage hooks.");return;}
        for(size_t i=0;i<count;++i){
            if(MH_EnableHook(reinterpret_cast<void*>(hooks[i].target))!=MH_OK){shutdown();report("Inactive: could not enable garage hooks.");return;}
            hooks[i].enabled=true;
        }
        active=true;report("Active: fully upgraded owned garages; normal service screen, then sleep. "+summary);
    }catch(const std::exception&){shutdown();if(logger)logger(SCS_LOG_TYPE_warning,"[GT garage repairs] Inactive after initialization error; dispatch remains available.");}
}
void event(scs_event_t e) {
    if(!active)return;
    if(e==SCS_TELEMETRY_EVENT_frame_start)BayOnFrame();
    else if(e==SCS_TELEMETRY_EVENT_paused||e==SCS_TELEMETRY_EVENT_started)IconOnPause(e==SCS_TELEMETRY_EVENT_paused);
}
void placement(const scs_value_t* v) {
    if(!active)return;
    if(v&&(v->type!=SCS_VALUE_TYPE_dplacement||!std::isfinite(v->value_dplacement.position.x)||!std::isfinite(v->value_dplacement.position.y)||!std::isfinite(v->value_dplacement.position.z)||!std::isfinite(v->value_dplacement.orientation.heading)))v=nullptr;
    OnTruckPlacement(nullptr,0,v,nullptr);
}
}
