// Reproduce the observed null-geometry chain in isolated memory. No game calls.
#include "live_dispatch.cpp"
#include <iostream>
template<class T>static void put(std::vector<unsigned char>& b,size_t at,T v){memcpy(b.data()+at,&v,sizeof(v));}
static uintptr_t ptr(std::vector<unsigned char>& b){return reinterpret_cast<uintptr_t>(b.data());}
static unsigned checks=0;
static void check(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
int main(){try {for(const auto& build:hostBuilds){
    std::vector<unsigned char> image(0x600000),player(0x200),marker(0x200),resource(0x40),geometry(0x80);
    imageBase=ptr(image);check(selectHost(build.hash),"Pinned ETS2 host unavailable");
    const auto markerRva=pickupMarkerRva();check(markerRva!=0,"Missing pickup-marker mapping");
    const unsigned char prefix[]={0x40,0x55,0x41,0x55,0x41,0x56,0x48,0x8d,0x6c,0x24,0xb9,0x48,0x81,0xec,0xc0,0};
    memcpy(image.data()+markerRva,prefix,sizeof(prefix));
    check(pickupMarkerCodeMatches(),"Verified preparation routine rejected");
    check(!pickupMarkerReady(ptr(player)),"Missing marker accepted");
    put(player,0xa8,ptr(marker));put(marker,8,uint32_t(0x80000000));
    check(!pickupMarkerReady(ptr(player)),"Missing resource accepted");
    put(marker,0x120,ptr(resource));
    check(!pickupMarkerReady(ptr(player)),"Dec 5 crash: null geometry accepted");
    put(resource,0x18,uintptr_t(1));
    check(!pickupMarkerReady(ptr(player)),"Unreadable geometry accepted");
    put(resource,0x18,ptr(geometry));
    check(!pickupMarkerReady(ptr(player)),"Zero height would divide by zero");
    put(geometry,0x38,-1.0f);put(geometry,0x44,2.0f);
    check(pickupMarkerReady(ptr(player)),"Streamed marker rejected");
    put(geometry,0x44,std::numeric_limits<float>::quiet_NaN());
    check(!pickupMarkerReady(ptr(player)),"Invalid geometry accepted");put(geometry,0x44,2.0f);
    put(marker,8,uint32_t(0));check(!pickupMarkerReady(ptr(player)),"Expired marker accepted");put(marker,8,uint32_t(0x80000000));
    image[markerRva]=0;check(!pickupMarkerReady(ptr(player)),"Modified native routine accepted");image[markerRva]=prefix[0];
    activeHostHash="unknown";check(!pickupMarkerReady(ptr(player)),"Unverified host accepted");
    PickupMarkerWait wait;check(!wait.pending,"New request incorrectly pending");wait.start(1000,true);
    check(wait.pending&&wait.carried&&!wait.expired(15999),"Carry state/deadline lost");
    check(wait.expired(16000),"Loading timeout not bounded");wait.clear();
    check(!wait.pending&&!wait.carried,"Stopped request could resume");
    }
    std::cout<<"PASS: "<<checks<<" pickup-marker checks across all supported ETS2 builds, including captured null-geometry crash, invalid resources, host changes and timeout.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
