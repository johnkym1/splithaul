#pragma once
#include "heavy_traffic_controls.h"
#include <shellapi.h>
#include <fstream>
#include "update_download.h"

// The repair script uses bundled sources, verified backups and the mod installer.
class RepairControls {
    HWND parent,heading,status;
    std::array<HWND,4> buttons{};
    std::filesystem::path helper;
    HANDLE process=nullptr;
    bool visible=false;
    HWND make(const wchar_t* kind,const wchar_t* caption,DWORD style,int id){
        const auto h=CreateWindowW(kind,caption,WS_CHILD|style,0,0,0,0,parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        if(!h)throw std::runtime_error("Cannot create reinstall controls.");return h;
    }
public:
    RepairControls(HWND owner,const std::filesystem::path& root):parent(owner){
        wchar_t exe[32768];const auto size=GetModuleFileNameW(nullptr,exe,32768);
        if(!size||size>=32768)throw std::runtime_error("Cannot locate the component installer.");
        helper=std::filesystem::path(exe).parent_path()/L"ComponentRepair.ps1";
        if(!std::filesystem::exists(helper))helper=root/L"installer/build/payload/ComponentRepair.ps1";
        heading=make(L"STATIC",L"Install / reinstall game components",SS_LEFT,0);
        status=make(L"STATIC",L"Close the relevant game, then choose a component. Setup lets you check its folder.",SS_LEFT,0);
        const wchar_t* captions[]={L"ATS mod pack",L"ATS DLL set",L"ETS2 mod pack",L"ETS2 DLL set"};
        for(size_t i=0;i<buttons.size();++i)buttons[i]=make(L"BUTTON",captions[i],WS_TABSTOP,360+static_cast<int>(i));
    }
    ~RepairControls(){if(process)CloseHandle(process);}
    bool keepingOpen()const{return process!=nullptr;}
    void headingFont(HFONT font){SendMessageW(heading,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);}
    void show(bool value){visible=value;for(auto h:{heading,status})ShowWindow(h,value?SW_SHOW:SW_HIDE);for(auto h:buttons)ShowWindow(h,value?SW_SHOW:SW_HIDE);poll();}
    void layout(int width,UINT dpi){
        auto place=[dpi](HWND h,int x,int y,int w,int height){MoveWindow(h,MulDiv(x,static_cast<int>(dpi),96),MulDiv(y,static_cast<int>(dpi),96),MulDiv(w,static_cast<int>(dpi),96),MulDiv(height,static_cast<int>(dpi),96),TRUE);};
        place(heading,44,586,width-88,26);place(status,44,620,width-88,32);
        const int w=(width-124)/4;
        for(size_t i=0;i<buttons.size();++i)place(buttons[i],44+static_cast<int>(i)*(w+12),658,w,32);
    }
    bool poll(){
        bool completed=false;
        if(process&&WaitForSingleObject(process,0)==WAIT_OBJECT_0){
            DWORD code=1;GetExitCodeProcess(process,&code);completed=code==0;CloseHandle(process);process=nullptr;
            SetWindowTextW(status,code==0?L"Installation completed and verified. Ready for the next game launch.":L"Setup closed without completing. You can retry the selected component.");
        }
        if(visible)for(size_t i=0;i<buttons.size();++i)EnableWindow(buttons[i],!process&&HeavyTrafficControls::gameClosed(i/2));
        return completed;
    }
    bool command(int id,int notice){
        if(id<360||id>363||notice!=BN_CLICKED)return false;
        if(process)return true;
        const size_t index=static_cast<size_t>(id-360);
        if(!HeavyTrafficControls::gameClosed(index/2))throw std::runtime_error("Close the selected game before reinstalling its components.");
        if(!std::filesystem::exists(helper))throw std::runtime_error("The component installer is missing. Reinstall the current SplitHaul application.");
        const auto manifest=dispatch::readJson(helper.parent_path()/L"package-manifest.json");
        std::string expected;
        for(const auto& file:manifest.at("files"))if(file.at("path")=="ComponentRepair.ps1")expected=file.at("sha256").get<std::string>();
        std::ifstream input(helper,std::ios::binary);const std::string bytes((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
        if(!input||expected.empty()||updates::sha256(bytes)!=expected)throw std::runtime_error("The component installer failed verification. Reinstall the current SplitHaul application.");
        wchar_t system[32768];if(!GetSystemDirectoryW(system,32768))throw std::runtime_error("Cannot locate Windows PowerShell.");
        const auto exe=std::filesystem::path(system)/L"WindowsPowerShell/v1.0/powershell.exe";
        const std::wstring args=L"-NoProfile -Sta -ExecutionPolicy Bypass -WindowStyle Hidden -File \""+helper.wstring()+L"\" -Game "+(index<2?L"ATS":L"ETS2")+L" -Kind "+(index%2?L"dll":L"mod");
        SHELLEXECUTEINFOW launch={};launch.cbSize=sizeof(launch);launch.fMask=SEE_MASK_NOCLOSEPROCESS;launch.hwnd=parent;launch.lpVerb=L"runas";launch.lpFile=exe.c_str();launch.lpParameters=args.c_str();launch.nShow=SW_HIDE;
        if(!ShellExecuteExW(&launch)){
            if(GetLastError()==ERROR_CANCELLED){SetWindowTextW(status,L"Windows permission was cancelled. Nothing was installed.");return true;}
            throw std::runtime_error("Cannot start the component installer.");
        }
        process=launch.hProcess;SetWindowTextW(status,L"Setup is open. Complete or cancel it before choosing another component.");poll();return true;
    }
};
