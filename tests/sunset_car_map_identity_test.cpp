#include "sunset_car_map_identity.h"
#include <cassert>
#include <iostream>
using namespace sunset;
static_assert(CarTextureNameHash("UNIVERSAL_TIRE_N")==0x13ccf4d8u);
static_assert(CarTextureNameHash("TREAD_N")==0x1a268b3cu);
static_assert(CarTextureNameHash("TREADR_N")==0x5ef7bdeeu);
static_assert(CarTextureNameHash("DAMAGE0_N")==0xadc991dbu);
static_assert(CarTextureNameHash("DOORLINE_N")==0xc6ede248u);
static_assert(CarTextureNameHash("SR_PLAIN_NORMAL")==0xbd2a1cbfu);
int main(){
    CarMapLookup ids{};
    assert(MatchCarMap(ids,{})==-1);
    ids[0]={0x83000000u,256,256,12};
    ids[1]={0x83001000u,128,64,12};
    assert(MatchCarMap(ids,ids[0])==0);
    assert(MatchCarMap(ids,ids[1])==1);
    assert(MatchCarMap(ids,{ids[0].data,128,256,12})==-1);
    assert(MatchCarMap(ids,{ids[0].data,256,256,14})==-1);
    ids[2]=ids[1];
    assert(MatchCarMap(ids,ids[1])==-2);
    PublishCarMapLookup(ids);
    assert(SnapshotCarMapLookup()==ids);
    PublishCarMapLookup({});
    assert(MatchCarMap(SnapshotCarMapLookup(),ids[0])==-1);
    std::cout<<"car map identity tests passed\n";
}
