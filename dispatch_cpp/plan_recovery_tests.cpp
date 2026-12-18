#include "../native_job_bridge/two_stop_state.h"
#include "plan_recovery.h"
#include "restart_match.h"
#include "job_history.h"
#include <iostream>
static unsigned checks=0;
static void check(bool ok,const char* message){++checks;if(!ok)throw std::runtime_error(message);}
template<class F>static bool rejects(F action){try{action();return false;}catch(...){return true;}}
int main(){try{
    for(bool ets:{false,true}){
        dispatchGame::select(ets);
        live::Request r;r.id=live::uniqueId();r.session=live::uniqueId();r.secondId=live::uniqueId();r.twoStop=true;r.remainingPercent=50;r.context="old context";r.trailer="original trailer";
        r.route={"outdr_flr_tl","galati","imp_otel","pleven","balkan_loco"};r.finalRoute=r.route;r.finalRoute.targetCity="sofia";r.finalRoute.targetCompany="dobr_ferm_bg";
        live::TwoStopRun original;original.start(r);original.firstUnits=28;original.finalUnits=14;original.unitMassKg=623.5999755859375;
        auto saved=original.json(r.session);live::TwoStopRun restored;restored.restore(r,saved);
        check(restored.firstUnits==28&&restored.finalUnits==14&&restored.currentId==r.id&&!restored.canHandoff(true,true,true),"Active first leg was replayed or lost its load");
        for(const auto state:{"second_assigning","second_loading","stopped","uncertain","complete"}){auto bad=saved;bad["state"]=state;check(rejects([&]{restored.restore(r,bad);}),"Unsafe/interrupted state resumed");}
        for(const auto key:{"plan_id","session_id","active_request_id","second_request_id"}){auto bad=saved;bad[key]=live::uniqueId();check(rejects([&]{restored.restore(r,bad);}),"Changed plan identity resumed");}
        auto bad=saved;bad["remaining_units"]=28;check(rejects([&]{restored.restore(r,bad);}),"Remaining load was doubled");
        bad=saved;bad["initial_units"]=0;check(rejects([&]{restored.restore(r,bad);}),"Empty saved load resumed");
        bad=saved;bad["final_route"]["destination_city_id"]="berlin";check(rejects([&]{restored.restore(r,bad);}),"Changed final destination resumed");
        restored.restore(r,saved);check(restored.delivered(r.id)&&restored.canHandoff(true,true,true),"Reviewed first delivery did not allow handoff");
        check(!restored.delivered(r.id),"Duplicate first delivery advanced twice");
        auto waiting=restored.json(r.session);restored.restore(r,waiting);check(restored.state=="waiting_handoff"&&restored.nextId()==r.secondId,"Confirmed handoff did not survive restart");
        restored.claimHandoff();check(restored.currentId==r.secondId&&restored.carriedUnits()==14&&!restored.canHandoff(true,true,true),"Second leg could be assigned twice");
        restored.state="second_active";auto second=restored.json(r.session);restored.restore(r,second);check(restored.dropIndex==1&&restored.delivered(r.secondId)&&restored.state=="complete","Final leg did not resume/complete");
        const auto now=live::utcMs();auto status=live::Json{{"protocol",live::protocolVersion},{"game",dispatchGame::id},{"online",true},{"updated_utc_ms",now},{"session_id",live::uniqueId()},{"can_queue",true},{"job",{{"active",false}}}};
        const auto route=live::routeJson(r.route);
        auto receipt=live::Json{{"request_id",r.id},{"session_id",r.session},{"state","loaded"},{"route",route},{"job",{{"active",true},{"route",route},{"market","cargo_market"},{"payload_known",true},{"cargo_units",28},{"cargo_mass_kg",17460.798828125},{"cargo_unit_mass_kg",623.5999755859375},{"loaded_known",true},{"cargo_loaded",true}}}};
        check(ats::remainingPlanReview(saved,receipt,status,r.id,r.session,now),"Completed first leg could not be reviewed");
        auto delivered=receipt;delivered["state"]="delivered";delivered["job"]=live::Json::object();delivered["payload"]={{"expected_units",28}};
        check(ats::remainingPlanReview(waiting,delivered,status,r.id,r.session,now),"Cleared job telemetry hid a confirmed handoff");
        auto other=status;other["job"]["active"]=true;check(!ats::remainingPlanReview(saved,receipt,other,r.id,r.session,now),"Review allowed while game job active");
        other=status;other["updated_utc_ms"]=now-10000;check(!ats::remainingPlanReview(saved,receipt,other,r.id,r.session,now),"Stale status allowed continuation");
        other=status;other["session_id"]=r.session;check(!ats::remainingPlanReview(saved,receipt,other,r.id,r.session,now),"Same session offered restart review");
        check(!ats::remainingPlanReview(second,receipt,status,r.id,r.session,now),"Final delivery offered another handoff");
        other=status;other["job"]=receipt["job"];check(ats::restartJobCandidate(receipt,other,r.id,r.session,now),"Matching active job did not resume");
        other["job"]["cargo_units"]=14;check(!ats::restartJobCandidate(receipt,other,r.id,r.session,now),"Changed cargo quantity resumed");
        const auto historyRoot=live::fs::temp_directory_path()/("splithaul-recovery-test-"+live::uniqueId());
        live::fs::create_directories(historyRoot/"confirmed_deliveries");
        receipt["protocol"]=live::protocolVersion;receipt["updated_utc_ms"]=now;
        live::writeJson(historyRoot/"confirmed_deliveries"/(r.session+"-"+r.id+".json"),{{"receipt",receipt},{"plan_id",r.id},{"stop",1},{"stop_count",2},{"confirmation",{{"source","user_confirmed"},{"confirmed_utc_ms",now}}}},false);
        ats::exportJobHistory(historyRoot,historyRoot/"empty-bridge",nullptr,true);
        const auto entries=ats::readHistoryEntries(historyRoot,nullptr);
        check(entries.size()==1&&entries[0].driverConfirmed&&entries[0].stop==1&&entries[0].stopCount==2&&entries[0].plan==r.id,"Reviewed first drop lost plan history or invented telemetry");
        r.dropRoutes={r.route,r.finalRoute,r.finalRoute};r.dropRoutes[2].targetCity="varna";r.dropIds={r.id,live::uniqueId(),r.secondId};
        r.finalRoute=r.dropRoutes.back();
        original.start(r);original.firstUnits=30;original.finalUnits=10;original.unitMassKg=500;
        original.delivered(r.id);original.claimHandoff();original.state="second_active";
        restored.restore(r,original.json(r.session));check(restored.dropIndex==1&&restored.carriedUnits()==20&&restored.delivered(r.dropIds[1]),"Multi-drop middle leg lost its position or units");
        restored.claimHandoff();check(restored.carriedUnits()==10&&restored.currentId==r.secondId,"Multi-drop final handoff lost remaining units");
    }
    std::cout<<"PASS: "<<checks<<" plan restart/review checks across ATS and ETS2.\n";return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
