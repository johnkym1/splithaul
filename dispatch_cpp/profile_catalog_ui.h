// LivePanel implementation, included after the game helpers in live_panel.cpp.
#include "profile_catalog_context.h"

LivePanel::~LivePanel(){if(catalogProcess)CloseHandle(catalogProcess);}
live::Json LivePanel::currentCatalogContext(const std::string& log) const {
    auto context=profileCatalog::fromLog(log);
    if(context.empty())return context;
    context["game"]=dispatchGame::id;context["host"]=status.value("host_sha256",std::string());
    for(auto& mod:context["mods"])mod["stamp"]=profileCatalog::stamp(std::filesystem::u8path(mod.at("path").get<std::string>()));
    const auto process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,status.value("pid",DWORD(0)));
    wchar_t gamePath[32768]={};DWORD length=32768;const bool found=process&&QueryFullProcessImageNameW(process,0,gamePath,&length);if(process)CloseHandle(process);
    if(!found)throw std::runtime_error("The game closed while checking its map database.");
    const auto install=std::filesystem::path(gamePath).parent_path().parent_path().parent_path();
    context["definitions"]=profileCatalog::stamp(install/"def.scs");
    context["dlc_stamps"]=live::Json::object();
    for(const auto& dlc:context["dlcs"])context["dlc_stamps"][dlc.get<std::string>()]=profileCatalog::stamp(install/(dlc.get<std::string>()+".scs"));
    return context;
}
void LivePanel::updateCatalog(const std::string& log,bool force) {
    const auto now=GetTickCount64();
    if(!force&&now<lastCatalogCheck+5000)return;
    lastCatalogCheck=now;
    try {
        auto context=currentCatalogContext(log);
        if(context!=catalogContext||(online&&context.empty()&&catalog)) {
            catalogContext=context;catalog.reset();catalogError.clear();tripKey.clear();
            if(context.empty()||profileData.empty()) {
                catalogMessage="Load a game profile and let its map finish loading.";catalogError=catalogMessage;
            }else {
                try {
                    const auto data=live::readJson(profileData/"map_catalog.json",64*1024*1024);
                    if(profileCatalog::matches(data,context)) {
                        catalog=std::make_unique<ats::Catalog>(data,ats::Catalog::FromSnapshot{});
                        catalogMessage=std::to_string(catalog->locations.size())+" cities, "+std::to_string(catalog->cargo.size())+" cargo types — "+context.at("profile").get<std::string>();
                    }
                }catch(const std::exception&){}
                if(!catalog) {catalogMessage="This profile/map needs a database. Choose Rebuild database in Options.";catalogError=catalogMessage;}
            }
            choices();
        }
    }catch(const std::exception& e){catalog.reset();catalogContext=live::Json::object();catalogError=e.what();catalogMessage=catalogError;choices();}
    if(!catalog&&!catalogContext.empty()&&!catalogProcess&&!catalogPromptOpen&&!shouldWarnOnClose()&&promptedCatalog!=catalogContext.dump()) {
        promptedCatalog=catalogContext.dump();PostMessageW(parent,CatalogPromptMessage,0,0);
    }
}
void LivePanel::rebuildCatalog(bool automatic) {
    if(catalogProcess)return;
    updateCatalog(currentGameLog(status),true);
    if(automatic&&(catalog||catalogContext.empty()||shouldWarnOnClose()))return;
    if(!online||profileData.empty()||catalogContext.empty())throw std::runtime_error("Load a profile in the selected game and let its map finish loading, then rebuild.");
    if(shouldWarnOnClose())throw std::runtime_error("Finish or acknowledge the current delivery plan before rebuilding its database.");
    const auto context=catalogContext;
    if(automatic) {
        if(catalogPromptOpen)return;
        catalogPromptOpen=true;
        const auto title=wide("Build map database — "+displayedProfile);
        const auto content=wide("Do you wish to build a city, company and cargo database for this map?\n\nProfile: "+displayedProfile+"\nMap: "+context.at("map").get<std::string>()+"\n\nSave the game first if you have just changed maps. SplitHaul reads the saved depots and enabled mods. Your saves are not changed.\n\nThis database stays separate from your other profiles. You can build it later in Options.");
        TASKDIALOG_BUTTON buttons[]={{1001,L"Build database"},{1002,L"Later"}};
        TASKDIALOGCONFIG config={};config.cbSize=sizeof(config);config.hwndParent=parent;config.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION|TDF_SIZE_TO_CONTENT;
        config.pszWindowTitle=L"SplitHaul map database";config.pszMainInstruction=title.c_str();config.pszContent=content.c_str();config.cButtons=2;config.pButtons=buttons;config.nDefaultButton=1001;
        int chosen=0;const auto dialogResult=TaskDialogIndirect(&config,&chosen,nullptr,nullptr);catalogPromptOpen=false;
        if(FAILED(dialogResult))throw std::runtime_error("Cannot open the database prompt. Use Options > Rebuild database.");
        if(chosen!=1001)return;
    }
    if(context!=currentCatalogContext(currentGameLog(status)))throw std::runtime_error("The profile or map changed. Retry the build for the loaded profile.");
    wchar_t executable[32768]={};if(!GetModuleFileNameW(nullptr,executable,32768))throw std::runtime_error("Cannot locate the database builder.");
    auto helper=std::filesystem::path(executable).parent_path()/"MapCatalogBuilder.exe";
    if(!std::filesystem::exists(helper))helper=project/"tools"/"catalog-build"/"MapCatalogBuilder.exe";
    if(!std::filesystem::exists(helper))throw std::runtime_error("The database builder is missing. Reinstall the current SplitHaul release.");
    const auto pid=status.value("pid",DWORD(0));const auto process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    wchar_t game[32768]={};DWORD length=32768;const bool found=process&&QueryFullProcessImageNameW(process,0,game,&length);if(process)CloseHandle(process);
    if(!found)throw std::runtime_error("Cannot locate the running game's files.");
    const auto install=std::filesystem::path(game).parent_path().parent_path().parent_path();
    PWSTR documents=nullptr;if(FAILED(SHGetKnownFolderPath(FOLDERID_Documents,0,nullptr,&documents)))throw std::runtime_error("Cannot locate game saves.");
    const auto home=std::filesystem::path(documents)/dispatchGame::documents;CoTaskMemFree(documents);
    const auto work=profileData/"catalog_builds";std::filesystem::create_directories(work);const auto id=live::uniqueId();
    catalogRequest=work/(id+"-request.json");catalogResult=work/(id+"-result.json");buildingContext=context;buildingProfile=profileData;
    live::writeJson(catalogRequest,{{"game",dispatchGame::id},{"context",context},{"game_home",home.u8string()},{"game_install",install.u8string()},{"output",catalogResult.u8string()}});
    auto command=L"\""+helper.wstring()+L"\" \""+catalogRequest.wstring()+L"\"";
    STARTUPINFOW startup={};startup.cb=sizeof(startup);PROCESS_INFORMATION info={};
    if(!CreateProcessW(helper.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,helper.parent_path().c_str(),&startup,&info))throw std::runtime_error("Cannot start the map database builder.");
    CloseHandle(info.hThread);catalogProcess=info.hProcess;catalogBuildStarted=GetTickCount64();
    catalogMessage="Building cities, companies and cargo for "+displayedProfile+"…";render();
}
void LivePanel::pollCatalogBuild() {
    if(!catalogProcess||WaitForSingleObject(catalogProcess,0)!=WAIT_OBJECT_0)return;
    CloseHandle(catalogProcess);catalogProcess=nullptr;
    try {
        const auto buildResult=live::readJson(catalogResult,64*1024*1024);
        if(!buildResult.value("ok",false))throw std::runtime_error(buildResult.value("error",std::string("Database build failed.")));
        const auto& data=buildResult.at("database");
        if(!online||profileData!=buildingProfile||buildingContext!=currentCatalogContext(currentGameLog(status)))throw std::runtime_error("The profile or enabled content changed during the build. Rebuild for the current map.");
        if(!profileCatalog::matches(data,buildingContext))throw std::runtime_error("The database does not match the selected profile and map.");
        auto loaded=std::make_unique<ats::Catalog>(data,ats::Catalog::FromSnapshot{});
        live::writeJson(buildingProfile/"map_catalog.json",data);
        catalog=std::move(loaded);catalogContext=buildingContext;catalogError.clear();tripKey.clear();
        selected.fill({});intermediateDrops.assign(dropCount-1,{});editingDrop=0;
        const auto& counts=data.at("counts");
        catalogMessage="Database ready: "+std::to_string(counts.at("cities").get<unsigned>())+" cities, "+std::to_string(counts.at("depots").get<unsigned>())+" depots, "+std::to_string(counts.at("cargo").get<unsigned>())+" cargo types.";
        std::string notes;for(const auto& note:data.at("notes"))notes+="\n"+note.get<std::string>();
        choices();render();MessageBoxW(parent,wide(catalogMessage+notes).c_str(),L"Map database built",MB_OK|MB_ICONINFORMATION);
    }catch(const std::exception& e){catalogMessage=std::string("Database build failed: ")+e.what();MessageBoxW(parent,wide(catalogMessage+"\n\nYour previously saved database has been kept. Retry from Options.").c_str(),L"Map database",MB_OK|MB_ICONWARNING);}
    render();
}
