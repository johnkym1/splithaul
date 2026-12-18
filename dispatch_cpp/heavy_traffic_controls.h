#pragma once
#include "dispatch_core.h"
#include "win_text.h"
#include "../dispatch_shared/garage_settings.h"
#include <tlhelp32.h>
#include <shlobj.h>

// Each setting belongs to a game installation, not a selected dispatch profile.
class HeavyTrafficControls {
    HWND parent, heading;
    std::array<HWND,2> help{},densityLabel{},densityCombo{};
    std::array<bool,2> densityAvailable{},densityLive{};
    std::array<std::filesystem::path,2> trafficIpc{};
    ULONGLONG lastTrafficPoll=0;
    std::array<int,2> densitySelected{3,3};
    const std::array<const wchar_t*,4> densityNames{L"Off",L"Light",L"Medium",L"Heavy"};
    std::array<HWND,2> checks{};
    std::array<bool,2> available{}, enabled{};
    std::array<HWND,2> garageChecks{};
    std::array<bool,2> garageEnabled{true,true};
    std::array<HWND,2> physicsChecks{};
    std::array<bool,2> physicsAvailable{},physicsEnabled{};
    std::array<std::filesystem::path,2> homes{};
    std::filesystem::path helper;
    bool visible=false;
    HWND make(const wchar_t* type,const wchar_t* text,DWORD style,int id){
        auto h=CreateWindowW(type,text,WS_CHILD|style,0,0,0,0,parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        if(!h)throw std::runtime_error("Cannot create heavy-cargo controls.");return h;
    }
    static std::wstring quoted(const std::filesystem::path& path){return L"\""+path.wstring()+L"\"";}
    dispatch::Json run(size_t game,const wchar_t* action,bool on=false,int density=-1){
        wchar_t system[32768],temp[32768],result[32768];
        if(!GetSystemDirectoryW(system,32768)||!GetTempPathW(32768,temp)||!GetTempFileNameW(temp,L"ghc",0,result))throw std::runtime_error("Cannot prepare mod settings helper.");
        const auto exe=std::filesystem::path(system)/L"WindowsPowerShell/v1.0/powershell.exe";
        auto cmd=quoted(exe)+L" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+quoted(helper)+L" -Action "+action+L" -Game "+(game?L"ETS2":L"ATS")+L" -GameHome "+quoted(homes[game])+L" -State "+(on?L"On":L"Off")+L" -ResultPath "+quoted(result);
        if(density>=0&&density<4)cmd+=L" -Traffic "+std::wstring(densityNames[static_cast<size_t>(density)]);
        STARTUPINFOW startup={};startup.cb=sizeof(startup);PROCESS_INFORMATION process={};
        try{
            if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&startup,&process))throw std::runtime_error("Cannot start the heavy-cargo settings helper.");
            CloseHandle(process.hThread);
            // Never kill a helper halfway through an atomic package transaction.
            WaitForSingleObject(process.hProcess,INFINITE);CloseHandle(process.hProcess);
            auto data=dispatch::readJson(result);std::filesystem::remove(result);
            if(!data.value("ok",false))throw std::runtime_error(data.value("error",std::string("Could not change heavy-cargo traffic.")));
            return data;
        }catch(...){std::error_code ec;std::filesystem::remove(result,ec);throw;}
    }
