// Exercise production guards and preference handling against an isolated image.
// Only the two native entry calls are replaced; no game or user data is touched.
#define GT_TRAFFIC_TEST
#include "live_dispatch.cpp"
#include <iostream>
namespace nativeTraffic {float testValue=1;unsigned testCalls=0;bool testAccepted=true,testReadback=true;}
template<class T> static void put(std::vector<unsigned char>& bytes,size_t offset,T value){memcpy(bytes.data()+offset,&value,sizeof(value));}
static uintptr_t ptr(std::vector<unsigned char>& bytes){return reinterpret_cast<uintptr_t>(bytes.data());}
static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char**){try{
    using namespace nativeTraffic;
    std::vector<unsigned char> image(0x3800000),manager(0x700),definition(0x100);
    const char* testHash=supportedHash;
#ifndef GT_TARGET_ETS2
    if(argc>1)testHash="5b464cd13bfe4a1602de1bb9fdad8ef23f2b7a371ae48e9bfcb3634f326291c0";
#else
    if(argc>1)testHash="a94f930a4321ec4f1e984e4550b72667af50e8ae0a0cb9057c22dfa69755c485";
#endif
    imageBase=ptr(image);require(selectHost(testHash),"Pinned host rejected");
    const auto& build=*activeBuild();
    const auto testdescriptorRva=build.descriptor,testtableRva=build.table,testmanagerRva=build.manager;
    for(const auto& block:{build.getter,build.setter,build.commit,build.callback,build.managerCode})memcpy(image.data()+block.rva,block.bytes,block.size);
    put(image,testdescriptorRva,imageBase+testtableRva);put(image,testtableRva+8,imageBase+build.setter.rva);
    put(image,testdescriptorRva+0x98,imageBase+build.callback.rva);memcpy(image.data()+testdescriptorRva+8,"g_traffic",10);
    put(image,testmanagerRva,ptr(manager));put(manager,0x18,ptr(definition));put(definition,0x10,uint32_t(180));
    require(matches(),"Verified descriptor rejected");
    image[build.setter.rva+100]^=1;require(!matches(),"Changed interior code accepted");image[build.setter.rva+100]^=1;
    put(image,testdescriptorRva+0x120,uintptr_t(1));require(!matches(),"Alias accepted");put(image,testdescriptorRva+0x120,uintptr_t(0));
    image[testdescriptorRva+0xa1]=1;require(!matches(),"Readonly accepted");image[testdescriptorRva+0xa1]=0;
    activeHostHash="unknown";require(!matches(),"Unknown host accepted");selectHost(testHash);
    const auto ipc=fs::absolute(fs::path("build/traffic-test-data")/live::uniqueId());fs::create_directories(ipc);
    const auto sessionId=live::uniqueId();const DWORD thread=GetCurrentThreadId();
    live::writeJson(ipc/"request.json",Json{{"do_not_touch",true}});
    auto save=[&](const char* level){live::writeJson(ipc/"traffic_setting.json",Json{{"schema",1},{"game",dispatchGame::id},{"level",level},{"revision",live::uniqueId()}});};
    auto run=[&](){nativeTraffic::tick(ipc,sessionId,thread);return live::readJson(ipc/"traffic_status.json");};
    for(const auto* level:{"Off","Light","Medium","Heavy"}){
        save(level);auto status=run();require(status["state"]=="applied"&&status["level"]==level,"Level not confirmed");
        require(std::fabs(testValue-factors[levelIndex(level)])<.0001f,"Wrong factor");
        auto calls=testCalls;run();require(testCalls==calls,"Repeated native mutation");
    }
    require(testCalls==4,"Expected four actual changes");save("Off");
    nativeTraffic::tick(ipc,sessionId,0);require(testCalls==4,"Wrong thread applied setting");
    put(definition,0x10,uint32_t(70));require(run()["available"]==false&&testCalls==4,"Old baseline allowed live change");put(definition,0x10,uint32_t(180));
    put(image,testmanagerRva,uintptr_t(0));require(run()["available"]==false&&testCalls==4,"Missing world allowed live change");put(image,testmanagerRva,ptr(manager));
    save("arbitrary console command");run();require(testCalls==4,"Invalid level accepted");
    save("Off");testAccepted=false;require(run()["state"]=="failed"&&testCalls==5,"Native rejection confirmed");run();require(testCalls==5,"Fault retried");
    reset();testAccepted=true;testReadback=false;testValue=1;require(run()["state"]=="failed"&&testCalls==6,"Failed readback confirmed");
    reset();testReadback=true;require(run()["state"]=="applied"&&testCalls==7,"Saved preference not applied on restart");
    require(live::readJson(ipc/"request.json")["do_not_touch"]==true,"Traffic touched dispatch");
    std::cout<<"Live traffic integration passed: four levels, persistence, exact-code/descriptor/world/thread guards, readback, no retry after faults, dispatch isolation.\n";
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
