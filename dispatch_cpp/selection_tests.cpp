#include "live_panel.h"
#include <commctrl.h>
#include <iostream>
#include <stdexcept>

struct LivePanelSelectionTest {
    static void run(const std::filesystem::path& project) {
        unsigned count=0;
        auto check=[&](bool ok,const char* message){++count;if(!ok)throw std::runtime_error(message);};
        const auto app=GetModuleHandleW(nullptr);
        const auto parent=CreateWindowW(L"STATIC",L"Selection test",0,0,0,0,0,nullptr,nullptr,app,nullptr);
        if(!parent)throw std::runtime_error("Cannot create isolated selection test window");
        const auto statusHeading=CreateWindowW(L"STATIC",L"Dispatch status",WS_CHILD,0,0,0,0,parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(LivePanel::StatusHeadingId)),app,nullptr);
        LivePanel panel(parent,app,project);
        panel.catalog=std::make_unique<ats::Catalog>(project);
        auto& catalog=*panel.catalog;catalog.filterDlcs=false;
        panel.project=project/"dispatch_cpp/build/multi-drop/selection-preferences"/live::uniqueId();std::filesystem::create_directories(panel.project);panel.preferredKm=0;panel.roundTrip=false;SetWindowTextW(panel.distanceEdit,L"0");
        catalog.positions={{"a",{0,0}},{"b",{10000,0}},{"c",{20000,0}},{"d",{0,20000}},{"e",{0,10000}}};
        catalog.locations.clear();for(const auto& p:catalog.positions)catalog.locations[p.first]={"depot"};
        catalog.outgoing={{"depot",{"wood"}}};catalog.incoming=catalog.outgoing;
        catalog.cargo["wood"]={"Wood",{"curtainside"},1,1};
        panel.body="curtainside";panel.online=true;panel.profileData=project;panel.setTwoStop(true);
        panel.status={{"trailer",{{"connected",true},{"chain_type","single"},{"combination_known",true},{"trailer_count",1}}}};
        panel.selected={"a","depot","wood","","","",""};panel.choices();panel.render();
        check(IsWindowEnabled(panel.combos[3])&&IsWindowEnabled(panel.combos[5]),"Delivery cities are not independently enabled after cargo");
        auto choose=[&](size_t field,const std::string& id){
            const auto& list=panel.options[field];const auto found=std::find_if(list.begin(),list.end(),[&](const ats::Choice& c){return c.id==id;});
            if(found==list.end())throw std::runtime_error("Test choice unavailable: "+id);
            SendMessageW(panel.combos[field],CB_SETCURSEL,static_cast<WPARAM>(found-list.begin()),0);
            panel.command(400+static_cast<int>(field),CBN_SELCHANGE);
        };
        choose(5,"c");check(panel.selected[3]=="b"&&panel.selected[4]=="depot","Final city did not choose an intermediate first city and company");
        choose(6,"depot");choose(4,"depot");check(panel.selected[5]=="c"&&panel.selected[6]=="depot","First company change erased final delivery");
        choose(5,"d");check(panel.selected[3]=="e"&&panel.selected[4]=="depot"&&panel.selected[6].empty(),"Changed final city retained an off-route stop or wrong company");
        panel.selected={"a","depot","wood","","","",""};panel.choices();choose(3,"b");choose(4,"depot");
        check(IsWindowEnabled(panel.combos[5]),"First-first selection prevented choosing final city");
        choose(5,"c");check(panel.selected[3]=="b"&&panel.selected[4]=="depot","Final city discarded a first stop that still fits");
        choose(6,"depot");choose(4,"depot");check(panel.selected[6]=="depot","Changing first company reset final company");
        panel.selected.fill({});panel.status["truck_position"]={{"x",0},{"z",0}};
        check(panel.defaultPickupCity()&&panel.selected[0]=="a","Current city did not default pickup");
        catalog.positions["port"]={10,0};catalog.locations["port"]={"ferry"};catalog.outgoing["ferry"]={};
        panel.selected.fill({});panel.status["truck_position"]={{"x",10},{"z",0}};
        check(panel.defaultPickupCity()&&panel.selected[0]=="a","Nearest ferry-only city blocked a nearby compatible pickup");
        for(const bool ets:{false,true}) {
            dispatchGame::select(ets);panel.body.clear();panel.status["trailer"]["connected"]=false;panel.selected.fill({});
            check(panel.defaultPickupCity()&&panel.selected[0]=="a","No-trailer pickup did not default past a ferry-only city");
            panel.choices();panel.render();
            check(IsWindowEnabled(panel.combos[0]),"No-trailer pickup city stayed locked");
            check(!IsWindowEnabled(panel.combos[1])&&!IsWindowEnabled(panel.combos[2])&&!IsWindowEnabled(panel.dispatchButton),"No trailer unlocked company, cargo or dispatch");
            wchar_t noTrailerWarning[128]={};GetWindowTextW(panel.roadTrainWarning,noTrailerWarning,128);
            check(std::wstring(noTrailerWarning)==L"NO TRAILER ATTACHED","No-trailer warning missing");
            check(std::none_of(panel.options[0].begin(),panel.options[0].end(),[](const ats::Choice& c){return c.id=="port";}),"No-trailer list offered a ferry-only city");
            choose(0,"b");check(panel.selected[0]=="b"&&!panel.defaultPickupCity(),"No-trailer manual city was not retained");
            panel.status["job"]={{"active",true}};panel.render();check(!IsWindowEnabled(panel.combos[0]),"Active job unlocked no-trailer pickup");panel.status["job"]={{"active",false}};
            panel.online=false;panel.render();check(!IsWindowEnabled(panel.combos[0])&&GetWindowTextLengthW(panel.roadTrainWarning)==0,"Offline state retained no-trailer warning or enabled city");panel.online=true;
            panel.body="curtainside";panel.status["trailer"]["connected"]=true;panel.choices();panel.render();
            check(panel.selected[0]=="b"&&IsWindowEnabled(panel.combos[1]),"Attaching trailer lost valid city or kept company locked");
            check(GetWindowTextLengthW(panel.roadTrainWarning)==0,"Attaching trailer retained no-trailer warning");
        }
        dispatchGame::select(false);
        panel.selected.fill({});panel.body="fueltank";
        check(!panel.defaultPickupCity()&&panel.selected[0].empty(),"No compatible nearby depot invented a pickup");
        panel.body="curtainside";panel.status["truck_position"]={{"x",50000},{"z",50000}};
        check(panel.defaultPickupCity()&&panel.selected[0]=="c","Pickup beyond the old distance limit did not select the closest compatible city");
        panel.choices();check(panel.selected[0]=="c","Closest pickup was cleared by the city dropdown");
        panel.selected.fill({});const auto mapped=catalog.positions;catalog.positions.clear();
        check(!panel.defaultPickupCity(),"Missing map coordinates invented a pickup");catalog.positions=mapped;
        catalog.positions.erase("port");catalog.locations.erase("port");catalog.outgoing.erase("ferry");
        panel.status["truck_position"]={{"x",0},{"z",0}};
        panel.selected[0]="b";check(!panel.defaultPickupCity()&&panel.selected[0]=="b","Current city overwrote a manual selection");
        panel.selected.fill({});panel.status["job"]={{"active",true}};check(!panel.defaultPickupCity()&&panel.selected[0].empty(),"Active job allowed pickup changes");
        panel.status["job"]={{"active",false}};panel.status["truck_position"]=nullptr;check(!panel.defaultPickupCity(),"Unavailable position invented a pickup city");
        panel.selected={"a","depot","wood","","","",""};panel.randomEngine.seed(42);panel.setRandom(true);
        check(panel.selected[3].empty()&&panel.selected[4].empty(),"Random middle was picked before final city");
        check(!IsWindowEnabled(panel.combos[3])&&!IsWindowEnabled(panel.combos[4])&&IsWindowEnabled(panel.combos[5]),"Random did not lock only the middle city/company");
        check(!IsWindowEnabled(panel.labels[3])&&!IsWindowEnabled(panel.labels[4]),"Disabled middle-delivery labels were not muted");
        choose(5,"c");check(panel.selected[3]=="b"&&panel.selected[4]=="depot","Random mode did not fill a compatible middle delivery");
        const auto picked=panel.selected;panel.choices();panel.render();check(panel.selected==picked,"Routine refresh rerolled the random delivery");
        choose(5,"d");check(panel.selected[3]=="e"&&panel.selected[4]=="depot","Random middle did not follow changed final city");
        panel.setRandom(false);check(IsWindowEnabled(panel.combos[3])&&IsWindowEnabled(panel.combos[4])&&panel.selected[3]=="e","Unticking Random did not restore manual control and retain the stop");
        check(IsWindowEnabled(panel.labels[3])&&IsWindowEnabled(panel.labels[4]),"Manual delivery labels remained disabled");
        catalog.positions["f"]={12000,500};catalog.locations["f"]={"depot","other"};catalog.incoming["other"]={"wood"};
        panel.selected={"a","depot","wood","b","depot","c","depot"};
        std::set<std::string> seenCities,seenCompanies;
        for(int n=0;n<64;++n){panel.setRandom(true);seenCities.insert(panel.selected[3]);seenCompanies.insert(panel.selected[4]);check(catalog.alongRoute("a",panel.selected[3],"c")&&catalog.valid(panel.route(),panel.body),"Random generated an invalid route");panel.setRandom(false);}
        check(seenCities.size()==2&&seenCompanies.size()==2,"Random choice did not use multiple compatible cities and companies");
        panel.status["job"]={{"active",true}};const auto activeSelection=panel.selected;panel.setRandom(true);check(panel.selected==activeSelection,"Random changed an active job's selections");
        panel.status["job"]={{"active",false}};panel.setRandom(false);panel.lastId="saved-delivery";
        const auto savedSelection=panel.selected;panel.setRandom(true);check(panel.selected==savedSelection,"Random changed a saved delivery before its result was loaded");
        panel.lastId.clear();panel.setRandom(false);panel.setTwoStop(false);panel.setRandom(true);
        check(IsWindowEnabled(panel.combos[3])&&IsWindowEnabled(panel.combos[4]),"Random preference disabled the single-job delivery fields");
        int minimum=0,maximum=0;SendMessageW(panel.percentSpin,UDM_GETRANGE32,reinterpret_cast<WPARAM>(&minimum),reinterpret_cast<LPARAM>(&maximum));
        check(minimum==1&&maximum==99&&reinterpret_cast<HWND>(SendMessageW(panel.percentSpin,UDM_GETBUDDY,0,0))==panel.percentEdit,"Percentage spinner range or buddy incorrect");
        SendMessageW(panel.percentSpin,UDM_SETPOS32,0,50);SendMessageW(panel.percentEdit,WM_KEYDOWN,VK_UP,0);SendMessageW(panel.percentEdit,WM_KEYUP,VK_UP,0);
        check(panel.remainingPercent()==51,"Percentage did not increase with the up arrow");
        SendMessageW(panel.percentSpin,UDM_SETPOS32,0,99);SendMessageW(panel.percentEdit,WM_KEYDOWN,VK_UP,0);SendMessageW(panel.percentEdit,WM_KEYUP,VK_UP,0);
        check(panel.remainingPercent()==99,"Percentage spinner exceeded maximum");
        SendMessageW(panel.percentSpin,UDM_SETPOS32,0,1);SendMessageW(panel.percentEdit,WM_KEYDOWN,VK_DOWN,0);SendMessageW(panel.percentEdit,WM_KEYUP,VK_DOWN,0);
        check(panel.remainingPercent()==1,"Percentage spinner fell below minimum");
        panel.lastId=live::uniqueId();panel.lastSession="spinner-session";panel.status["session_id"]=panel.lastSession;panel.submitted=live::utcMs();panel.render();
        check(!IsWindowEnabled(panel.percentEdit)&&!IsWindowEnabled(panel.percentSpin),"Pending dispatch did not lock both percentage controls");
        panel.lastId.clear();panel.lastSession.clear();panel.submitted=0;panel.status=live::Json::object();
        panel.status["trailer"]={{"connected",true},{"chain_type","single"},{"combination_known",true},{"trailer_count",3}};
        panel.selected={"a","depot","wood","b","depot","c","depot"};panel.choices();
        dispatchGame::select(false);panel.render();check(IsWindowEnabled(panel.combos[0]),"ATS triple did not enable route selection");
        dispatchGame::select(true);panel.render();check(IsWindowEnabled(panel.combos[0]),"ETS2 triple was rejected");
        check(GetWindowTextLengthW(panel.roadTrainWarning)>0,"ETS2 triple labelled single omitted warning");
        panel.status["trailer"]["trailer_count"]=2;panel.status["trailer"]["dolly_count"]=1;panel.render();check(IsWindowEnabled(panel.combos[0]),"ETS2 double plus dolly was rejected");
        panel.status["trailer"]["combination_known"]=false;panel.render();check(!IsWindowEnabled(panel.combos[0]),"Unverified combination enabled route selection");
        dispatchGame::select(false);panel.status["trailer"]["combination_known"]=true;panel.status["trailer"]["trailer_count"]=4;panel.render();check(IsWindowEnabled(panel.combos[0]),"ATS quad was rejected");
        check(GetWindowTextLengthW(panel.roadTrainWarning)==0,"ETS2 warning leaked into ATS");
        dispatchGame::select(true);panel.render();check(GetWindowTextLengthW(panel.roadTrainWarning)>0,"ETS2 quad omitted warning");
        panel.status["trailer"]["trailer_count"]=2;panel.status["trailer"]["dolly_count"]=0;panel.status["trailer"]["chain_type"]="b_double";panel.render();
        check(GetWindowTextLengthW(panel.roadTrainWarning)==0,"B-double incorrectly warned");
        panel.status["trailer"]["dolly_count"]=1;panel.render();
        wchar_t warning[128]={};GetWindowTextW(panel.roadTrainWarning,warning,128);
        check(std::wstring(warning)==L"over B-Double not recommended","HCT/A-double warning text missing");
        panel.online=false;panel.render();check(GetWindowTextLengthW(panel.roadTrainWarning)==0,"Offline stale warning retained");panel.online=true;
        panel.status["trailer"]["trailer_count"]=5;panel.render();check(!IsWindowEnabled(panel.combos[0]),"ETS2 accepted five trailers");
        dispatchGame::select(false);panel.render();check(!IsWindowEnabled(panel.combos[0]),"ATS accepted five trailers");
        panel.status["trailer"]["trailer_count"]=3;panel.setRandom(false);panel.setTwoStop(true);panel.setMultiDrop(true);
        auto stopsLocked=[&](){return !IsWindowEnabled(panel.combos[3])&&!IsWindowEnabled(panel.combos[4])&&!IsWindowEnabled(panel.stopEditorCombo)&&!IsWindowEnabled(panel.stopCountCombo)&&!IsWindowEnabled(panel.selectionCombo)&&!IsWindowEnabled(panel.generateButton);};
        auto helpContains=[&](const wchar_t* expected){wchar_t message[512]={};GetWindowTextW(panel.help,message,512);return std::wstring(message).find(expected)!=std::wstring::npos;};
        for(const bool ets:{false,true}){
            dispatchGame::select(ets);
            panel.selected.fill({});panel.intermediateDrops.assign(2,{});panel.editingDrop=0;panel.dropCount=3;panel.tripKey.clear();panel.choices();panel.render();
            check(IsWindowEnabled(panel.combos[0])&&!IsWindowEnabled(panel.combos[1])&&!IsWindowEnabled(panel.combos[2]),"Empty multi-drop did not start at pickup city");
            check(!IsWindowEnabled(panel.combos[5])&&!IsWindowEnabled(panel.combos[6])&&stopsLocked(),"Empty pickup unlocked later sections");
            check(!IsWindowEnabled(panel.distanceEdit)&&!IsWindowEnabled(panel.roundTripCheck)&&helpContains(L"Step 1"),"Pickup prerequisite missing from route preferences or guidance");
            choose(0,"a");
            check(IsWindowEnabled(panel.combos[1])&&!IsWindowEnabled(panel.combos[2])&&!IsWindowEnabled(panel.combos[5])&&stopsLocked(),"Pickup city alone unlocked cargo or deliveries");
            choose(1,"depot");
            check(IsWindowEnabled(panel.combos[2])&&!IsWindowEnabled(panel.combos[5])&&stopsLocked(),"Pickup company alone unlocked deliveries");
            choose(2,"wood");
            check(IsWindowEnabled(panel.combos[5])&&!IsWindowEnabled(panel.combos[6])&&stopsLocked(),"Complete pickup did not unlock only final city");
            check(IsWindowEnabled(panel.distanceEdit)&&IsWindowEnabled(panel.roundTripCheck)&&helpContains(L"Step 2"),"Final-destination stage lacks preferences or guidance");
            choose(5,"c");
            check(IsWindowEnabled(panel.combos[6])&&stopsLocked()&&helpContains(L"Choose final delivery company"),"Final city without company unlocked remaining deliveries");
            check(!IsWindowEnabled(panel.labels[4])&&!IsWindowEnabled(panel.percentLabel),"Locked delivery section labels were not muted");
            const auto incompleteSelection=panel.selected;const auto incompleteDrops=panel.intermediateDrops;const auto oldEditing=panel.editingDrop;
            SendMessageW(panel.stopEditorCombo,CB_SETCURSEL,1,0);panel.command(410,CBN_SELCHANGE);panel.command(412,BN_CLICKED);
            check(panel.selected==incompleteSelection&&panel.intermediateDrops==incompleteDrops&&panel.editingDrop==oldEditing,"Disabled stop controls changed an incomplete itinerary");
            choose(6,"depot");
            check(IsWindowEnabled(panel.combos[3])&&!IsWindowEnabled(panel.combos[4])&&IsWindowEnabled(panel.stopEditorCombo)&&IsWindowEnabled(panel.stopCountCombo)&&IsWindowEnabled(panel.selectionCombo)&&IsWindowEnabled(panel.generateButton),"Final company did not unlock stop planning");
            check(helpContains(L"Step 3")&&IsWindowEnabled(panel.percentLabel),"Unlocked stop planning retained disabled guidance");
            choose(3,"b");check(IsWindowEnabled(panel.combos[4]),"Delivery city did not unlock its company");choose(4,"depot");
            choose(5,"d");
            check(panel.selected[6].empty()&&stopsLocked(),"Changing final city did not relock stops until company was chosen");
            choose(5,"c");choose(6,"depot");choose(1,"depot");
            check(panel.selected[2].empty()&&!IsWindowEnabled(panel.combos[5])&&!IsWindowEnabled(panel.combos[6])&&stopsLocked(),"Changing pickup did not reset and relock downstream sections");
        }
        dispatchGame::select(false);
        panel.selected={"a","depot","wood","","","c","depot"};panel.generateDrops();panel.render();
        check(panel.dropRoutes().size()==3&&panel.dropRoutes().front().targetCity=="b"&&panel.dropRoutes()[1].targetCity=="f"&&panel.dropRoutes().back().targetCity=="c","Multi-drop generator did not retain ordered deliveries");
        const auto firstDrop=panel.intermediateDrops.front();
        SendMessageW(panel.stopEditorCombo,CB_SETCURSEL,1,0);panel.command(410,CBN_SELCHANGE);
        check(panel.editingDrop==1&&panel.selected[3]=="f"&&panel.intermediateDrops.front()==firstDrop,"Editing another delivery changed the first stop");
        choose(4,"other");check(panel.dropRoutes()[1].targetCompany=="other"&&panel.dropRoutes().front().targetCity=="b","Manual multi-drop did not preserve independent selections");
        check(std::none_of(panel.options[3].begin(),panel.options[3].end(),[](const ats::Choice& c){return c.id=="e";}),"Manual selection offered an off-route city");
        check(SendMessageW(panel.stopCountCombo,CB_GETCOUNT,0,0)==1,"Short route offered unavailable delivery counts");
        SetWindowTextW(panel.distanceEdit,L"1000");panel.command(413,EN_KILLFOCUS);
        SendMessageW(panel.stopCountCombo,CB_SETCURSEL,1,0);panel.command(409,CBN_SELCHANGE);check(panel.dropCount==4&&panel.intermediateDrops.size()==3&&panel.intermediateDrops[1][0]=="f","Changing stop count lost existing deliveries");
        for(const bool ets:{false,true}){
            dispatchGame::select(ets);
            const auto priorSelection=panel.selected;const auto priorDrops=panel.intermediateDrops;const auto priorCount=panel.dropCount;
            SendMessageW(panel.roundTripCheck,BM_SETCHECK,BST_CHECKED,0);panel.command(414,BN_CLICKED);
            check(!panel.roundTrip&&SendMessageW(panel.roundTripCheck,BM_GETCHECK,0,0)==BST_UNCHECKED,"Unavailable round trip stayed checked");
            check(panel.selected==priorSelection&&panel.intermediateDrops==priorDrops&&panel.dropCount==priorCount&&panel.preferredKm==1000,"Unavailable round trip destroyed the existing itinerary");
            check(panel.sendError.find("no different company")!=std::string::npos&&IsWindowEnabled(panel.combos[5])&&IsWindowEnabled(panel.generateButton),"Unavailable return did not explain the problem or keep one-way planning usable");
            check(panel.statusNeedsAttention()&&panel.statusPulseBright(),"Failed round-trip click did not draw attention to its error");
            panel.attentionStarted=0;panel.updateStatus(panel.attentionMessage,true,7000);
            check(!panel.statusPulseBright(),"Same error kept flashing after the attention period");
            SendMessageW(panel.roundTripCheck,BM_SETCHECK,BST_CHECKED,0);panel.command(414,BN_CLICKED);
            check(panel.statusPulseBright(),"Repeated failed round-trip click did not restart the brief pulse");
            // Reopen a preference saved by an older build, like the user's
            // Manchester/LkwLog/Canned Beef case (only the pickup accepts it).
            panel.roundTrip=true;panel.selected[5]="a";panel.selected[6].clear();panel.choices();panel.render();
            check(!panel.roundTrip&&panel.selected[5].empty()&&IsWindowEnabled(panel.combos[5])&&stopsLocked(),"Saved impossible round trip trapped final destination selection");
            check(live::readJson(panel.project/"multi_drop_preferences.json").at(dispatchGame::id).at("round_trip")==false,"Impossible saved round-trip preference was not corrected");
            choose(5,"c");choose(6,"depot");panel.generateDrops();panel.render();
        }
        dispatchGame::select(false);
        catalog.locations["a"].insert("other");SendMessageW(panel.roundTripCheck,BM_SETCHECK,BST_CHECKED,0);panel.command(414,BN_CLICKED);
        check(panel.selected[6]=="other"&&IsWindowEnabled(panel.generateButton)&&IsWindowEnabled(panel.combos[6])&&IsWindowEnabled(panel.roundTripCheck)&&IsWindowEnabled(panel.distanceEdit),"Only compatible return company was not selected automatically");
        choose(6,"other");panel.generateDrops();panel.render();
        check(panel.selected[5]=="a"&&!IsWindowEnabled(panel.combos[5])&&ats::tripFits(catalog,panel.dropRoutes(),panel.body,panel.tripChoices),"Round-trip selection failed");
        check(panel.options[6].size()==1&&panel.options[6][0].id=="other","Return offered original pickup depot");
        panel.online=false;panel.render();check(stopsLocked()&&!IsWindowEnabled(panel.distanceEdit)&&!IsWindowEnabled(panel.roundTripCheck),"Disconnected planner left route editing enabled");panel.online=true;panel.render();
        const auto preference=live::readJson(panel.project/"multi_drop_preferences.json");check(preference.at("ats").at("round_trip")==true&&preference.at("ats").at("preferred_km")==1000,"Trip preference not persisted");
        // Multiple compatible return depots still require an explicit choice.
        catalog.locations["a"].insert("second_return");catalog.incoming["second_return"]={"wood"};
        SendMessageW(panel.roundTripCheck,BM_SETCHECK,BST_UNCHECKED,0);panel.command(414,BN_CLICKED);
        SendMessageW(panel.roundTripCheck,BM_SETCHECK,BST_CHECKED,0);panel.command(414,BN_CLICKED);
        check(panel.roundTrip&&panel.options[6].size()==2&&panel.selected[6].empty()&&IsWindowEnabled(panel.combos[6])&&stopsLocked(),"Multiple return depots were silently chosen or left unselectable");
        choose(6,"second_return");panel.choices();panel.render();
        check(panel.selected[6]=="second_return"&&IsWindowEnabled(panel.generateButton),"Manual return company was not retained or failed to unlock planning");
        // A cargo/pickup change while round trip is on also must recover.
        catalog.locations["a"].erase("other");catalog.locations["a"].erase("second_return");panel.choices();panel.render();
        check(!panel.roundTrip&&IsWindowEnabled(panel.combos[5])&&panel.selected[6].empty(),"Lost return-company compatibility left the form locked");
        choose(5,"c");choose(6,"depot");panel.generateDrops();panel.render();
        panel.lastId=live::uniqueId();panel.lastSession="multi-session";panel.status["session_id"]=panel.lastSession;panel.submitted=live::utcMs();panel.render();
        check(!IsWindowEnabled(panel.stopCountCombo)&&!IsWindowEnabled(panel.stopEditorCombo)&&!IsWindowEnabled(panel.generateButton),"Pending multi-drop allowed itinerary edits");
        panel.lastId.clear();panel.lastSession.clear();panel.submitted=0;panel.setMultiDrop(false);panel.setTwoStop(false);panel.render();
        check(IsWindowEnabled(panel.combos[3]),"Single delivery did not recover after multi-drop");
        auto statusCaption=[&](HWND control){wchar_t caption[1024]={};GetWindowTextW(control,caption,1024);return std::wstring(caption);};
        panel.sendError="Example dispatch error";panel.render();
        check(panel.statusNeedsAttention()&&statusCaption(panel.statusText).find(L"ATTENTION REQUIRED\r\nExample dispatch error")==0,"Dispatch error lacked a visible attention prefix");
        check(statusCaption(statusHeading)==L"Dispatch status - attention","Error did not change the panel heading");
        panel.sendError.clear();panel.render();
        check(!panel.statusNeedsAttention()&&statusCaption(statusHeading)==L"Dispatch status","Cleared error did not restore ordinary status styling");
        panel.lastId="attention-test";panel.lastSession="attention-session";panel.status["session_id"]=panel.lastSession;
        for(const auto failure:{"rejected","failed","uncertain","ended_unconfirmed"}){
            panel.result={{"state",failure},{"message","Dispatch needs checking"}};panel.render();
            check(panel.statusNeedsAttention(),"Failed or unconfirmed dispatch receipt was not highlighted");
        }
        for(const auto success:{"delivered","cancelled"}){
            panel.result={{"state",success},{"message","Finished"}};panel.render();
            check(!panel.statusNeedsAttention(),"Normal completion or confirmed cancellation was labelled an error");
        }
        panel.lastId.clear();panel.lastSession.clear();panel.result=live::Json::object();
        panel.historyError="Could not save history";panel.render();check(panel.statusNeedsAttention(),"History-save error was not highlighted");panel.historyError.clear();
        panel.status["disabled"]=true;panel.render();check(panel.statusNeedsAttention(),"Disabled dispatcher was not highlighted");panel.status["disabled"]=false;
        panel.cancelMessage="Dispatch stopped; ATS did not confirm cancellation.";panel.render();check(panel.statusNeedsAttention(),"Unconfirmed cancellation was not highlighted");panel.cancelMessage.clear();
        panel.online=false;panel.render();check(!panel.statusNeedsAttention(),"Ordinary offline startup was labelled an error");panel.online=true;
        panel.updateStatus("Attention timing",true,1000);check(panel.statusPulseBright(),"Attention did not start bright");
        panel.updateStatus("Attention timing",true,2000);check(!panel.statusPulseBright()&&panel.attentionStarted==1000,"Timer refresh restarted the pulse");
        panel.updateStatus("Attention timing",true,3000);check(panel.statusPulseBright(),"Second slow pulse was missing");
        panel.updateStatus("Attention timing",true,5000);check(!panel.statusPulseBright()&&panel.statusNeedsAttention(),"Pulse did not settle to a steady alert");
        panel.updateStatus("Attention timing",true,10000);check(!panel.statusPulseBright()&&panel.attentionStarted==1000,"Unchanged error restarted pulsing");
        panel.attentionRequested=true;panel.updateStatus("Attention timing",true,11000);check(panel.statusPulseBright()&&panel.attentionStarted==11000,"Explicit retry did not draw attention again");
        panel.updateStatus("Different error",true,12000);check(panel.attentionStarted==12000,"New error did not restart attention");
        panel.updateStatus("Ready",false,13000);check(!panel.statusNeedsAttention()&&!panel.statusPulseBright()&&statusCaption(panel.statusText)==L"Ready","Normal status retained the error treatment");
        DestroyWindow(parent);
        std::cout<<"PASS: "<<count<<" isolated selection checks: staged multi-drop setup, route preferences and single/dual selection regressions.\n";
    }
};
int wmain(int argc,wchar_t** argv){try{if(argc!=2)throw std::runtime_error("Expected project path");LivePanelSelectionTest::run(argv[1]);return 0;}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
