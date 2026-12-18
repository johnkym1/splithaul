#pragma once

// ETS2 1.62.3.3: acceptance creates /model/symbol/unload.pmd via 0x5fadc0.
// The next player update (0x5fc420 -> 0x5e7ce0) dereferences its geometry
// without a null check. Prepare the same marker on an earlier SDK frame so
// streaming can finish before acceptance. Evidence: research/cargo-crash-20261205.
#ifdef GT_TARGET_ETS2
static bool pickupMarkerCodeMatches() {
    if(!activeHostHash||strcmp(activeHostHash,"055ec5343d53bd427de54b06eca74937f0d348dbb0c5d71862edddcf45e2db66"))return false;
    const unsigned char expected[]={0x40,0x55,0x41,0x55,0x41,0x56,0x48,0x8d,0x6c,0x24,0xb9,0x48,0x81,0xec,0xc0,0};
    unsigned char actual[sizeof(expected)];
    return readMemory(imageBase+0x5fadc0,actual,sizeof(actual))&&!memcmp(actual,expected,sizeof(expected));
}
#endif
static bool pickupMarkerReady(uintptr_t player) {
#ifdef GT_TARGET_ETS2
    uintptr_t marker=0,resource=0,geometry=0;float low=0,high=0;
    return pickupMarkerCodeMatches()&&word(player+0xa8,marker)&&liveUnit(marker)
        &&word(marker+0x120,resource)&&resource&&word(resource+0x18,geometry)&&geometry
        &&readMemory(geometry+0x38,&low,sizeof(low))&&readMemory(geometry+0x44,&high,sizeof(high))
        &&std::isfinite(low)&&std::isfinite(high)&&high>low;
#else
    (void)player;return true;
#endif
}
static bool preparePickupMarker(uintptr_t player) {
#ifdef GT_TARGET_ETS2
    if(!pickupMarkerCodeMatches()||!liveUnit(player))return false;
    using Prepare=void(__fastcall*)(uintptr_t);
    __try {reinterpret_cast<Prepare>(imageBase+0x5fadc0)(player);return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){nativeFault=true;return false;}
#else
    (void)player;return true;
#endif
}

struct PickupMarkerWait {
    bool pending=false;
    bool carried=false;
    ULONGLONG deadline=0;
    void start(ULONGLONG now,bool carry){pending=true;carried=carry;deadline=now+15000;}
    bool expired(ULONGLONG now)const{return now>=deadline;}
    void clear(){*this={};}
};
