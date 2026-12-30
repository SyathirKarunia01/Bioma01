#include "rfid_memory.h"
#include <cstddef>
#include <cstdint>
#include <climits>

namespace {
// Independent expected rows from NXP Tables 7 and 8, ordered by C1:C2:C3.
constexpr std::uint8_t dataExpected[][6]={
  {3,3,3,3,3,3},{3,0,0,3,3,3},{3,0,0,0,0,0},{2,2,0,0,0,0},
  {3,2,0,0,0,0},{2,0,0,0,0,0},{3,2,2,3,3,3},{0,0,0,0,0,0}
};
constexpr TrailerPermissions trailerExpected[]={
  {1,1,0,1,1},{1,1,1,1,1},{0,1,0,1,0},{2,3,2,0,2},
  {2,3,0,0,2},{0,3,2,0,0},{0,3,0,0,0},{0,3,0,0,0}
};
template<class T, std::size_t N> constexpr std::size_t countOf(const T (&)[N]) { return N; }
constexpr std::size_t conditionCount = 8;
constexpr std::size_t opCount = static_cast<std::size_t>(ClassicOp::Count);
static_assert(opCount == 6 && static_cast<unsigned>(ClassicOp::Read) == 0 &&
  static_cast<unsigned>(ClassicOp::Write) == 1 && static_cast<unsigned>(ClassicOp::Increment) == 2 &&
  static_cast<unsigned>(ClassicOp::Decrement) == 3 && static_cast<unsigned>(ClassicOp::Transfer) == 4 &&
  static_cast<unsigned>(ClassicOp::Restore) == 5, "ClassicOp count and column order");
static_assert(countOf(dataExpected) == conditionCount && countOf(dataExpected[0]) == opCount &&
  countOf(readMask) == conditionCount && countOf(writeMask) == conditionCount &&
  countOf(incMask) == conditionCount && countOf(decTransferRestoreMask) == conditionCount &&
  countOf(trailerExpected) == conditionCount && countOf(trailerPermissions) == conditionCount,
  "Classic permission table dimensions");
constexpr bool denied(ClassicOp op,unsigned c){
  return rfidMask(op,c)==0 && !rfidPermits(op,c,false) && !rfidPermits(op,c,true);
}
constexpr bool rows(unsigned c=0,unsigned op=0){
  return c>=conditionCount?true:op>=opCount?rows(c+1,0):
    rfidMask(static_cast<ClassicOp>(op),c)==dataExpected[c][op] &&
    rfidPermits(static_cast<ClassicOp>(op),c,false)==bool(dataExpected[c][op]&1) &&
    rfidPermits(static_cast<ClassicOp>(op),c,true)==bool(dataExpected[c][op]&2) && rows(c,op+1);
}
constexpr bool trailers(unsigned c=0){
  return c>=conditionCount?true:
    trailerPermissions[c].writeA==trailerExpected[c].writeA&&
    trailerPermissions[c].readAccess==trailerExpected[c].readAccess&&
    trailerPermissions[c].writeAccess==trailerExpected[c].writeAccess&&
    trailerPermissions[c].readB==trailerExpected[c].readB&&
    trailerPermissions[c].writeB==trailerExpected[c].writeB&&
    (rfidTrailerAllows(c,false)==true)&&
    (rfidTrailerAllows(c,true)==(c>=3))&&trailers(c+1);
}
static_assert(rows(),"Data permissions");
static_assert(trailers(),"Trailer permissions");
constexpr bool invalidDataConditions(unsigned op=0){
  return op>=opCount || (denied(static_cast<ClassicOp>(op),8) &&
    denied(static_cast<ClassicOp>(op),UINT_MAX) && invalidDataConditions(op+1));
}
constexpr bool unknownDenied(ClassicOp op,unsigned c=0){
  return c>=conditionCount || (denied(op,c) && unknownDenied(op,c+1));
}
static_assert(!rfidTrailerAllows(8,false) && !rfidTrailerAllows(8,true) &&
  !rfidTrailerAllows(255,false) && !rfidTrailerAllows(255,true) && invalidDataConditions(),
  "Invalid condition");
static_assert(!rfidDataAddress(0,false)&&rfidDataAddress(62,false)&&!rfidDataAddress(63,false)&&!rfidDataAddress(64,false),"1K boundary");
static_assert(!rfidDataAddress(127,true)&&rfidDataAddress(128,true)&&rfidDataAddress(254,true)&&!rfidDataAddress(255,true)&&!rfidDataAddress(256,true),"4K boundary");
static_assert(!rfidDataAddress(-1,false) && !rfidDataAddress(-1,true) &&
  !rfidDataAddress(0,true) && !rfidDataAddress(INT_MAX,true), "Invalid data addresses");
static_assert(rfidBlockGroup(0,false)==0 && rfidBlockGroup(3,false)==3 &&
  rfidBlockGroup(4,false)==0 && rfidBlockGroup(62,false)==2 &&
  rfidBlockGroup(63,false)==3, "1K groups");
static_assert(rfidBlockGroup(127,true)==3 && rfidBlockGroup(128,true)==0 &&
  rfidBlockGroup(132,true)==0 && rfidBlockGroup(133,true)==1 &&
  rfidBlockGroup(137,true)==1 && rfidBlockGroup(138,true)==2 &&
  rfidBlockGroup(142,true)==2 && rfidBlockGroup(143,true)==3 &&
  rfidBlockGroup(144,true)==0 && rfidBlockGroup(254,true)==2 &&
  rfidBlockGroup(255,true)==3, "4K groups");
static_assert(rfidBlockGroup(64,false)==InvalidBlockGroup &&
  rfidBlockGroup(128,false)==InvalidBlockGroup && rfidBlockGroup(256)==InvalidBlockGroup &&
  rfidBlockGroup(UINT_MAX,false)==InvalidBlockGroup && rfidBlockGroup(UINT_MAX,true)==InvalidBlockGroup &&
  rfidBlockGroup(static_cast<unsigned>(-1))==InvalidBlockGroup,"Invalid groups");
static_assert(unknownDenied(static_cast<ClassicOp>(255)) && unknownDenied(ClassicOp::Count),
  "Unknown operation denied for both keys and all valid conditions");
// Independent sector-local maps: three data groups and one trailer.
constexpr unsigned smallGroups[] = {0,1,2,3};
constexpr unsigned largeGroups[] = {0,0,0,0,0,1,1,1,1,1,2,2,2,2,2,3};
constexpr unsigned expectedGroup(unsigned b) {
  return b < 128 ? smallGroups[b & 3] : largeGroups[(b - 128) & 15];
}
constexpr bool addresses(bool four, unsigned b=0) {
  return b == (four ? 256u : 64u) ||
    (rfidBlockGroup(b,four)==expectedGroup(b) &&
     rfidDataAddress(static_cast<int>(b),four)==(b!=0 && expectedGroup(b)!=3) &&
     addresses(four,b+1));
}
static_assert(addresses(false), "Every Classic 1K block");
static_assert(addresses(true), "Every Classic 4K block");
static_assert(!rfidDataAddress(INT_MIN,false) && !rfidDataAddress(INT_MIN,true) &&
  !rfidDataAddress(INT_MAX,false), "Signed address extremes");
static_assert(!rfidTrailerAllows(256,false) && !rfidTrailerAllows(259,true) &&
  !rfidTrailerAllows(UINT_MAX,false) && !rfidTrailerAllows(UINT_MAX,true),
  "Invalid trailer conditions must not alias valid conditions");
constexpr bool unknownOperations(unsigned op=opCount) {
  return op==256 || (unknownDenied(static_cast<ClassicOp>(op)) && unknownOperations(op+1));
}
static_assert(unknownOperations(), "Every unassigned operation byte denied");
} // namespace
