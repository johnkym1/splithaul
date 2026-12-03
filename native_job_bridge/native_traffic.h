#pragma once
// Each game's saved choice is intentional across its launches and profiles.
// Never rewrite a loaded SCS, execute arbitrary console text, or touch jobs.
#ifdef GT_TARGET_ETS2
#include "traffic_code.h"
#else
#include "traffic_code_ats.h"
#endif
namespace nativeTraffic {
#ifdef GT_TARGET_ETS2
inline constexpr uintptr_t descriptorRva=0x2da6da0,tableRva=0x2272ee0,managerRva=0x3715000;
inline constexpr const char* supportedHash="055ec5343d53bd427de54b06eca74937f0d348dbb0c5d71862edddcf45e2db66";
#else
inline constexpr uintptr_t descriptorRva=0x2dadb00,tableRva=0x2274270,managerRva=0x371bd78;
inline constexpr const char* supportedHash="63ecae85a070934530d9fd971d4d56e5479f1214d7077b403f79b8981c613e08";
#endif
inline bool fault=false;
inline int levelIndex(const std::string& level) {
    if(level=="Off")return 0;if(level=="Light")return 1;if(level=="Medium")return 2;if(level=="Heavy")return 3;return -1;
}
inline constexpr float factors[]={0.f,.35f,.65f,1.f};
inline constexpr const char* texts[]={"0","0.35","0.65","1"};
template<size_t N> bool code(uintptr_t rva,const unsigned char(&expected)[N]) {
    unsigned char actual[N];return readMemory(imageBase+rva,actual,N)&&memcmp(actual,expected,N)==0;
}
inline bool matches() {
    if(!activeHostHash||strcmp(activeHostHash,supportedHash))return false;
    using namespace trafficCode;
    if(!code(getterRva,getterBytes)||!code(setterRva,setterBytes)||!code(commitRva,commitBytes)||!code(callbackRva,callbackBytes)||!code(trafficCode::managerRva,managerBytes))return false;
    uintptr_t table=0,setter=0,callback=0,alias=0;char name[10]={};unsigned char readonly=1;
    const auto d=imageBase+descriptorRva;
    return word(d,table)&&table==imageBase+tableRva&&word(table+8,setter)&&setter==imageBase+setterRva&&
        word(d+0x98,callback)&&callback==imageBase+callbackRva&&word(d+0x120,alias)&&!alias&&
        readMemory(d+0xa1,&readonly,1)&&!readonly&&readMemory(d+8,name,sizeof(name))&&memcmp(name,"g_traffic",10)==0;
}
inline bool read(float& value) {
#ifdef GT_TRAFFIC_TEST
    extern float testValue;value=testValue;return true;
#else
    using Getter=float(__fastcall*)(uintptr_t);
    __try{value=reinterpret_cast<Getter>(imageBase+trafficCode::getterRva)(imageBase+descriptorRva);return std::isfinite(value);}
    __except(EXCEPTION_EXECUTE_HANDLER){fault=true;return false;}
#endif
}
inline bool set(int level) {
    if(level<0||level>3)return false;
#ifdef GT_TRAFFIC_TEST
    extern float testValue;extern unsigned testCalls;extern bool testAccepted,testReadback;
    ++testCalls;if(testReadback)testValue=factors[level];return testAccepted;
#else
    using Setter=unsigned char(__fastcall*)(uintptr_t,const char*);
    __try{return reinterpret_cast<Setter>(imageBase+trafficCode::setterRva)(imageBase+descriptorRva,texts[level])!=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){fault=true;return false;}
#endif
}
inline void reset(){fault=false;}
inline void tick(const std::filesystem::path& ipc,const std::string& sessionId,DWORD thread) {
    // Called on frame_end, including paused frames. Storage failures affect only
    // this feature; they cannot disable dispatch or retry a failed native call.
    try {
        live::Json status={{"schema",1},{"game",dispatchGame::id},{"pid",GetCurrentProcessId()},{"session_id",sessionId},
            {"updated_utc_ms",live::utcMs()},{"available",false},{"state","unavailable"}};
        uintptr_t manager=0,definition=0;uint32_t cap=0;
        const bool ready=!fault&&thread==GetCurrentThreadId()&&matches()&&word(imageBase+managerRva,manager)&&manager&&
            word(manager+0x18,definition)&&definition&&readMemory(definition+0x10,&cap,4)&&cap==180;
        if(ready){
            status["available"]=true;status["state"]="ready";
            float observed=0;
            if(!read(observed)){status["available"]=false;status["state"]="failed";}
            else {
                status["observed_factor"]=observed;
                const auto path=ipc/"traffic_setting.json";
                if(std::filesystem::exists(path)) {
                    const auto pref=live::readJson(path,4096);
                    const auto level=pref.at("level").get<std::string>(),revision=pref.at("revision").get<std::string>();
                    const int index=levelIndex(level);
                    if(pref.at("schema")!=1||pref.at("game")!=dispatchGame::id||index<0||!live::requestId(revision))throw std::runtime_error("Invalid traffic preference");
                    status["level"]=level;status["revision"]=revision;
                    if(std::fabs(observed-factors[index])>.0001f){
                        if(!set(index)||!read(observed)||std::fabs(observed-factors[index])>.0001f)fault=true;
                    }
                    status["observed_factor"]=observed;
                    status["state"]=!fault&&std::fabs(observed-factors[index])<.0001f?"applied":"failed";
                    status["available"]=!fault;
                }
            }
        }else if(fault)status["state"]="failed";
        live::writeJson(ipc/"traffic_status.json",status);
    }catch(const std::exception& ex){log((std::string("[GT_TELEMETRY] Traffic control: ")+ex.what()).c_str());}
}
}