public:
    static bool gameClosed(size_t game){
        const auto snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
        if(snapshot==INVALID_HANDLE_VALUE)return false;
        PROCESSENTRY32W entry={};entry.dwSize=sizeof(entry);bool found=false;
        BOOL next=Process32FirstW(snapshot,&entry);
        if(!next){CloseHandle(snapshot);return false;}
        do{if(_wcsicmp(entry.szExeFile,game?L"eurotrucks2.exe":L"amtrucks.exe")==0)found=true;}while(Process32NextW(snapshot,&entry));
        const bool complete=GetLastError()==ERROR_NO_MORE_FILES;CloseHandle(snapshot);return complete&&!found;
    }
    HeavyTrafficControls(HWND owner,const std::filesystem::path& root):parent(owner){
        wchar_t exe[32768];const auto size=GetModuleFileNameW(nullptr,exe,32768);
        if(!size||size>=32768)throw std::runtime_error("Cannot locate mod settings helper.");
        const auto installation=std::filesystem::path(exe).parent_path();
        helper=installation/L"HeavyCargoTraffic.ps1";
        if(!std::filesystem::exists(helper))helper=root/L"tools/HeavyCargoTraffic.ps1";
        PWSTR docs=nullptr;if(FAILED(SHGetKnownFolderPath(FOLDERID_Documents,0,nullptr,&docs)))throw std::runtime_error("Cannot locate game data folders.");
        for(size_t i=0;i<2;++i){
            const auto fallback=std::filesystem::path(docs)/(i?L"Euro Truck Simulator 2":L"American Truck Simulator");
            wchar_t configured[32768];GetPrivateProfileStringW(L"Games",i?L"ETS2":L"ATS",fallback.c_str(),configured,32768,(installation/L"game-homes.ini").c_str());homes[i]=configured;
        }
        CoTaskMemFree(docs);
        wchar_t local[32768];const auto localSize=GetEnvironmentVariableW(L"LOCALAPPDATA",local,32768);
        for(size_t i=0;i<2;++i)if(localSize&&localSize<32768)trafficIpc[i]=std::filesystem::path(local)/(i?L"MSDCLiveDispatchETS2":L"MSDCLiveDispatch");
        heading=make(L"STATIC",L"Traffic, physics and garage repairs",SS_LEFT,0);
        for(size_t i=0;i<2;++i){
            densityLabel[i]=make(L"STATIC",i?L"ETS2 density":L"ATS density",SS_LEFT,0);
            densityCombo[i]=make(WC_COMBOBOXW,L"",WS_TABSTOP|CBS_DROPDOWNLIST,i?332:333);
            for(auto name:densityNames)SendMessageW(densityCombo[i],CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
            SendMessageW(densityCombo[i],CB_SETCURSEL,3,0);EnableWindow(densityCombo[i],FALSE);
            checks[i]=make(L"BUTTON",i?L"ETS2 heavy-cargo traffic":L"ATS heavy-cargo traffic",WS_TABSTOP|BS_AUTOCHECKBOX,i?331:330);
            physicsChecks[i]=make(L"BUTTON",i?L"ETS2 Real Physics (next launch)":L"ATS Real Physics (next launch)",WS_TABSTOP|BS_AUTOCHECKBOX,i?335:334);
            garageChecks[i]=make(L"BUTTON",i?L"ETS2 garage repairs (next launch)":L"ATS garage repairs (next launch)",WS_TABSTOP|BS_AUTOCHECKBOX,336+static_cast<int>(i));
            EnableWindow(physicsChecks[i],FALSE);
            help[i]=make(L"STATIC",L"",SS_LEFT,0);
        }
        for(auto h:checks)EnableWindow(h,FALSE);
    }
    void headingFont(HFONT font){SendMessageW(heading,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);}
    void layout(int width,UINT dpi){
        auto place=[dpi](HWND h,int x,int y,int w,int height){MoveWindow(h,MulDiv(x,static_cast<int>(dpi),96),MulDiv(y,static_cast<int>(dpi),96),MulDiv(w,static_cast<int>(dpi),96),MulDiv(height,static_cast<int>(dpi),96),TRUE);};
        const int col=(width-100)/2;place(heading,44,396,width-88,26);
        for(size_t i=0;i<2;++i){
            const int x=i?56+col:44;
            place(densityLabel[i],x,430,112,26);place(densityCombo[i],x+116,424,(std::min)(180,col-128),160);
            place(checks[i],x,460,col,28);place(physicsChecks[i],x,488,col,28);place(garageChecks[i],x,516,col,28);place(help[i],x,546,col-12,18);
        }
    }
    void refresh(){
        for(size_t i=0;i<2;++i){
            try{const auto data=run(i,L"Inspect");available[i]=data.value("available",false);enabled[i]=data.value("enabled",false);
                densityAvailable[i]=data.value("traffic_available",false);densityLive[i]=data.value("traffic_live",false);
                physicsAvailable[i]=data.value("physics_available",false);physicsEnabled[i]=data.value("physics_enabled",false);
                const auto level=winText::toWide(data.value("traffic_level",std::string()));
                for(size_t n=0;n<densityNames.size();++n)if(level==densityNames[n])densitySelected[i]=static_cast<int>(n);
                SendMessageW(densityCombo[i],CB_SETCURSEL,densityAvailable[i]?densitySelected[i]:static_cast<WPARAM>(-1),0);
            }catch(...){available[i]=densityAvailable[i]=physicsAvailable[i]=false;}
            SendMessageW(checks[i],BM_SETCHECK,enabled[i]?BST_CHECKED:BST_UNCHECKED,0);
            SendMessageW(physicsChecks[i],BM_SETCHECK,physicsEnabled[i]?BST_CHECKED:BST_UNCHECKED,0);
        }
        lastTrafficPoll=0;poll();
    }
    void show(bool value){visible=value;ShowWindow(heading,value?SW_SHOW:SW_HIDE);for(size_t i=0;i<2;++i)for(auto h:{help[i],densityLabel[i],densityCombo[i],checks[i],physicsChecks[i],garageChecks[i]})ShowWindow(h,value?SW_SHOW:SW_HIDE);if(value)refresh();}
    void poll(){
        if(!visible)return;
        const auto now=GetTickCount64();if(lastTrafficPoll&&now-lastTrafficPoll<500)return;lastTrafficPoll=now;
        for(size_t i=0;i<2;++i){
            const bool closed=gameClosed(i);
            garageEnabled[i]=garageSettings::enabled(trafficIpc[i]);
            SendMessageW(garageChecks[i],BM_SETCHECK,garageEnabled[i]?BST_CHECKED:BST_UNCHECKED,0);
            EnableWindow(garageChecks[i],closed&&!trafficIpc[i].empty());
            EnableWindow(checks[i],available[i]&&closed);
            EnableWindow(physicsChecks[i],physicsAvailable[i]&&closed);
            EnableWindow(densityCombo[i],densityAvailable[i]&&(closed||densityLive[i]));
            const wchar_t* message=!densityAvailable[i]?L"Install updated main GT mod.":closed?L"Saved for next launch.":!densityLive[i]?L"Close game; applies next launch.":L"Load profile with updated plugin.";
            if(!closed&&densityLive[i])try{
                const auto status=dispatch::readJson(trafficIpc[i]/L"traffic_status.json");
                const auto pref=dispatch::readJson(trafficIpc[i]/L"traffic_setting.json");
                FILETIME ft;GetSystemTimeAsFileTime(&ft);ULARGE_INTEGER stamp;stamp.LowPart=ft.dwLowDateTime;stamp.HighPart=ft.dwHighDateTime;
                const auto utc=(stamp.QuadPart-116444736000000000ULL)/10000;
                const auto updated=status.value("updated_utc_ms",uint64_t(0));
                const auto process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,status.value("pid",DWORD(0)));
                wchar_t path[32768];DWORD length=32768;
                const bool sameProcess=process&&QueryFullProcessImageNameW(process,0,path,&length)&&_wcsicmp(std::filesystem::path(path).filename().c_str(),i?L"eurotrucks2.exe":L"amtrucks.exe")==0;
                if(process)CloseHandle(process);
                if(sameProcess&&updated<=utc+5000&&utc<=updated+8000&&status.value("game",std::string())==(i?"ets2":"ats")){
                    if(status.value("state",std::string())=="failed")message=L"Not confirmed. Restart game.";
                    else if(status.value("available",false)){
                        const bool applied=status.value("state",std::string())=="applied"&&status.value("revision",std::string())==pref.value("revision",std::string())&&status.value("level",std::string())==winText::toUtf8(densityNames[static_cast<size_t>(densitySelected[i])]);
                        message=applied?L"Applied in game.":L"Saved; waiting for game to apply.";
                    }
                }
            }catch(...){}
            SetWindowTextW(help[i],message);
        }
    }
    bool command(int id,int notice){
        if((id==336||id==337)&&notice==BN_CLICKED){
            const size_t game=static_cast<size_t>(id-336);
            const bool next=SendMessageW(garageChecks[game],BM_GETCHECK,0,0)==BST_CHECKED;
            try{
                if(!gameClosed(game))throw std::runtime_error("Close the relevant game before changing garage repairs. Applies next launch.");
                garageSettings::save(trafficIpc[game],next);garageEnabled[game]=next;
            }catch(...){SendMessageW(garageChecks[game],BM_SETCHECK,garageEnabled[game]?BST_CHECKED:BST_UNCHECKED,0);throw;}
            return true;
        }
        if((id==334||id==335)&&notice==BN_CLICKED){
            const size_t game=static_cast<size_t>(id-334);
            const bool next=SendMessageW(physicsChecks[game],BM_GETCHECK,0,0)==BST_CHECKED;
            try{
                if(!physicsAvailable[game]||!gameClosed(game))throw std::runtime_error("Close the relevant game before changing Real Physics. The full preset applies next launch.");
                EnableWindow(physicsChecks[game],FALSE);
                const auto data=run(game,L"Physics",next);
                if(data.at("physics_enabled").get<bool>()!=next)throw std::runtime_error("Physics setting was not verified.");
                physicsEnabled[game]=next;
            }catch(...){SendMessageW(physicsChecks[game],BM_SETCHECK,physicsEnabled[game]?BST_CHECKED:BST_UNCHECKED,0);lastTrafficPoll=0;poll();throw;}
            SendMessageW(physicsChecks[game],BM_SETCHECK,physicsEnabled[game]?BST_CHECKED:BST_UNCHECKED,0);lastTrafficPoll=0;poll();return true;
        }
        if((id==332||id==333)&&notice==CBN_SELCHANGE){
            const size_t game=id==332?1:0;
            const int next=static_cast<int>(SendMessageW(densityCombo[game],CB_GETCURSEL,0,0));
            if(next<0||next>3||next==densitySelected[game])return true;
            try{
                if(!densityAvailable[game]||(!densityLive[game]&&!gameClosed(game)))throw std::runtime_error("Install the updated game mod and plugin to change traffic live.");
                EnableWindow(densityCombo[game],FALSE);const auto data=run(game,L"Traffic",false,next);
                if(data.value("traffic_level",std::string())!=winText::toUtf8(densityNames[static_cast<size_t>(next)]))throw std::runtime_error("Traffic setting was not verified.");
                densitySelected[game]=next;
                lastTrafficPoll=0;
            }catch(...){SendMessageW(densityCombo[game],CB_SETCURSEL,densitySelected[game],0);poll();throw;}
            poll();return true;
        }
        if(id<330||id>331||notice!=BN_CLICKED)return false;
        const size_t game=static_cast<size_t>(id-330);const bool next=SendMessageW(checks[game],BM_GETCHECK,0,0)==BST_CHECKED;
        try{
            if(!available[game]||!gameClosed(game))throw std::runtime_error("Close the relevant game before changing heavy-cargo traffic. The change applies at its next launch.");
            EnableWindow(checks[game],FALSE);const auto data=run(game,L"Set",next);enabled[game]=data.at("enabled").get<bool>();
        }catch(...){SendMessageW(checks[game],BM_SETCHECK,enabled[game]?BST_CHECKED:BST_UNCHECKED,0);poll();throw;}
        SendMessageW(checks[game],BM_SETCHECK,enabled[game]?BST_CHECKED:BST_UNCHECKED,0);poll();return true;
    }
};
