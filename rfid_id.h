#pragma once
#include <cstdint>

namespace RFID {
struct ID {uint8_t n,b[10];};
constexpr bool validUIDLength(unsigned length){
 return (length==4||length==7||length==10)&&length<=sizeof(ID::b);
}
constexpr bool uidFits(unsigned length,unsigned capacity){
 return validUIDLength(length)&&length<=capacity;
}
static_assert(uidFits(4,10)&&uidFits(7,10)&&uidFits(10,10)&&
 !uidFits(0,10)&&!uidFits(5,10)&&!uidFits(11,10)&&!uidFits(255,10)&&
 !uidFits(10,9)&&!uidFits(7,6),"RFID UID bounds");
}
