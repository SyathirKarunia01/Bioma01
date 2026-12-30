#pragma once
#include <stddef.h>
#include <stdint.h>
// Masks: bit 0 = Key A, bit 1 = Key B; index is C1:C2:C3.
constexpr uint8_t readMask[]={3,3,3,2,3,2,3,0};
constexpr uint8_t writeMask[]={3,0,0,2,2,0,2,0};
constexpr uint8_t incMask[]={3,0,0,0,0,0,2,0};
constexpr uint8_t decTransferRestoreMask[]={3,3,0,0,0,0,3,0};
// Key A is never readable. Trailer permissions are not data permissions.
struct TrailerPermissions { uint8_t writeA, readAccess, writeAccess, readB, writeB; };
constexpr TrailerPermissions trailerPermissions[8]={
  {1,1,0,1,1},{1,1,1,1,1},{0,1,0,1,0},{2,3,2,0,2},
  {2,3,0,0,2},{0,3,2,0,0},{0,3,0,0,0},{0,3,0,0,0}
};
// keyB=false selects Key A; readable Key B cannot authenticate.
constexpr bool rfidTrailerAllows(unsigned condition, bool keyB){
  return condition<8 && (!keyB || !trailerPermissions[condition].readB)
    && (trailerPermissions[condition].readAccess & (keyB?2:1));
}
inline bool rfidValidateAccessBits(const uint8_t* b,size_t n,uint8_t (&c)[4]){
  // Invalid output must not look like the permissive condition 000.
  for(auto& x:c)x=8;
  if(!b||n<16)return false;
  unsigned a=b[7]>>4,d=b[8]&15,e=b[8]>>4;
  if((a^(b[6]&15))!=15||(d^(b[6]>>4))!=15||(e^(b[7]&15))!=15)return false;
  for(int i=0;i<4;++i)c[i]=((a>>i&1)<<2)|((d>>i&1)<<1)|(e>>i&1);
  return true;
}
// These masks describe permissions, not authentication or hardware success.
enum class ClassicOp : uint8_t { Read, Write, Increment, Decrement, Transfer, Restore, Count };
constexpr uint8_t rfidMask(ClassicOp op, unsigned c){
  return c>=8?0:op==ClassicOp::Read?readMask[c]:op==ClassicOp::Write?writeMask[c]:
    op==ClassicOp::Increment?incMask[c]:
    (op==ClassicOp::Decrement||op==ClassicOp::Transfer||op==ClassicOp::Restore)?decTransferRestoreMask[c]:0;
}
constexpr bool rfidPermits(ClassicOp op,unsigned c,bool keyB){return (rfidMask(op,c)&(keyB?2:1))!=0;}
constexpr unsigned InvalidBlockGroup=4;
constexpr unsigned rfidBlockGroup(unsigned b,bool four=true){
  return b>=(four?256u:64u)?InvalidBlockGroup:b<128?b%4:(b%16)/5;
}
// four=true selects Classic 4K; false selects Classic 1K. Block 0 is excluded.
constexpr bool rfidDataAddress(int b,bool four){return b>0&&rfidBlockGroup(b,four)<3;}

enum class ValueError : uint8_t { OK, Null, Short, Complement, Copy, AddressRedundancy, AddressMismatch };
inline ValueError rfidCheckValue(const uint8_t* b,size_t n,int32_t& value,int expectedAddress=-1){
  value=0;
  if(!b)return ValueError::Null;
  if(n<16)return ValueError::Short;
  uint32_t bits=0;
  for(unsigned i=0;i<4;++i){
    if(b[i]!=b[i+8])return ValueError::Copy;
    if(uint8_t(~b[i])!=b[i+4])return ValueError::Complement;
    bits|=uint32_t(b[i])<<(8*i);
  }
  if(b[12]!=b[14]||b[13]!=b[15]||uint8_t(~b[12])!=b[13])return ValueError::AddressRedundancy;
  if(expectedAddress!=-1&&expectedAddress!=b[12])return ValueError::AddressMismatch;
  value=bits<=INT32_MAX?int32_t(bits):int32_t(int64_t(bits)-4294967296LL);
  return ValueError::OK;
}
inline bool rfidValidateValueBlock(const uint8_t* b,size_t n,int32_t& value,int expectedAddress=-1){
  return rfidCheckValue(b,n,value,expectedAddress)==ValueError::OK;
}
inline const char* rfidValueError(ValueError e){
  switch(e){
    case ValueError::OK:return "OK";
    case ValueError::Null:return "NULL BUFFER";
    case ValueError::Short:return "BUFFER TOO SMALL";
    case ValueError::Complement:return "VALUE COMPLEMENT ERROR";
    case ValueError::Copy:return "VALUE COPY ERROR";
    case ValueError::AddressRedundancy:return "ADDRESS REDUNDANCY ERROR";
    case ValueError::AddressMismatch:return "VALUE ADDRESS MISMATCH";
    default:return "INVALID VALUE BLOCK";
  }
}
inline bool encodeValue(uint8_t* b,size_t n,int32_t value,uint8_t address){
  if(!b||n<16)return false;
  for(unsigned i=0;i<4;++i){b[i]=b[i+8]=uint8_t(uint32_t(value)>>(8*i));b[i+4]=uint8_t(~b[i]);}
  b[12]=b[14]=address;b[13]=b[15]=uint8_t(~address);
  int32_t decoded;
  return rfidValidateValueBlock(b,n,decoded,address)&&decoded==value;
}
