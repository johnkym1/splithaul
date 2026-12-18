#pragma once
#include "../dispatch_shared/protocol.h"
namespace ats {
inline bool remainingPlanReview(const live::Json& plan,const live::Json& receipt,const live::Json& status,const std::string& id,const std::string& original,uint64_t now) {
    try {
        if(!live::requestId(id)||!live::requestId(original)||!live::freshStatus(status,now)||status.at("session_id")==original||!status.at("can_queue").get<bool>()||status.at("job").at("active").get<bool>())return false;
        if(plan.at("plan_id")!=id||plan.at("session_id")!=original||receipt.at("session_id")!=original||receipt.at("request_id")!=plan.at("active_request_id"))return false;
        const auto phase=plan.at("state").get<std::string>();
        if(phase!="first_active"&&phase!="second_active"&&phase!="waiting_handoff")return false;
        const auto step=plan.value("multi_drop",false)?plan.at("current_stop").get<unsigned>():(plan.at("active_request_id")==id?1u:2u);
        const auto total=plan.value("multi_drop",false)?plan.at("stop_count").get<unsigned>():2u;
        if(step>=total)return false;
        const auto state=receipt.at("state").get<std::string>();
        const auto payload=receipt.value("payload",live::Json::object());
        const auto job=receipt.value("job",live::Json::object());
        // Delivery events may arrive after the game's active-job data clears.
        return (state=="loaded"||state=="delivered"||state=="ended_unconfirmed")&&(payload.value("expected_units",0u)>0||(job.value("payload_known",false)&&job.value("cargo_units",0u)>0));
    }catch(...){return false;}
}
inline bool planInCurrentSession(const live::Json& status,const std::string& id,const std::string& original) {
    try{return status.at("plan").at("plan_id")==id&&status.at("plan").at("session_id")==original;}catch(...){return false;}
}
}
