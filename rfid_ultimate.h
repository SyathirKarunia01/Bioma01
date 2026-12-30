#pragma once
namespace CardOps { inline void service(const ID& id); }
namespace Telemetry {
using Chip=MFRC522;
using Status=Chip::StatusCode;
enum Operation { Poll, Select, Auth, Read, Write, PageWrite, Value, Count };
struct Metric {
  uint64_t total=0,calls=0,timed=0,ok=0,fail=0,timeout=0,collision=0,noCard=0;
  bool saturated=false;
  uint64_t average() const {return timed?total/timed:0;}
};
// RFID loop owns transactions, including synchronous chip self-test.
// Protect snapshots separately; never hold this lock across SPI.
static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static Metric metrics[Count];
void reset(){portENTER_CRITICAL(&mux);for(auto& m:metrics)m={};portEXIT_CRITICAL(&mux);}
void reset(Operation op){if(unsigned(op)>=Count)return;portENTER_CRITICAL(&mux);metrics[op]={};portEXIT_CRITICAL(&mux);}
Metric snapshot(Operation op){Metric m{};if(unsigned(op)>=Count)return m;portENTER_CRITICAL(&mux);m=metrics[op];portEXIT_CRITICAL(&mux);return m;}
constexpr uint32_t elapsed(uint32_t start,uint32_t end){return end-start;}
static_assert(elapsed(0xfffffff0u,0x10u)==32,"micros rollover");
constexpr uint64_t cappedAdd(uint64_t a,uint64_t b){return UINT64_MAX-a<b?UINT64_MAX:a+b;}
static_assert(cappedAdd(UINT64_MAX-2,3)==UINT64_MAX,"saturation");
Status record(Operation op,Status s,uint32_t us=0,bool timed=false){
  if(unsigned(op)>=Count)return s;
  portENTER_CRITICAL(&mux);
  auto& m=metrics[op];
  auto add=[&](uint64_t& counter,uint64_t delta=1){counter=cappedAdd(counter,delta);if(counter==UINT64_MAX)m.saturated=true;};
  add(m.calls);if(timed){add(m.timed);add(m.total,us);}
  if(s==Chip::STATUS_OK)add(m.ok);
  else if(s==Chip::STATUS_TIMEOUT&&op==Poll&&timed){add(m.fail);add(m.noCard);add(m.timeout);}
  else {add(m.fail);if(s==Chip::STATUS_TIMEOUT)add(m.timeout);if(s==Chip::STATUS_COLLISION)add(m.collision);}
  portEXIT_CRITICAL(&mux);return s;
}
static bool selected=false,readyToSelect=false,accessKnown=false,authKeyB=false;
static uint8_t access[4]{};
static int authSector=-1;
static bool recoverField=false;
bool online(){return version&&readerPower==ReaderPower::Awake;}
bool available(){return online()&&rfEnabled&&!inventoryResetPending;}
void invalidate(){selected=readyToSelect=accessKnown=authKeyB=false;authSector=-1;memset(access,0,sizeof access);reader.uid={};}
Status finish(){
  Status status=Chip::STATUS_OK;
  if(online()&&!inventoryResetPending){
    if(selected&&rfEnabled)status=reader.PICC_HaltA();
    reader.PCD_StopCrypto1();
  }
  if(status!=Chip::STATUS_OK)recoverField=true;
  invalidate();return status;
}
Status poll(bool wake,byte (&atqa)[2],byte& n){
  memset(atqa,0,sizeof atqa);n=0;
  if(!available()){invalidate();return record(Poll,Chip::STATUS_INVALID);}
  const auto halted=finish();
  if(halted!=Chip::STATUS_OK)return record(Poll,halted);
  byte size=sizeof atqa;uint32_t start=micros();
  auto s=wake?reader.PICC_WakeupA(atqa,&size):reader.PICC_RequestA(atqa,&size);
  if(s==Chip::STATUS_OK&&size!=sizeof atqa)s=Chip::STATUS_ERROR;
  if(s==Chip::STATUS_OK){readyToSelect=true;n=size;}else memset(atqa,0,sizeof atqa);
  return record(Poll,s,elapsed(start,micros()),true);
}
Status selectCard(){
  if(!available()){invalidate();return record(Select,Chip::STATUS_INVALID);}
  if(!readyToSelect||selected)return record(Select,Chip::STATUS_INVALID);
  invalidate();Chip::Uid uid{};uint32_t start=micros();
  auto s=reader.PICC_Select(&uid);const auto us=elapsed(start,micros());
  if(s==Chip::STATUS_OK){
    if(uidFits(uid.size,sizeof uid.uidByte)){reader.uid=uid;selected=true;}
    else {if(reader.PICC_HaltA()!=Chip::STATUS_OK)recoverField=true;s=Chip::STATUS_ERROR;}
  }
  return record(Select,s,us,true);
}
// Reject an unresolved UID branch instead of selecting one card arbitrarily.
Status selectUnbranched(bool type2Only){
  if(!available()||!readyToSelect||selected)return record(Select,Chip::STATUS_INVALID);
  invalidate();
  auto scan=[&]()->Status{
    Chip::Uid uid{};
    for(byte level=0;level<3;++level){
      reader.PCD_ClearRegisterBitMask(Chip::CollReg,0x80);
      constexpr byte selectCode[]={0x93,0x95,0x97};
      byte cmd[9]={selectCode[level],0x20},part[5]{},n=sizeof part,bits=0;
      auto s=reader.PCD_TransceiveData(cmd,2,part,&n,&bits,0,false);
      if(s!=Chip::STATUS_OK)return s;
      if(n!=5||bits||part[4]!=(part[0]^part[1]^part[2]^part[3]))return Chip::STATUS_ERROR;
      const bool tagged=level<2&&part[0]==0x88;
      if(type2Only&&tagged!=(level==0))return Chip::STATUS_ERROR;
      cmd[1]=0x70;memcpy(cmd+2,part,5);
      s=reader.PCD_CalculateCRC(cmd,7,cmd+7);
      if(s!=Chip::STATUS_OK)return s;
      byte sakFrame[3]{};n=sizeof sakFrame;bits=0;
      s=reader.PCD_TransceiveData(cmd,sizeof cmd,sakFrame,&n,&bits,0,true);
      if(s!=Chip::STATUS_OK)return s;
      if(n!=3||bits||bool(sakFrame[0]&4)!=tagged)return Chip::STATUS_ERROR;
      if(type2Only&&sakFrame[0]!=(level?0:4))return Chip::STATUS_ERROR;
      const byte count=tagged?3:4;
      if(unsigned(uid.size)+count>sizeof uid.uidByte)return Chip::STATUS_NO_ROOM;
      memcpy(uid.uidByte+uid.size,part+(tagged?1:0),count);uid.size+=count;
      if(!tagged){
        if(type2Only&&(uid.size!=7||sakFrame[0]!=0))return Chip::STATUS_ERROR;
        uid.sak=sakFrame[0];reader.uid=uid;selected=true;return Chip::STATUS_OK;
      }
      if(type2Only&&level!=0)return Chip::STATUS_ERROR;
    }
    return Chip::STATUS_ERROR;
  };
  const auto start=micros();const auto status=scan();
  if(status!=Chip::STATUS_OK)recoverField=true;
  return record(Select,status,elapsed(start,micros()),true);
}
Status selectType2Unbranched(){return selectUnbranched(true);}
auto kind()->Chip::PICC_Type{return available()&&selected?Chip::PICC_GetType(reader.uid.sak):Chip::PICC_TYPE_UNKNOWN;}
bool classicAddress(uint8_t address){const auto k=kind();return k==Chip::PICC_TYPE_MIFARE_4K||(k==Chip::PICC_TYPE_MIFARE_1K&&address<64);}
bool authenticated(uint8_t address){return classicAddress(address)&&authSector==int(sector(address))&&(reader.PCD_ReadRegister(Chip::Status2Reg)&0x08);}
bool permitted(uint8_t address,ClassicOp op){
  const unsigned group=rfidBlockGroup(address);
  return group<3&&accessKnown&&authenticated(address)&&rfidPermits(op,access[group],authKeyB);
}
bool writable(uint8_t address){return address&&permitted(address,ClassicOp::Write); }
Status authenticate(Chip::PICC_Command cmd,uint8_t address){
  if(!configured||!classicAddress(address)||authSector>=0||(cmd!=Chip::PICC_CMD_MF_AUTH_KEY_A&&cmd!=Chip::PICC_CMD_MF_AUTH_KEY_B))return record(Auth,Chip::STATUS_INVALID);
  uint32_t start=micros();auto s=reader.PCD_Authenticate(cmd,address,&key,&reader.uid);
  if(s==Chip::STATUS_OK&&(reader.PCD_ReadRegister(Chip::Status2Reg)&0x08)){authSector=sector(address);authKeyB=cmd==Chip::PICC_CMD_MF_AUTH_KEY_B;}
  else {if(s==Chip::STATUS_OK)s=Chip::STATUS_ERROR;finish();recoverField=true;}
  return record(Auth,s,elapsed(start,micros()),true);
}
// Public Type 2 window only. Called from the RFID loop after selection.
// CRC bytes are left intact for NFC::validFrame; Classic callers use readBlock.
// Raw READ contract: caller supplies opcode, page, CRC_A low/high.
// Driver n is capacity in / bytes out; bits is TX partial bits in / RX tail bits out.
// Only STATUS_OK publishes raw bytes (including response CRC); caller checks framing.
Status readPublicPages(byte (&command)[4],byte (&data)[18],byte& length,byte& bits){
  memset(data,0,sizeof data);length=0;bits=0;
  if(recoverField||kind()!=Chip::PICC_TYPE_MIFARE_UL||command[0]!=0x30||
     (command[1]!=3&&command[1]!=4))return record(Read,Chip::STATUS_INVALID);
  byte n=sizeof data;
  const uint32_t start=micros();
  // PCD_TransceiveData uses the RC522 timer and a software wait limit.
  auto s=reader.PCD_TransceiveData(command,sizeof command,data,&n,&bits,0,false);
  if(s==Chip::STATUS_OK&&n>sizeof data)s=Chip::STATUS_NO_ROOM;
  if(s==Chip::STATUS_OK)length=n;
  else {memset(data,0,sizeof data);bits=0;}
  return record(Read,s,elapsed(start,micros()),true);
}
Status readBlock(uint8_t address,byte (&data)[18],byte* length){
  const bool trailer=classicAddress(address)&&rfidBlockGroup(address)==3;
  const bool type2=kind()==Chip::PICC_TYPE_MIFARE_UL&&
    (address>=2&&address<=7);
  const bool ready=length&&*length>=18&&(type2||(trailer?authenticated(address):permitted(address,ClassicOp::Read)));
  if(trailer)accessKnown=false;
  memset(data,0,sizeof data);if(length)*length=0;
  if(!ready)return record(Read,Chip::STATUS_INVALID);
  byte n=sizeof data;uint32_t start=micros();auto s=reader.MIFARE_Read(address,data,&n);const auto us=elapsed(start,micros());
  if(s==Chip::STATUS_OK&&n!=sizeof data)s=Chip::STATUS_ERROR;
  if(s==Chip::STATUS_OK){
    uint16_t crc=0x6363;
    for(unsigned i=0;i<16;++i){const uint8_t x=data[i]^(crc&0xff);const uint8_t y=x^(x<<4);crc=(crc>>8)^(uint16_t(y)<<8)^(uint16_t(y)<<3)^(y>>4);}
    if(data[16]!=byte(crc)||data[17]!=byte(crc>>8))s=Chip::STATUS_CRC_WRONG;
  }
  if(s==Chip::STATUS_OK){
    *length=n;
    if(trailer){accessKnown=rfidValidateAccessBits(data,n,access)&&rfidTrailerAllows(access[3],authKeyB);
      // Never expose credential bytes; callers only need the access fields.
      memset(data,0,6);memset(data+10,0,8);
      if(!accessKnown){s=Chip::STATUS_INVALID;*length=0;memset(data,0,sizeof data);}
    }
  }else memset(data,0,sizeof data);
  return record(Read,s,us,true);
}
Status writeBlock(uint8_t address,byte (&data)[16]){
  if(readOnly||!writable(address))return record(Write,Chip::STATUS_INVALID);
  uint32_t start=micros();auto s=reader.MIFARE_Write(address,data,sizeof data);
  return record(Write,s,elapsed(start,micros()),true);
}
// Only the synchronous CardOps service may issue a page write, immediately
// after its target, CC, lock, config and confirmation checks.
class PageWriter {
  friend void CardOps::service(const ID&);
  static Status writePage(uint8_t address,byte (&data)[4]){
  if(readOnly||kind()!=Chip::PICC_TYPE_MIFARE_UL||address<4||address>7)return record(PageWrite,Chip::STATUS_INVALID);
  const uint32_t start=micros();
  byte cmd[8]={0xa2,address,data[0],data[1],data[2],data[3],0,0};
  auto s=reader.PCD_CalculateCRC(cmd,6,cmd+6);
  if(s==Chip::STATUS_OK){
    byte response=0,n=1,bits=0;
    // Short Type 2 ACK/NAK has no CRC. No automatic retry.
    s=reader.PCD_TransceiveData(cmd,sizeof cmd,&response,&n,&bits,0,false);
    if(s==Chip::STATUS_OK){
      if(n!=1||bits!=4)s=Chip::STATUS_ERROR;
      else switch(response&0x0f){
        case 0x0a:break; // The only response that leaves STATUS_OK.
        case 0x00:case 0x01:case 0x04:case 0x05:s=Chip::STATUS_MIFARE_NACK;break;
        default:s=Chip::STATUS_ERROR;break;
      }
    }
  }
  return record(PageWrite,s,elapsed(start,micros()),true);
}
};
enum class ValueOp : uint8_t { Increment, Decrement, Restore };
enum class ValueStage : uint8_t { Rejected, Command, Transfer, Verify, Verified };
struct ValueResult { Status status; ValueStage stage; };
ValueResult changeValue(uint8_t source,uint8_t destination,ValueOp op,int32_t amount,byte (&verified)[16]){
  memset(verified,0,sizeof verified);
  const auto start=micros();
  auto done=[&](Status status,ValueStage stage){return ValueResult{record(Value,status,elapsed(start,micros()),true),stage};};
  if(readOnly||!source||!destination||amount<0||(op==ValueOp::Restore&&amount!=0)||sector(source)!=sector(destination)||
     (op!=ValueOp::Restore&&source!=destination))return done(Chip::STATUS_INVALID,ValueStage::Rejected);
  ClassicOp permission;
  switch(op){case ValueOp::Increment:permission=ClassicOp::Increment;break;
    case ValueOp::Decrement:permission=ClassicOp::Decrement;break;
    case ValueOp::Restore:permission=ClassicOp::Restore;break;
    default:return done(Chip::STATUS_INVALID,ValueStage::Rejected);}
  if(!permitted(source,permission)||!permitted(destination,ClassicOp::Transfer)||!permitted(destination,ClassicOp::Read))
    return done(Chip::STATUS_INVALID,ValueStage::Rejected);
  byte before[18],n=sizeof before;int32_t value;
  auto status=readBlock(source,before,&n);
  if(status!=Chip::STATUS_OK)return done(status,ValueStage::Rejected);
  if(!rfidValidateValueBlock(before,n,value,source))return done(Chip::STATUS_INVALID,ValueStage::Rejected);
  const int64_t expected=int64_t(value)+(op==ValueOp::Increment?int64_t(amount):op==ValueOp::Decrement?-int64_t(amount):0);
  if(expected<INT32_MIN||expected>INT32_MAX)return done(Chip::STATUS_INVALID,ValueStage::Rejected);
  status=op==ValueOp::Increment?reader.MIFARE_Increment(source,amount):op==ValueOp::Decrement?reader.MIFARE_Decrement(source,amount):reader.MIFARE_Restore(source);
  if(status!=Chip::STATUS_OK)return done(status,ValueStage::Command);
  status=reader.MIFARE_Transfer(destination);
  if(status!=Chip::STATUS_OK)return done(status,ValueStage::Transfer);
  byte after[18];n=sizeof after;
  status=readBlock(destination,after,&n);
  // RESTORE copies the stored address byte, not the physical destination.
  if(status==Chip::STATUS_OK&&(!rfidValidateValueBlock(after,n,value,source)||value!=expected))status=Chip::STATUS_ERROR;
  if(status!=Chip::STATUS_OK)return done(status,ValueStage::Verify);
  memcpy(verified,after,16);return done(status,ValueStage::Verified);
}
}
