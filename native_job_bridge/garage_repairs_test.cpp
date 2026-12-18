#include <windows.h>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include "../dispatch_shared/garage_settings.h"
#include "common.h"
#include "world.h"
#include "bay.h"
#include "signatures.h"
using namespace sag;

struct Slot { int type=0; void* item=nullptr; };
static int serviceCalls=0;
static void __fastcall start(void* self,int type,void* data){auto& s=*static_cast<Slot*>(self);s.type=type;s.item=data;}
static void __fastcall stop(void* self){start(self,0,nullptr);}
static void __fastcall perform(void* self){auto& s=*static_cast<Slot*>(self);if(s.type==kActService)++serviceCalls;stop(self);}

int main(){
    wchar_t temp[MAX_PATH];assert(GetTempPathW(MAX_PATH,temp));
    const auto root=std::filesystem::path(temp)/(L"SplitHaul-garage-test-"+std::to_wstring(GetCurrentProcessId()));
    const auto ats=root/L"ATS",ets=root/L"ETS2";
    assert(garageSettings::enabled(ats)&&garageSettings::enabled(ets));
    garageSettings::save(ats,false);assert(!garageSettings::enabled(ats)&&garageSettings::enabled(ets));
    garageSettings::save(ets,false);garageSettings::save(ats,true);
    assert(garageSettings::enabled(ats)&&!garageSettings::enabled(ets));
    // Delete only the two exact test preferences and their now-empty directories.
    for(const auto& dir:{ats,ets}){std::filesystem::remove(dir/L"garage_repairs.ini");std::filesystem::remove(dir);}
    std::filesystem::remove(root);

    g_cfg=Config{};g_cfg.minLevel=3;g_cfg.requireOwned=1;g_cfg.icon=0;g_cfg.carFuel=0;g_cfg.sleepIgnoreTrailer=0;
    g_game={};g_game.slotType=offsetof(Slot,type);g_game.slotItem=offsetof(Slot,item);
    OrigStartActivation=start;OrigStopActivation=stop;OrigPerformActivation=perform;
    int garageItem=0;auto& g=g_garages[0];g={};g.item=&garageItem;g.statusValid=true;g.lastFrame=g_frame;
    g.status=kGarageLarge;assert(!IsEligible(g));
    g.status=kGarageOwned|kGarageTiny;assert(!IsEligible(g));
    g.status=kGarageOwned;assert(!IsEligible(g));
    g.status=kGarageOwned|kGarageLarge;assert(IsEligible(g));
    g.statusValid=false;assert(!IsEligible(g));g.statusValid=true;
    g_haveTruckPos=true;double dist=0;
    g_truckX=100;assert(!FindEligibleGarage(&dist,false));g_truckX=0;
    g_frame=121;assert(!FindEligibleGarage(&dist,false));g.lastFrame=g_frame;
    assert(FindEligibleGarage(&dist,false)==&g);

    Slot slot;
    g_cfg.enabled=0;HookStartActivation(&slot,kActSleep,nullptr);assert(slot.type==kActSleep&&BayIdle());
    g_cfg.enabled=1;HookStartActivation(&slot,kActSleep,nullptr);assert(slot.type==kActService&&slot.item==&garageItem);
    HookPerformActivation(&slot);assert(serviceCalls==1);BayOnFrame();assert(slot.type==kActSleep);
    BayOnFrame();assert(slot.type==kActSleep&&serviceCalls==1);
    g_truckX=100;BayOnFrame();assert(BayIdle()&&slot.type==0);g_truckX=0;g.lastFrame=g_frame;
    // A fresh visit offers service again; timing out returns to sleep without a repair.
    g_cfg.restoreSleepSec=1;HookStartActivation(&slot,kActSleep,nullptr);assert(slot.type==kActService);
    Sleep(1100);BayOnFrame();assert(slot.type==kActSleep&&serviceCalls==1);
    // Other game prompts are not overwritten while parked after repair.
    HookStartActivation(&slot,4,nullptr);BayOnFrame();assert(slot.type==4);
    g_truckX=100;BayOnFrame();assert(BayIdle()&&slot.type==4);
    g_truckX=0;g.lastFrame=g_frame;
    // Exact bay exit takes precedence even if the truck remains close to the garage.
    unsigned char trigger[64]={};trigger[0x18]=3;g_game.triggers=true;
    g_numTriggers=1;g_triggers[0]={};g_triggers[0].sleep=true;g_triggers[0].trig=trigger;
    HookStartActivation(&slot,kActSleep,nullptr);assert(slot.type==kActService);
    trigger[0x18]=2;BayOnFrame();assert(BayIdle()&&slot.type==0);
    g_passthrough=true;HookStartActivation(&slot,kActSleep,nullptr);assert(slot.type==kActSleep);
    puts("PASS: game-isolated preferences, owned fully-upgraded garages only, unknown/stale/distant garages rejected, disabled/pass-through, service activation, sleep after repair/timeout, fresh re-entry, foreign prompt preservation and exact bay exit.");
}
