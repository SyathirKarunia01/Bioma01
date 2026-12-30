#pragma once
#include <SPI.h>
#include <MFRC522.h>
#include <Preferences.h>
#include <cstdint>
#include <climits>
#include <cstring>
#include "rfid_memory.h"
#include "rfid_id.h"
namespace Layout { extern bool english; }
#include "rfid_keyboard.h"
namespace RFID {
constexpr char displayName[]="RFID 13,56 MHZ";
constexpr uint8_t SS_PIN=4,RST_PIN=2,SCK_PIN=14,MOSI_PIN=13,MISO_PIN=15;
constexpr int MaxCards=24, MaxEvents=32;
struct Event {ID id; uint8_t allowed; uint32_t seq;};
struct Store {uint32_t magic; uint8_t count,head,used; uint32_t sequence; ID cards[MaxCards]; Event events[MaxEvents]; char labels[MaxCards][15]; uint16_t user[MaxCards]; uint8_t denied[MaxCards]; uint32_t time[MaxEvents]; uint8_t op[MaxEvents], auth[MaxEvents];};
Store db{0x52464931};
Preferences storage;
MFRC522 reader(SS_PIN,RST_PIN);
bool nv=false,saveOK=true,present=false, databaseWritable=false;
uint8_t version=0;
const char* health="NOT DETECTED";
const char* msg="";
ID latest{}, candidate{};
MFRC522::PICC_Type type=MFRC522::PICC_TYPE_UNKNOWN;
int screen=-1,option=0,index=0,offset=0;
uint8_t misses=0,block=1, payload[16]{},readback[16]{};
bool historyDirty=false; uint32_t historySaved=0; uint8_t lastAuth=0;
bool configured=false,writeReady=false,hasData=false,keyB=false,armed=false;
MFRC522::MIFARE_Key key{};
constexpr const char* names[]={"CARD SCANNER","CARD REGISTRATION","AUTHENTICATION","CARD DATABASE","DELETE CARD","MEMORY READER","MEMORY WRITER","SCAN HISTORY","CARD SETTINGS","EDIT CARD","MEMORY EXPLORER","ACCESS BITS","VALUE BLOCK","BALANCE MANAGER","OPERATION HISTORY","MULTI-TAG SCAN","CHIP DIAGNOSTICS","POWER MANAGEMENT","EDIT CARD DATA","DATA MANAGER","NFC CARD INSPECTOR","NTAG / UL READ ONLY","CARD COMPARISON",nullptr,nullptr,nullptr,"PERSISTENT SCANNER","SAVED SCANS","CARD DATA WRITER","ZERO FILL PAGES","WRITE VERIFICATION","ZERO FILL RESULT"};
enum class Mode { Root, Reader, Writer };
Mode activeMode=Mode::Root;
constexpr int readerMenu[]={20,5,21,22,2,11,0,15,17,16,26,27,1,3,7,10,14,19};
constexpr int writerMenu[]={6,12,8,28,29,30,31,13,18,19};
int menuSize(){return activeMode==Mode::Root?2:activeMode==Mode::Reader?int(sizeof readerMenu/sizeof *readerMenu):int(sizeof writerMenu/sizeof *writerMenu);}
const char* nfcText(const char* id,const char* en){return Layout::english?en:id;}
const char* menuLabel(int i){
  if(activeMode==Mode::Root)return i==0?"READER":"WRITER";
  if(i<0||i>=menuSize())return "";
  int route=activeMode==Mode::Reader?readerMenu[i]:writerMenu[i];
  if(route==20)return nfcText("INFO KARTU NFC","NFC CARD INFO");
  if(route==21)return nfcText("BACA MEMORI NFC","NFC MEMORY READ");
  if(route==22)return nfcText("BANDING KARTU","CARD COMPARISON");
  return route==8?"WRITE PERMISSION":names[route];
}
bool readOnly=true, policyConfirm=false;
constexpr bool readerRoutesSafe(){
  for(int route:readerMenu)if(route!=22&&route!=20&&route!=5&&route!=21&&route!=2&&route!=11&&route!=0&&route!=15&&route!=17&&route!=16&&route!=26&&route!=27&&route!=1&&route!=3&&route!=7&&route!=10&&route!=14&&route!=19)return false;
  return true;
}
constexpr bool writerRoutesSafe(){
  for(unsigned i=0;i<sizeof writerMenu/sizeof *writerMenu;++i){
    int route=writerMenu[i];
    if(route<0||route>=int(sizeof names/sizeof *names)||!names[route])return false;
    for(unsigned j=0;j<i;++j)if(writerMenu[j]==route)return false;
  }
  return true;
}
static_assert(writerRoutesSafe(),"Invalid writer routes");
static_assert(readerRoutesSafe(),"Reader routes must not mutate cards");
ID inventory[24]{};
uint8_t inventoryCount=0, sak=0, atqaBytes[2]{}, diagnosticError=0, diagnosticFifo=0;
bool inventoryActive=false, collision=false, atqaValid=false, rfEnabled=true, checkChip=false;
const char* inventoryStatus="B3 START";
const char* selfTest="NOT RUN";
uint32_t inventoryRestart=0;
bool inventoryResetPending=false;

uint16_t pollMs=180,cooldown=500;
uint32_t lastScan=0; ID logged{};
uint8_t rfResult=0;
enum class ReaderPower : uint8_t { Awake, Soft, Hard };
ReaderPower readerPower=ReaderPower::Awake;
uint8_t gainBits=0x40;
int powerItem=0;
constexpr uint8_t gainCodes[]={0,1,4,5,6,7};
constexpr uint8_t gainDb[]={18,23,33,38,43,48};
const char* powerActions[]={"RF ON/OFF","SOFT POWER DOWN","HARD POWER DOWN","WAKE / RETRY","RX GAIN"};
void applyRF(){
  reader.PCD_ClearRegisterBitMask(MFRC522::RFCfgReg,0x70);
  reader.PCD_SetRegisterBitMask(MFRC522::RFCfgReg,gainBits);
  if(rfEnabled)reader.PCD_AntennaOn();else reader.PCD_AntennaOff();
}

int mode=0;
uint8_t keyBlock=0;
ID keyCard{};
MFRC522::PICC_Type keyType=MFRC522::PICC_TYPE_UNKNOWN;
int keyRoute=-1, keyOperation=-1;
RFIDKeyboard keyboard;
int editor=0, dataKind=0;
unsigned sector(unsigned b){return b<128?b/4:32+(b-128)/16;}
int32_t amount=1, balance=0, expected=0;
uint8_t conditions[4]{}, prior[16]{};
ID editTarget{};
uint8_t editOriginal[16]{};
bool confirm=false, accessValid=false;
const char* valueModes[]={"VIEW / VERIFY","CREATE","INCREMENT","DECREMENT","RESTORE + TRANSFER"};
bool same(const ID& a,const ID& b){return a.n&&a.n<=sizeof a.b&&a.n==b.n&&!memcmp(a.b,b.b,a.n);}
bool valid(const ID& id){return validUIDLength(id.n);}
// Do not publish a UID unless both the driver and project buffers fit it.
static ID selectedID(const MFRC522::Uid& uid){
  ID id{};
  if(uidFits(uid.size,sizeof uid.uidByte)){
    id.n=uid.size;
    memcpy(id.b,uid.uidByte,id.n);
  }
  return id;
}
int rfidSearchDatabase(const ID& id){for(int i=0;i<db.count&&i<MaxCards;++i)if(same(id,db.cards[i]))return i;return -1;}
void hex(const uint8_t* b,int n,char* out){const char* d="0123456789ABCDEF";for(int i=0;i<n;++i){*out++=d[b[i]>>4];*out++=d[b[i]&15];}*out=0;}
bool persist(bool background=false, bool confirmedReset=false){
  static Store verify{};
  return saveOK=(databaseWritable||confirmedReset)&&nv&&StorageHealth::write(FactoryReset::rfid,"records",&db,sizeof db,background)
    &&storage.getBytesLength("records")==sizeof db
    &&storage.getBytes("records",&verify,sizeof verify)==sizeof verify
    &&!memcmp(&db,&verify,sizeof db);
}
namespace ScanStore { void restore(); }
void rfidLoadDatabase(){
  nv=storage.begin(FactoryReset::rfid,false);saveOK=nv;
  if(nv)readOnly=storage.getUChar("readonly-v1",1)!=0;
  if(nv){
    const uint16_t saved=storage.getUShort("cooldown",cooldown);
    if(saved<=5000&&saved%500==0)cooldown=saved;
  }
  Store tmp{};
  size_t bytes=0;
  nvs_handle_t handle;
  esp_err_t status=nvs_open(FactoryReset::rfid,NVS_READONLY,&handle);
  if(status==ESP_OK){status=nvs_get_blob(handle,"records",nullptr,&bytes);nvs_close(handle);}
  databaseWritable=nv&&status==ESP_ERR_NVS_NOT_FOUND;
  if(!databaseWritable)saveOK=false;
  if(status==ESP_OK&&(bytes==sizeof tmp||bytes==offsetof(Store,labels)||bytes==offsetof(Store,user))&&storage.getBytes("records",&tmp,sizeof tmp)==bytes && tmp.magic==db.magic && tmp.count<=MaxCards&&tmp.head<MaxEvents&&tmp.used<=MaxEvents){
    bool sane=true;for(int i=0;i<tmp.count;++i)sane&=valid(tmp.cards[i]);for(int i=0;i<MaxEvents;++i)if(tmp.events[i].seq)sane&=valid(tmp.events[i].id);for(const auto& label:tmp.labels)sane &= memchr(label,0,sizeof label)!=nullptr;for(int i=0;i<tmp.count;++i){sane &= tmp.denied[i]<=1;for(int j=0;j<i;++j)sane &= !same(tmp.cards[i],tmp.cards[j]);}if(sane){db=tmp;saveOK=databaseWritable=true;}
  }
  else if(bytes)saveOK=false;
}
namespace Telemetry { void invalidate(); }
void rfidHardwareInit(){
  if(readerPower==ReaderPower::Soft)reader.PCD_ClearRegisterBitMask(MFRC522::CommandReg,0x10);
  if(readerPower==ReaderPower::Hard){digitalWrite(RST_PIN,HIGH);delay(50);}
  static bool spiStarted=false;
  if(!spiStarted){SPI.begin(SCK_PIN,MISO_PIN,MOSI_PIN,SS_PIN);spiStarted=true;}
  reader.PCD_Init();
  Telemetry::invalidate();
  readerPower=ReaderPower::Awake;
  const auto v=reader.PCD_ReadRegister(MFRC522::VersionReg);
  present=false;version=(v!=0&&v!=255)?v:0;health=version?"OK":"NOT DETECTED";
  if(version)applyRF();
  Serial.printf("[RFID] %s version=0x%02X\n",health,unsigned(v));
}
void rfidDataInit(){if(!nv)rfidLoadDatabase();ScanStore::restore();}
void rfidScanHistory(const ID& id,uint8_t operation=0){
  if(!valid(id)||db.head>=MaxEvents||db.used>MaxEvents)return;
  db.time[db.head]=millis()/1000;db.op[db.head]=operation;db.auth[db.head]=operation?lastAuth:0;historyDirty=true;
  db.events[db.head]={id,uint8_t(rfidSearchDatabase(id)>=0),++db.sequence};db.head=(db.head+1)%MaxEvents;if(db.used<MaxEvents)++db.used;
}
bool dataBlock(int b,bool four){return rfidDataAddress(b,four);}
uint8_t checksum(const uint8_t* data){uint8_t crc=0;for(int i=0;i<15;++i){crc^=data[i];for(int j=0;j<8;++j)crc=(crc<<1)^((crc&128)?7:0);}return crc;}
#include "rfid_ultimate.h"
#include "rfid_scan_store.h"
#include "rfid_card_ops.h"
bool readAt(uint8_t address,uint8_t* data){if(!data)return false;byte buf[18]{},n=sizeof buf;const bool ok=Telemetry::readBlock(address,buf,&n)==MFRC522::STATUS_OK&&n==18;if(ok)memcpy(data,buf,16);else memset(data,0,16);RFIDKeyboard::erase(buf,sizeof buf);return ok;}
bool rfidReadBlock(uint8_t* data){return readAt(block,data);}
bool rfidVerifyWrittenData(){return rfidReadBlock(readback)&&!memcmp(payload,readback,16);}

void clearKey(){configured=false;keyCard={};keyRoute=keyOperation=-1;keyBlock=0;keyB=false;lastAuth=0;RFIDKeyboard::erase(&key,sizeof key);}
// A saved credential is not an authenticated session. Authenticate anew after SELECT.
const char* authorizeClassic(uint8_t address,int route){
  lastAuth=0;
  const int operation=(route==12||route==13||route==19)?mode:-1;
  if(!configured||!same(keyCard,latest)||keyType!=type||keyRoute!=route||keyOperation!=operation||sector(address)!=sector(keyBlock)){
    clearKey();keyCard=latest;keyType=type;keyBlock=address;keyRoute=route;keyOperation=operation;keyB=false;
    editor=5;return "KEY A/B REQUIRED";
  }
  const auto cmd=keyB?MFRC522::PICC_CMD_MF_AUTH_KEY_B:MFRC522::PICC_CMD_MF_AUTH_KEY_A;
  if(Telemetry::authenticate(cmd,address)!=MFRC522::STATUS_OK){clearKey();lastAuth=2;return "AUTHENTICATION FAILED";}
  lastAuth=1;return nullptr;
}
void rfidStopSession(){Telemetry::finish();}
// One bounded, same-card backup per selected data block. No trailer or keys.
struct BlockBackup {uint32_t format; ID id; uint8_t type,block,data[16]; uint32_t crc;};
uint32_t backupCRC(const BlockBackup& b){
  uint32_t crc=~0u;auto p=reinterpret_cast<const uint8_t*>(&b);
  for(size_t i=0;i<offsetof(BlockBackup,crc);++i){crc^=p[i];for(int j=0;j<8;++j)crc=(crc>>1)^((crc&1)?0xedb88320u:0);}
  return ~crc;
}
BlockBackup backup{};
BlockBackup deleteBackupTarget{};
bool loadBackup(){backup={};return nv&&storage.getBytesLength("block-backup")==sizeof backup&&storage.getBytes("block-backup",&backup,sizeof backup)==sizeof backup&&backup.format==1&&valid(backup.id)&&(backup.type==MFRC522::PICC_TYPE_MIFARE_1K||backup.type==MFRC522::PICC_TYPE_MIFARE_4K)&&dataBlock(backup.block,backup.type==MFRC522::PICC_TYPE_MIFARE_4K)&&backup.crc==backupCRC(backup);}
} // namespace RFID
#include "rfid_expansion.h"
namespace RFID {
enum class Outcome : uint8_t { Success, Pending, AuthFailed, ReadFailed, WriteFailed, VerifyFailed, AccessDenied, Cancelled, Uncertain };
Outcome operate(){
  armed=false;hasData=accessValid=false;lastAuth=0;
  const bool committing=confirm;
  if(!present||!valid(latest)||!same(candidate,latest)){confirm=false;msg="CARD CHANGED";return Outcome::Cancelled;}
  confirm=false;
  if(screen==19&&(mode<0||mode>1)){msg="INVALID CARD OP";return Outcome::Cancelled;}
  bool four=type==MFRC522::PICC_TYPE_MIFARE_4K;
  if(!four&&type!=MFRC522::PICC_TYPE_MIFARE_1K){msg="Bukan Classic 1K/4K";return Outcome::AccessDenied;}
  if(block>=(four?256:64)){msg="INVALID BLOCK";return Outcome::AccessDenied;}
  const bool valueWrite=(screen==12||screen==13)&&mode!=0;
  const bool changesCard=screen==6||valueWrite||(screen==19&&mode==1);
  if(changesCard){
    if(activeMode!=Mode::Writer||readOnly){msg="READ ONLY";return Outcome::AccessDenied;}
    if(!dataBlock(block,four)){msg="BLOCK PROTECTED";return Outcome::AccessDenied;}
    const int slot=rfidSearchDatabase(latest);
    if(slot>=0&&db.denied[slot]){msg="CARD ACCESS REVOKED";return Outcome::AccessDenied;}
  }else if((screen==5||screen==10||screen==18||screen==12||screen==13||screen==19)
           &&(block<128?(block%4==3):(block%16==15))){msg="TRAILER PROTECTED";return Outcome::AccessDenied;}
  if(const char* error=authorizeClassic(block,screen)){msg=error;return editor==5?Outcome::Pending:Outcome::AuthFailed;}
  uint8_t trailerRaw[16];
  if(!readAt(block<128?(block|3):(block|15),trailerRaw)){msg="TRAILER READ FAILED";return Outcome::ReadFailed;}
  const bool decoded=rfidValidateAccessBits(trailerRaw,sizeof trailerRaw,conditions);
  RFIDKeyboard::erase(trailerRaw,sizeof trailerRaw);
  if(!decoded){msg="ACCESS BITS INVALID";return Outcome::AccessDenied;}
  if(!rfidTrailerAllows(conditions[3],keyB)){msg=keyB&&trailerPermissions[conditions[3]].readB?"KEY B NOT AUTHENTICATABLE":"KEY NOT PERMITTED";return Outcome::AccessDenied;}
  accessValid=true;
  if(screen==2){msg="AUTH SUCCESS";return Outcome::Success;}
  const unsigned group=rfidBlockGroup(block,four);
  if(group>=4){msg="BLOCK OUT OF RANGE";return Outcome::AccessDenied;}
  unsigned c=conditions[group];
  if(screen==11){msg="ACCESS BITS OK";return Outcome::Success;}
  if(group==3){msg="TRAILER PROTECTED";return Outcome::AccessDenied;}
  if(!rfidPermits(ClassicOp::Read,c,keyB)){msg="READ RESTRICTED";return Outcome::AccessDenied;}
  uint8_t old[16];
  if(!rfidReadBlock(old)){msg="BLOCK READ ERROR";return Outcome::ReadFailed;}
  if(screen==5||screen==10||screen==18){memcpy(readback,old,16);hasData=true;msg="READ SUCCESS";return Outcome::Success;}
  if(screen==19&&mode==0){
    if(!dataBlock(block,four)){msg="BLOCK PROTECTED";return Outcome::AccessDenied;}
    if(!committing){memcpy(prior,old,16);confirm=true;msg="3 REPLACE BACKUP";return Outcome::Pending;}
    if(memcmp(prior,old,16)){msg="DATA CHANGED";return Outcome::Cancelled;}
    BlockBackup next{};next.format=1;next.id=latest;next.type=type;next.block=block;memcpy(next.data,old,16);next.crc=backupCRC(next);
    const bool stored=nv&&StorageHealth::write(FactoryReset::rfid,"block-backup",&next,sizeof next)&&loadBackup()&&same(backup.id,next.id)&&backup.type==next.type&&backup.block==next.block&&!memcmp(backup.data,next.data,16);
    msg=stored?"BACKUP VERIFIED":"BACKUP FAILED";return stored?Outcome::Success:Outcome::VerifyFailed;
  }
  if(screen==19){
    if(!loadBackup()||!same(backup.id,latest)||backup.type!=type||backup.block!=block){msg="BACKUP MISMATCH";return Outcome::Cancelled;}
    if(committing&&memcmp(payload,backup.data,16)){msg="BACKUP CHANGED";return Outcome::Cancelled;}
    memcpy(payload,backup.data,16);
  }
  bool value=screen==12||screen==13;
  if(changesCard&&(activeMode!=Mode::Writer||!dataBlock(block,four))){msg="READ ONLY";return Outcome::AccessDenied;}
  if(!value||mode==1){if(!rfidPermits(ClassicOp::Write,c,keyB)){msg="WRITE PROTECTED";return Outcome::AccessDenied;}}
  if(value){
    if(!dataBlock(block,four)){msg="MANUFACTURER PROTECTED";return Outcome::AccessDenied;}
    balance=0;
    if(mode<0||mode>4){msg="INVALID VALUE OP";return Outcome::AccessDenied;}
    if(mode!=1){
      const auto error=rfidCheckValue(old,sizeof old,balance,block);
      if(error!=ValueError::OK){msg=rfidValueError(error);return Outcome::AccessDenied;}
    }
    if(mode==0){memcpy(readback,old,16);hasData=true;msg="VALUE VERIFIED";return Outcome::Success;}
    if(mode>=2&&(!rfidPermits(ClassicOp::Transfer,c,keyB)||!rfidPermits(mode==2?ClassicOp::Increment:mode==3?ClassicOp::Decrement:ClassicOp::Restore,c,keyB)||((mode==2||mode==3)&&amount<0))){msg="VALUE RESTRICTED";return Outcome::AccessDenied;}
    int64_t result=mode==1?amount:int64_t(balance)+(mode==2?amount:mode==3?-int64_t(amount):0);
    if(result>INT32_MAX||result<INT32_MIN){msg="VALUE OVERFLOW";return Outcome::AccessDenied;}
    expected=result;
  }
  if(screen==6&&editTarget.n&&(!same(editTarget,latest)||memcmp(editOriginal,old,16))){msg="EDIT SOURCE CHANGED";return Outcome::Cancelled;}
  if(!committing){memcpy(prior,old,16);confirm=true;offset=0;msg="B3 CONFIRM / L/R BACK";return Outcome::Pending;}
  if(memcmp(prior,old,16)){msg="DATA CHANGED; CANCEL";return Outcome::Cancelled;}
  const int slot=rfidSearchDatabase(latest);
  if(readOnly){msg="READ-ONLY MODE ON";return Outcome::AccessDenied;}
  if(slot>=0&&db.denied[slot]){msg="CARD ACCESS REVOKED";return Outcome::AccessDenied;}
  if(!value){
    if(!Expansion::prepare(screen,payload)){msg=Expansion::prepareError;return Outcome::AccessDenied;}
    const auto status=Telemetry::writeBlock(block,payload);
    if(status!=MFRC522::STATUS_OK){
      msg=status==MFRC522::STATUS_INVALID?"WRITE REJECTED":"WRITE UNCERTAIN";
      return status==MFRC522::STATUS_INVALID?Outcome::WriteFailed:Outcome::Uncertain;
    }
    hasData=rfidReadBlock(readback);
    const bool read=hasData;
    bool verified=read&&!memcmp(payload,readback,16);
    msg=verified?(Expansion::clear()?"WRITE VERIFIED":"WR VERIFIED; JNL OPEN"):(read?"VERIFY MISMATCH":"WRITE UNCERTAIN");offset=0;if(!verified)hasData=false;return verified?Outcome::Success:read?Outcome::VerifyFailed:Outcome::Uncertain;
  }
  uint8_t verify[16];
  if(mode==1){
    uint8_t buf[16];if(!encodeValue(buf,sizeof buf,expected,block)||Telemetry::writeBlock(block,buf)!=MFRC522::STATUS_OK){msg="BLOCK WRITE ERROR";return Outcome::WriteFailed;}
    hasData=rfidReadBlock(verify)&&rfidValidateValueBlock(verify,sizeof verify,balance,block)&&balance==expected;
  }else{
    const auto operation=mode==2?Telemetry::ValueOp::Increment:mode==3?Telemetry::ValueOp::Decrement:Telemetry::ValueOp::Restore;
    const auto result=Telemetry::changeValue(block,block,operation,operation==Telemetry::ValueOp::Restore?0:amount,verify);
    if(result.status!=MFRC522::STATUS_OK){
      msg=result.stage==Telemetry::ValueStage::Transfer?"TRANSFER UNCERTAIN":result.stage==Telemetry::ValueStage::Verify?"VALUE UNCERTAIN":result.stage==Telemetry::ValueStage::Command?"VALUE COMMAND FAILED":"VALUE REJECTED";
      return (result.stage==Telemetry::ValueStage::Verify||result.stage==Telemetry::ValueStage::Transfer)?Outcome::Uncertain:Outcome::WriteFailed;
    }
    hasData=rfidValidateValueBlock(verify,sizeof verify,balance,block)&&balance==expected;
  }
  if(hasData)memcpy(readback,verify,16);else balance=0;
  msg=hasData?"OPERATION SUCCESS":"VERIFY FAILED";
  return hasData?Outcome::Success:Outcome::VerifyFailed;

}
} // namespace RFID
#include "nfc_tools.h"
namespace RFID {
void clearCardSession(){
  clearKey();if(editor!=6&&editor!=7){keyboard.reset();editor=0;}
  armed=confirm=hasData=accessValid=writeReady=false;candidate={};editTarget={};
  memset(readback,0,sizeof readback);memset(prior,0,sizeof prior);
  memset(payload,0,sizeof payload);memset(editOriginal,0,sizeof editOriginal);
  memset(conditions,0,sizeof conditions);balance=expected=0;


}

// Called by the main loop before handing ownership to another page/reset.
void leave(){
  rfidStopSession();
  clearCardSession();
  keyboard.reset();editor=0;
  present=collision=atqaValid=false;
  latest={};
  CardOps::lost("CANCELLED");
  ScanStore::pending={};
  ScanStore::lost(ScanStore::tr("PEMINDAI DITUTUP","SCANNER CLOSED"));
  NFC::reset();
  Expansion::open(Expansion::Closed);
  // Preserve a pending field reset: it may have already disabled the antenna.
  inventoryActive=false;
}

void rfidUpdate(uint32_t now){
  CardOps::tick(now);
  NFC::tick(millis());
  // Periodic deadlines run even without a successful poll or SELECT.
  Expansion::tick(millis());
  Expansion::load();
  if(historyDirty&&now-historySaved>=60000){historySaved=now;if(persist(true))historyDirty=false;}
  if(readerPower!=ReaderPower::Awake){Expansion::lost(Expansion::text("PEMBACA BELUM SIAP","READER UNAVAILABLE"));CardOps::lost("READER SLEEP");NFC::lost(NFC::NotReady);return;}
  if(checkChip){
    checkChip=false;
    if(!version)selfTest="SPI ERROR";
    else if(version!=0x90&&version!=0x91&&version!=0x92&&version!=0x88)selfTest="UNKNOWN VERSION";
    else {
      // Run exclusively in the same loop that owns all other RC522/SPI access.
      NFC::lost(NFC::NotReady);rfidStopSession();clearCardSession();ScanStore::pending={};CardOps::lost("SELF TEST");
      const bool passed=reader.PCD_PerformSelfTest();
      rfidHardwareInit();
      selfTest=!version?"SPI ERROR":passed?"PASS":"FAIL";
      return;
    }
  }
  static uint32_t at=0;if(now-at<(inventoryActive?55:pollMs))return;at=now;
  uint8_t v=reader.PCD_ReadRegister(MFRC522::VersionReg);
  if(v==0||v==255){Expansion::lost(Expansion::text("PEMBACA TAK ADA","READER UNAVAILABLE"));NFC::lost(NFC::Missing);ScanStore::lost(ScanStore::tr("PEMBACA TAK ADA","READER UNAVAILABLE"));clearCardSession();CardOps::lost("READER UNAVAILABLE");inventoryActive=false;inventoryResetPending=false;Telemetry::recoverField=false;inventoryStatus="READER UNAVAILABLE";armed=confirm=false;version=0;Telemetry::invalidate();health="NOT DETECTED";present=false;return;}
  if(v!=version){CardOps::lost("READER UNAVAILABLE");NFC::lost(NFC::NotReady);clearCardSession();rfidHardwareInit();return;}
  health="OK";
  diagnosticError=reader.PCD_ReadRegister(MFRC522::ErrorReg);
  diagnosticFifo=reader.PCD_ReadRegister(MFRC522::FIFOLevelReg)&0x7F;
  if(!rfEnabled){Expansion::lost(Expansion::text("RF MATI","RF OFF"));NFC::lost(NFC::RFOff);ScanStore::lost(ScanStore::tr("RF MATI","RF OFF"));CardOps::lost("RF OFF");health="RF OFF";return;}
  if(Telemetry::recoverField&&!inventoryResetPending){
    Expansion::lost("RF RECOVERING");
    CardOps::lost("RF RECOVERING");
    NFC::lost(NFC::Recovering);
    Telemetry::recoverField=false;Telemetry::invalidate();
    present=false;atqaValid=false;reader.PCD_AntennaOff();
    inventoryRestart=now;inventoryResetPending=true;return;
  }
  if(inventoryResetPending){
    CardOps::lost("RF RECOVERING");
    NFC::lost(NFC::Recovering);
    if(now-inventoryRestart<15)return;
    reader.PCD_AntennaOn();inventoryResetPending=false;
    if(screen==15)inventoryActive=true;
    return; // Allow the field to settle before REQA.
  }
  if(inventoryActive){
    if(CardOps::active())CardOps::stop("INVENTORY BUSY","INVENTARIS AKTIF");
    byte answer[2], size=2;
    auto rc=Telemetry::poll(false,answer,size);
    if(rc==MFRC522::STATUS_TIMEOUT){inventoryActive=false;inventoryStatus="NO MORE RESPONSES";return;}
    if(rc==MFRC522::STATUS_COLLISION){collision=true;inventoryActive=false;inventoryStatus="COLLISION: STOPPED";return;}
    const auto selection=rc==MFRC522::STATUS_OK?Telemetry::selectCard():MFRC522::STATUS_INVALID;
  if(rc!=MFRC522::STATUS_OK||selection!=MFRC522::STATUS_OK){inventoryActive=false;inventoryStatus="SELECTION FAILED";return;}
    const ID id=selectedID(reader.uid);
    auto halted=Telemetry::finish();
    if(!valid(id)||halted!=MFRC522::STATUS_OK){inventoryActive=false;inventoryStatus="UID / HALT ERROR";return;}
    for(int j=0;j<inventoryCount;++j)if(same(inventory[j],id)){inventoryActive=false;inventoryStatus="DUPLICATE RESPONSE";return;}
    if(inventoryCount>=sizeof inventory/sizeof inventory[0]){inventoryActive=false;inventoryStatus="CAPACITY REACHED";return;}
    inventory[inventoryCount++]=id;
    inventoryStatus=inventoryCount==24?"CAPACITY REACHED":"CARD HALTED";
    inventoryActive=inventoryCount<24;
    return;
  }
  if(CardOps::op.state==CardOps::State::Confirm&&CardOps::operationRoute())return;
  if(screen==15||(screen==16&&Expansion::view==Expansion::Closed)||screen==17)return;
  const bool cardOp=CardOps::active();
  const bool expansionActive=Expansion::view!=Expansion::Closed;
  byte atqa[2],n=2;auto rc=Telemetry::poll(NFC::route()||present||CardOps::active(),atqa,n);
  if(!present&&!NFC::route()&&rc==MFRC522::STATUS_TIMEOUT){n=2;rc=Telemetry::poll(true,atqa,n);}
  collision=rc==MFRC522::STATUS_COLLISION;
  atqaValid=rc==MFRC522::STATUS_OK&&n==2;
  if(atqaValid)memcpy(atqaBytes,atqa,2);
  if(collision&&(configured||editor==2||editor==5))clearCardSession();
  if(collision&&(armed||confirm)){armed=confirm=false;msg="COLLISION: CANCELLED";}
  rfResult=rc;
  if(rc==MFRC522::STATUS_TIMEOUT){Expansion::lost(Expansion::text("KARTU DILEPAS","CARD REMOVED"));NFC::lost(NFC::NoCard);ScanStore::lost(ScanStore::tr("KARTU DILEPAS","CARD REMOVED"),true);if(!misses&&present){clearCardSession();present=false;msg="CARD REMOVED";}CardOps::lost("CARD REMOVED");ScanStore::pending={};if(++misses>=3){present=false;misses=3;confirm=false;candidate={};if(armed){armed=false;msg="Kartu tidak hadir";}}return;}
  if(collision){if(cardOp||expansionActive)Telemetry::recoverField=true;Expansion::lost(Expansion::text("BANYAK KARTU","MULTIPLE CARDS"));NFC::lost(NFC::Multi);clearCardSession();present=false;ScanStore::lost(ScanStore::tr("BANYAK KARTU","MULTIPLE CARDS"));CardOps::lost("MULTIPLE CARDS");rfidStopSession();msg="COLLISION: CANCELLED";return;}
  const auto selection=rc==MFRC522::STATUS_OK?((NFC::route()||expansionActive)?Telemetry::selectUnbranched(false):cardOp?Telemetry::selectType2Unbranched():Telemetry::selectCard()):MFRC522::STATUS_INVALID;
  // A failed SELECT may leave a tag mid-selection; recover before the next NFC poll.
  if((NFC::route()&&rc==MFRC522::STATUS_OK&&selection!=MFRC522::STATUS_OK)||
     ((cardOp||expansionActive)&&(rc!=MFRC522::STATUS_OK||selection!=MFRC522::STATUS_OK)))
    Telemetry::recoverField=true;
  if(rc!=MFRC522::STATUS_OK||selection!=MFRC522::STATUS_OK){Expansion::lost(Expansion::text("SELEKSI GAGAL","SELECT FAILED"));NFC::lost(rc==MFRC522::STATUS_OK?(selection==MFRC522::STATUS_COLLISION?NFC::Multi:NFC::SelectFailed):NFC::PollFailed);ScanStore::lost(ScanStore::tr("SELEKSI GAGAL","SELECT FAILED"));clearCardSession();CardOps::lost("SELECTION FAILED");ScanStore::pending={};health="ERROR";present=false;armed=confirm=false;atqaValid=false;msg="SELECTION FAILED";return;}
  static uint32_t expansionSelectEvent=0;
  ++expansionSelectEvent; // Only after a successful SELECT.
  misses=0;const uint8_t selectedSAK=reader.uid.sak;
  const ID id=selectedID(reader.uid);
  if(valid(id)){
    const auto selectedType=reader.PICC_GetType(reader.uid.sak);
    bool fresh=!present||!same(latest,id)||type!=selectedType||sak!=selectedSAK;present=true;latest=id;type=selectedType;sak=selectedSAK;
    if(fresh){if(Expansion::target.n&&(!same(Expansion::target,id)||Expansion::targetSak!=selectedSAK))Expansion::lost(Expansion::text("KARTU BERUBAH","CARD CHANGED"));clearCardSession();const int slot=rfidSearchDatabase(id);Buzzer::notify(millis(),slot>=0&&!db.denied[slot]?65:180);if(!same(NFC::live.id,id)||activeMode!=Mode::Reader)hasData=accessValid=false;lastAuth=0;if(!same(logged,id)||now-lastScan>=cooldown){rfidScanHistory(id);logged=id;lastScan=now;}}
    if(screen==1&&!candidate.n){candidate=id;msg="B3: simpan UID";}
    if(!collision)NFC::capture(id);
    if(Expansion::view!=Expansion::Closed){Expansion::service(millis(),expansionSelectEvent);if(Telemetry::finish()!=MFRC522::STATUS_OK)Expansion::lost("RF RECOVERING");else Expansion::complete();return;}
    if(activeMode==Mode::Writer&&CardOps::route()){
      CardOps::service(id);
      if(Telemetry::finish()!=MFRC522::STATUS_OK)CardOps::lost("RF RECOVERING");
      else CardOps::complete();
      return;
    }
    if(screen==26){ScanStore::observe(id);rfidStopSession();return;}
    if(NFC::route()){
      NFC::service();
      if(NFC::scanState==NFC::Multi)Telemetry::recoverField=true;
      // Do not publish a verified read from a session that could not be closed.
      if(Telemetry::finish()!=MFRC522::STATUS_OK)NFC::lost(NFC::Recovering);
      else if(NFC::commitReady){
        // HALT expects silence; only a fresh SELECT confirms presence.
        NFC::tick(millis());
        if(!NFC::commitReady)return;
        byte answer[2]{}, size=0;
        const auto wake=Telemetry::poll(true,answer,size);
        if(wake!=MFRC522::STATUS_OK){
          NFC::lost(wake==MFRC522::STATUS_TIMEOUT?NFC::NoCard:
                    wake==MFRC522::STATUS_COLLISION?NFC::Multi:NFC::PollFailed);
          if(wake!=MFRC522::STATUS_TIMEOUT)Telemetry::recoverField=true;
          return;
        }
        const auto selected=Telemetry::selectUnbranched(false);
        if(selected!=MFRC522::STATUS_OK){
          NFC::lost(selected==MFRC522::STATUS_COLLISION?NFC::Multi:
                    selected==MFRC522::STATUS_TIMEOUT?NFC::NoCard:NFC::SelectFailed);
          Telemetry::recoverField=true;
          return;
        }
        NFC::Scan observed{};
        observed.id=selectedID(reader.uid);
        observed.sak=reader.uid.sak;
        observed.kind=reader.PICC_GetType(observed.sak);
        observed.aq=size==sizeof answer;
        if(observed.aq)memcpy(observed.atqa,answer,sizeof answer);
        if(Telemetry::finish()!=MFRC522::STATUS_OK)NFC::lost(NFC::Recovering);
        else NFC::complete(observed);
      }
      return;
    }
    if(armed){if(!collision&&same(candidate,id)){const auto outcome=operate();Serial.printf("[RFID] route=%d outcome=%u\n",screen,unsigned(outcome));if(outcome==Outcome::Success)rfidScanHistory(id,screen==2?1:screen==5||screen==10||screen==18?2:screen==6?3:screen==11?4:screen==19?(mode?7:6):5);}else {armed=false;confirm=false;msg="UID berubah; batal";}}
  }else {Expansion::lost(Expansion::text("SELEKSI GAGAL","SELECT FAILED"));NFC::lost(NFC::SelectFailed);present=false;ScanStore::pending={};CardOps::lost("SELECTION FAILED");}
  rfidStopSession();
}
// Configure with an owner-supplied key via USB serial; never echo or persist it.
int nibble(char c){if(c>='0'&&c<='9')return c-'0';if(c>='A'&&c<='F')return c-'A'+10;if(c>='a'&&c<='f')return c-'a'+10;return -1;}
bool decode(const char* s,uint8_t* out,int n){if(strlen(s)!=size_t(n*2))return false;for(int i=0;i<n;++i){int h=nibble(s[2*i]),l=nibble(s[2*i+1]);if(h<0||l<0)return false;out[i]=h*16+l;}return true;}
char labelEdit[15]{};
void openKeyboard(int stage,int kind,bool masked=false){
  const bool ok=keyboard.start(kind,masked,stage==6?0:masked?12:kind==2?2:1,
    stage==6?14:stage==7?5:masked?12:kind==2?32:16,!masked&&kind==2?2:1);
  editor=ok?stage:0;
  msg=ok?"":ScanStore::tr("SETELAN TIDAK SAH","INVALID SETUP");
}
ID editIDTarget{};
void enter(){static bool initialized=false;if(!initialized){rfidHardwareInit();if(!nv)rfidDataInit();initialized=true;}else if(readerPower==ReaderPower::Awake&&!version)rfidHardwareInit();if(readerPower==ReaderPower::Awake&&version&&rfEnabled)reader.PCD_AntennaOn();CardOps::lost("CANCELLED");screen=-1;option=0;activeMode=Mode::Root;NFC::reset();Expansion::open(Expansion::Closed);present=false;latest={};keyboard.reset();editor=0;clearCardSession();}
int editSlot=-1, field=0; uint16_t editID=0; bool editDenied=false, resetPending=false;
bool keyboardActive(){return editor==2||editor==4||editor==6||editor==7;}
bool button(int i,bool held){
  switch(i){
    case Buttons::Up: case Buttons::Down: case Buttons::Left:
    case Buttons::Right: case Buttons::Ok: case Buttons::Back: break;
    default: return false;
  }
  i=Buttons::logicalAction(static_cast<Buttons::Action>(i),held);
  if(i==Buttons::Back)held=false;
  const bool vertical=i==Buttons::Up||i==Buttons::Down;
  const bool horizontal=i==Buttons::Left||i==Buttons::Right;
  // Long OK is Back; horizontal presses retain their local meaning.
  if(!editor&&Expansion::input(i,held))return false;
  if(held&&i==Buttons::Left&&!editor&&!armed&&!confirm&&!(screen==5&&hasData)&&
     (screen==2||screen==5||screen==6||screen==18||screen==19||(screen>=10&&screen<=13))){
    clearKey();writeReady=hasData=accessValid=false;editor=1;return false;
  }
  if(held&&(i==Buttons::Left||i==Buttons::Right)&&
     (editor==5||editor==3||screen==9||screen==17||screen==12||screen==13||
      screen==10||screen==11||screen==26||screen==27||
      (confirm&&(screen==6||screen==19))||((screen==5||screen==18)&&hasData)||screen==6))held=false;
  if(!keyboardActive()&&held&&i==Buttons::Left&&screen==3){screen=4;candidate={};msg="";return false;}
  if(!keyboardActive()&&held&&i==Buttons::Left&&screen==16){Expansion::open(Expansion::Performance);return false;}
  if(!keyboardActive()){
  if(activeMode==Mode::Writer&&CardOps::input(i,held))return false;
  if(ScanStore::input(i,held))return false;
  if(NFC::route()&&i==Buttons::Back)NFC::reset();
  if(screen<26&&NFC::input(i,held))return false;
  if(!editor&&!armed&&!confirm&&held&&((i==Buttons::Up&&screen==16)||(i==Buttons::Right&&screen==3))){Expansion::open(screen==16?Expansion::Performance:Expansion::Health);return false;}
  if(!editor&&!armed&&!confirm&&held&&i==Buttons::Right&&(screen==10||screen==16)){Expansion::open(screen==10?Expansion::Map:Expansion::Compatibility);return false;}
  if(!editor&&!armed&&!confirm&&held&&i==Buttons::Right&&(screen==14||screen==19)){Expansion::open(Expansion::Recovery);return false;}
  }
  if(editor){
    if(editor==5){
      if(held)return false;
      if(i==Buttons::Back){if(Expansion::awaitingSampleKey)Expansion::lost("CANCELLED");clearKey();editor=0;return false;}
      if(horizontal)keyB=i==Buttons::Right;
      if(i==Buttons::Ok)openKeyboard(2,2,true);
      return false;
    }
    if(editor==1){
      if(held)return false;
      if(i==Buttons::Back){editor=0;return false;}
      if(vertical){int n=type==MFRC522::PICC_TYPE_MIFARE_4K?256:64;block=(block+n+(i==Buttons::Down?1:-1))%n;}
      if(i==Buttons::Ok){editor=screen==6?3:0;msg="B3 RUN";}
      return false;
    }
    if(editor==3){
      if(held)return false;
      if(i==Buttons::Back){editor=0;return false;}
      if(vertical||horizontal)dataKind=(dataKind+((i==Buttons::Up||i==Buttons::Left)?3:1))%4;
      if(i==Buttons::Ok){editTarget={};if(dataKind==3){memset(payload,0,16);editor=0;writeReady=true;offset=0;msg="ERASE: ZERO BLOCK";}else openKeyboard(4,dataKind); }
      return false;
    }
    int action=keyboard.button(i,held);
    if(!held&&action==0)msg="";
    if(action<0){if(editor==2){if(Expansion::awaitingSampleKey)Expansion::lost("CANCELLED");clearKey();}keyboard.reset();editor=0;confirm=false;return false;}
    if(action!=1)return false;
    int length=0;const char* input=keyboard.result(length);
    if(!input)return false;
    if(editor==6||editor==7){
      if(editor==6&&length<=14){memset(labelEdit,0,sizeof labelEdit);memcpy(labelEdit,input,length);}
      else if(editor==7){
        uint32_t value=0;
        for(int j=0;j<length;++j)value=value*10+uint32_t(input[j]-'0');
        if(value>65535){keyboard.retry();msg=ScanStore::tr("ID MAKS 65535","ID MAX 65535");return false;}
        editID=uint16_t(value);
      }
      keyboard.reset();editor=0;return false;
    }
    if(editor==2){
      if(!present||collision||!same(keyCard,latest)||keyType!=type){clearKey();keyboard.reset();editor=0;msg="CARD CHANGED";return false;}
      if(!decode(input,key.keyByte,6)){keyboard.retry();msg=Layout::english?"ENTER 12 HEX DIGITS":"ISI 12 DIGIT HEX";return false;}
      configured=true;keyboard.reset();editor=0;msg=ScanStore::tr("KUNCI SIAP: OK ULANG","KEY READY: OK RETRY");
    }else if(action==1){
      uint8_t next[16]{};
      if(length<0||length>(dataKind==2?32:16)||(!length&&dataKind!=3)||(dataKind==2&&(length%2||!decode(input,next,length/2)))){keyboard.retry();msg=Layout::english?"INVALID LENGTH":"PANJANG TIDAK VALID";return false;}
      if(dataKind!=2)memcpy(next,input,length);
      memcpy(payload,next,16);keyboard.reset();editor=0;screen=6;writeReady=true;offset=0;msg=ScanStore::tr("OK CEK AKSES","OK CHECK ACCESS");
    }
    return false;
  }
  if(screen==8){
    if(held)return false;
    if(i==Buttons::Back){
      if(policyConfirm||resetPending){policyConfirm=resetPending=false;msg="";}
      else {screen=-1;offset=0;}
      return false;
    }
    if(i==Buttons::Left||i==Buttons::Right){offset=1-offset;policyConfirm=resetPending=false;msg="";return false;}
    if(i!=Buttons::Ok)return false;
    if(offset==1){
      if(!policyConfirm)policyConfirm=true;
      else {policyConfirm=false;const uint8_t next=!readOnly;
        if(nv&&storage.putUChar("readonly-v1",next)==1&&storage.getUChar("readonly-v1",2)==next){readOnly=next;msg="SAVE VERIFIED";}
        else {readOnly=true;msg="NVS NOT VERIFIED";}
      }
    }else if(!resetPending)resetPending=true;
    else {
      resetPending=false; const Store old=db;db=Store{0x52464931};
      if(persist(false,true)){databaseWritable=true;historyDirty=false;index=0;candidate={};msg="RESET VERIFIED";}
      else {db=old;databaseWritable=false;msg="RESET NOT VERIFIED";}
    }
    return false;
  }
  if(screen==3&&held&&i==Buttons::Up){screen=4;candidate={};msg="";return false;}
  if(screen==18&&activeMode==Mode::Writer&&!held&&i==Buttons::Ok&&hasData){
    editTarget=latest;memcpy(editOriginal,readback,16);dataKind=2;openKeyboard(4,2);char initial[33];hex(readback,16,initial);if(!keyboard.seed(initial)){keyboard.reset();editor=0;}return false;
  }
  if(screen==9){
    if(held)return false;
    if(i==Buttons::Back){screen=editSlot<0?1:3;editIDTarget={};memset(labelEdit,0,sizeof labelEdit);return false;}
    if(i==Buttons::Up||i==Buttons::Down){field=(field+(i==Buttons::Up?3:1))%4;msg="";}
    if(i!=Buttons::Ok)return false;
    if(field==0){openKeyboard(6,0);if(!keyboard.seed(labelEdit))msg=ScanStore::tr("GANTI LABEL LAMA","REPLACE OLD LABEL");return false;}
    if(field==1){char initial[6];snprintf(initial,sizeof initial,"%u",unsigned(editID));openKeyboard(7,1);keyboard.seed(initial);return false;}
    if(field==2){editDenied=!editDenied;return false;}
    int slot=editSlot;
    if(db.count>MaxCards||!valid(editIDTarget)||
       (slot<0?(db.count>=MaxCards||rfidSearchDatabase(editIDTarget)>=0):
       (slot>=db.count||!same(db.cards[slot],editIDTarget)))){
      msg=ScanStore::tr("UID SALAH / PENUH","INVALID UID / FULL");return false;
    }
    const Store old=db;
    if(slot<0){slot=db.count++;db.cards[slot]=editIDTarget;}
    memcpy(db.labels[slot],labelEdit,sizeof labelEdit);db.user[slot]=editID;db.denied[slot]=editDenied;
    if(!persist()){db=old;msg=ScanStore::tr("NVS BELUM TERBUKTI","NVS NOT VERIFIED");return false;}
    msg=ScanStore::tr("SIMPAN TERVERIFIKASI","SAVE VERIFIED");
    editIDTarget={};memset(labelEdit,0,sizeof labelEdit);candidate={};screen=editSlot<0?1:3;
    return false;
  }
  if(i==Buttons::Back&&(confirm||resetPending)){armed=confirm=resetPending=false;candidate={};msg="CANCELLED";return false;}
  if(i==Buttons::Back){checkChip=false;if(inventoryResetPending&&rfEnabled&&version&&readerPower==ReaderPower::Awake)applyRF();inventoryActive=inventoryResetPending=false;armed=false;confirm=false;resetPending=false;clearKey();writeReady=false;editTarget={};if(screen<0){if(activeMode!=Mode::Root){option=activeMode==Mode::Writer?1:0;activeMode=Mode::Root;return false;}if(readerPower==ReaderPower::Awake&&version)reader.PCD_AntennaOff();return true;}screen=-1;return false;}
  if(held)return false;
  int step=(i==Buttons::Up||i==Buttons::Left)?-1:(i==Buttons::Down||i==Buttons::Right)?1:0;
  if(screen<0){
    if(option<0||option>=menuSize())option=0;
    if(step)option=(option+step+menuSize())%menuSize();
    if(i==Buttons::Ok){
      if(activeMode==Mode::Root){activeMode=option?Mode::Writer:Mode::Reader;option=0;return false;}
      screen=activeMode==Mode::Reader?readerMenu[option]:writerMenu[option];
      if(screen==28||screen==29)CardOps::reset();
      ScanStore::pending={};ScanStore::notice="";ScanStore::clearing=ScanStore::deleting=false;
      index=offset=mode=0;candidate={};msg="";hasData=accessValid=false;
      if(screen==8){policyConfirm=resetPending=false;}
    }return false;
  }
  if(screen==15){
    if(i==Buttons::Ok&&!inventoryActive&&!inventoryResetPending){
      if(!rfEnabled||!version){inventoryStatus="READER UNAVAILABLE";return false;}
      // Reset the field, so previously halted cards return to IDLE.
      rfidStopSession();clearCardSession();reader.PCD_AntennaOff();inventoryCount=0;index=0;collision=false;present=false;
      inventoryStatus="FIELD RESET";inventoryRestart=millis();inventoryResetPending=true;
    }else if(step&&inventoryCount)index=(index+step+inventoryCount)%inventoryCount;
    return false;
  }
  if(screen==16){if(step)offset=1-offset;if(i==Buttons::Ok&&!inventoryResetPending&&readerPower==ReaderPower::Awake)checkChip=true;return false;}
  if(screen==17){
    if(vertical&&step)powerItem=(powerItem+step+5)%5;
    if(inventoryResetPending||checkChip)return false;
    if(i==Buttons::Ok&&powerItem==3){clearCardSession();rfidHardwareInit();present=false;return false;}
    if(!version||readerPower!=ReaderPower::Awake)return false;
    if(powerItem==4&&horizontal&&step){
      unsigned g=0;while(g<5&&gainCodes[g]!=(gainBits>>4))++g;
      gainBits=gainCodes[(int(g)+step+6)%6]<<4;applyRF();
    }
    if(i==Buttons::Ok&&powerItem<3){
      rfidStopSession();clearCardSession();ScanStore::pending={};CardOps::lost("READER UNAVAILABLE");
      present=false;latest={};collision=atqaValid=false;
      if(powerItem==0){rfEnabled=!rfEnabled;applyRF();}
      if(powerItem==1){reader.PCD_AntennaOff();reader.PCD_SetRegisterBitMask(MFRC522::CommandReg,0x10);readerPower=ReaderPower::Soft;}
      if(powerItem==2){reader.PCD_AntennaOff();pinMode(RST_PIN,OUTPUT);digitalWrite(RST_PIN,LOW);readerPower=ReaderPower::Hard;}
    }
    return false;
  }
  if(screen==0&&step)offset=(offset+step+3)%3;
  if(armed)return false;
  if(screen==19){
    if(confirm&&horizontal&&mode!=1)return false;
    if(step){if(vertical&&!confirm){mode=(mode+step+4)%4;offset=0;msg="";}else if(horizontal)offset=(offset+step+4)%4;return false;}
    if(i!=Buttons::Ok)return false;
    if(mode==2){msg=loadBackup()?"CRC OK / LOCAL NVS":"NO VALID BACKUP";return false;}
    if(mode==3){
      if(!confirm){if(loadBackup()){deleteBackupTarget=backup;confirm=true;msg="OK CONFIRM DELETE";}else msg="NO VALID BACKUP";}
      else {
        confirm=false;
        if(!loadBackup()||memcmp(&backup,&deleteBackupTarget,offsetof(BlockBackup,crc))||backup.crc!=deleteBackupTarget.crc){msg="BACKUP CHANGED";return false;}
        nvs_handle_t h;
        esp_err_t result=nvs_open(FactoryReset::rfid,NVS_READWRITE,&h);
        if(result==ESP_OK){
          result=nvs_erase_key(h,"block-backup");
          if(result==ESP_OK)result=nvs_commit(h);
          nvs_close(h);
        }
        bool erased=false;
        if(result==ESP_OK&&nvs_open(FactoryReset::rfid,NVS_READONLY,&h)==ESP_OK){
          size_t size=0;erased=nvs_get_blob(h,"block-backup",nullptr,&size)==ESP_ERR_NVS_NOT_FOUND;nvs_close(h);
        }
        StorageHealth::refresh(millis(),erased);msg=erased?"DELETE VERIFIED":"DELETE NOT VERIFIED";
      }
      return false;
    }
    if(mode==1&&(activeMode!=Mode::Writer||readOnly)){msg="WRITER REQUIRED";return false;}
    if(!present){msg="TEMPELKAN KARTU";return false;}
    if(confirm&&!same(candidate,latest)){confirm=false;msg="CARD CHANGED";return false;}
    candidate=latest;armed=true;return false;
  }
  if(screen==0&&i==Buttons::Ok){
    const uint16_t next=(cooldown+500)%5500;
    saveOK=nv&&storage.putUShort("cooldown",next)==sizeof next;
    if(saveOK)cooldown=next;
    msg=saveOK?"":"NOT SAVED";
    return false;
  }

  if(step&&(screen>=10&&screen<=13)){
    if((screen==10||screen==11)&&vertical){block=(block+step+(type==MFRC522::PICC_TYPE_MIFARE_4K?256:64))%(type==MFRC522::PICC_TYPE_MIFARE_4K?256:64);hasData=accessValid=false;msg="";}
    else if(screen==10||screen==11)offset=(offset+step+(screen==10?3:4))%(screen==10?3:4);
    else if(vertical){mode=(mode+step+5)%5;confirm=hasData=false;msg="";}
    else if(!confirm){amount=constrain(int64_t(amount)+step,1LL,int64_t(INT32_MAX));}
    return false;
  }

  if(step){
    if(screen==3||screen==4){if(db.count)index=(index+step+db.count)%db.count;candidate={};msg="";}
    if(screen==7||screen==14){int n=0;for(int a=0;a<db.used;++a)n+=((screen==14)==(db.op[(db.head+MaxEvents-1-a)%MaxEvents]!=0));index=n?(index+step+n)%n:0;}
    if((screen==5||screen==18)&&hasData){int pages=screen==5?4:3;offset=(offset+step+pages)%pages;}
    if(screen==6)offset=(offset+step+(hasData?3:(confirm?4:2)))%(hasData?3:(confirm?4:2));
  }
  if(i!=Buttons::Ok)return false;
  if(screen==1&&candidate.n){
    if(rfidSearchDatabase(candidate)>=0)msg="Sudah terdaftar";
    else if(db.count==MaxCards)msg="RFID DATABASE FULL";
    else {memset(labelEdit,0,sizeof labelEdit);editIDTarget=candidate;field=0;editSlot=-1;msg="";editID=0;editDenied=true;screen=9;return false;}
    candidate={};
  }
  if(screen==3&&db.count){editSlot=index;editIDTarget=db.cards[index];memcpy(labelEdit,db.labels[index],sizeof labelEdit);labelEdit[14]=0;field=0;msg="";editID=db.user[index];editDenied=db.denied[index];screen=9;}
  if(screen==4&&db.count){
    if(!same(candidate,db.cards[index])){candidate=db.cards[index];msg="B3 lagi: hapus";}
    else {Store old=db;for(int j=index;j+1<db.count;++j){db.cards[j]=db.cards[j+1];memcpy(db.labels[j],db.labels[j+1],15);db.user[j]=db.user[j+1];db.denied[j]=db.denied[j+1];}--db.count;
      if(persist()){StorageHealth::refresh(millis(),true);index=0;msg="UID dihapus";}else {db=old;msg="Gagal hapus UID";}candidate={};}
  }
  if(screen==2||screen==5||screen==6||screen==18||(screen>=10&&screen<=13)){
    if(!present){candidate={};armed=false;msg="Dekatkan kartu";return false;}
    if(type!=MFRC522::PICC_TYPE_MIFARE_1K&&type!=MFRC522::PICC_TYPE_MIFARE_4K){msg="NOT CLASSIC 1K/4K";return false;}
    if(screen==6&&!writeReady){editor=3;return false;}
    if(confirm&&!same(candidate,latest)){confirm=false;msg="CARD CHANGED";return false;}
    candidate=latest;armed=true;msg="Memproses...";
  }
  return false;
}
void render(char (&lines)[6][22]){
  memset(lines,0,sizeof lines);
  #define R(n, ...) snprintf(lines[n],sizeof lines[n],__VA_ARGS__)
  if(!keyboardActive()){
  if(CardOps::render(lines))return;
  if(ScanStore::render(lines))return;
  if(NFC::render(lines))return;
  if(!editor&&Expansion::render(lines))return;
  }
  if(editor==5){R(0,"CLASSIC: KEY NEEDED");R(1,"SECTOR %u BLOCK %u",sector(keyBlock),keyBlock);R(2,"KEY %c",keyB?'B':'A');R(4,"KEY A/B");R(5,"3 KEY INPUT L/R Back");return;}
  if(editor==1){R(0,"BLOCK SETUP");R(1,"SECTOR %u BLOCK %u",sector(block),block);R(4,"1/2 BLOCK");R(5,"3 OK / L/R Back");return;}
  if(editor==3){R(0,"DATA MODE");R(2,"> %s",dataKind==0?"TEXT":dataKind==1?"NUMBER":dataKind==2?"HEX":"ERASE (ZERO BLOCK)");R(5,"1/2 MODE 3 OK L/R Back");return;}
  if(keyboardActive()){keyboard.render(lines,Layout::english,msg);return;}
  if(screen==9){
    R(0,"%s",ScanStore::tr("UBAH KARTU","EDIT CARD"));
    R(1,"%c %s %s",field==0?'>':' ',"Label",labelEdit);
    R(2,"%c ID %u",field==1?'>':' ',unsigned(editID));
    R(3,"%c %s",field==2?'>':' ',editDenied?ScanStore::tr("DITOLAK","DENIED"):ScanStore::tr("DIIZINKAN","ALLOWED"));
    R(4,"%c %s",field==3?'>':' ',ScanStore::tr("Simpan ke NVS","Save to NVS"));
    R(5,"%s",*msg?msg:ScanStore::tr("Atas/Bawah; OK aksi","Up/Down; OK apply"));return;
  }
  if(screen<0){R(0,"%s",activeMode==Mode::Root?displayName:activeMode==Mode::Reader?"READER / READ ONLY":"WRITER / TEST CARDS");R(1,"> %s",menuLabel(option));R(2,"%s",menuLabel((option+1)%menuSize()));R(4,"%s",health);R(5,"B1/B2 B3 buka tahan L");return;}
  if(screen>=int(sizeof names/sizeof *names)||!names[screen]){R(0,"INVALID RFID PAGE");return;}
  R(0,"%s",names[screen]);R(5,"Hold L: Block setup");char uid[21]{};
  if(valid(latest))hex(latest.b,latest.n,uid);
  if(screen==0){int slot=rfidSearchDatabase(latest);R(1,"%s",present?(slot>=0?(db.denied[slot]?"REGISTERED / DENIED":"REGISTERED / ALLOWED"):"NOT REGISTERED"):strcmp(health,"OK")?"ERROR":valid(latest)?"CARD REMOVED":"WAITING FOR CARD");R(2,"%s",present?uid:"");if(present){R(3,"UID %u B / SELECTED",latest.n);R(4,"%s",(const char*)MFRC522::PICC_GetTypeName(type));}else R(4,"RC522 %s",health);}
  if(screen==0&&present&&offset==1){R(3,"SAK %02X",sak);if(atqaValid)R(4,"ATQA %02X %02X",atqaBytes[0],atqaBytes[1]);else R(4,"ATQA UNAVAILABLE");}
  if(screen==0&&collision)R(1,"COLLISION DETECTED");
  if(screen==0&&offset==2){R(2,"ISO 14443 TYPE A");R(3,"COOLDOWN %u ms",cooldown);R(4,"%s",*msg?msg:!present?"NO CARD":type==MFRC522::PICC_TYPE_MIFARE_1K||type==MFRC522::PICC_TYPE_MIFARE_4K?"CLASSIC R/W*":"UID ONLY");}
  if(screen==0)R(5,"1/2 INFO 3 COOLDOWN");
  if(screen==19){
    const char* modes[]={"BACKUP BLOCK","RESTORE BLOCK","BACKUP INFO","DELETE BACKUP"};
    R(1,"%s",modes[mode>=0&&mode<4?mode:0]);R(2,"S%u B%u",sector(block),block);R(3,"%s",*msg?msg:"OK");
    if(mode==2&&backup.format==1&&valid(backup.id)&&(backup.type==MFRC522::PICC_TYPE_MIFARE_1K||backup.type==MFRC522::PICC_TYPE_MIFARE_4K)&&dataBlock(backup.block,backup.type==MFRC522::PICC_TYPE_MIFARE_4K)&&backup.crc==backupCRC(backup)){hex(backup.id.b,backup.id.n,uid);R(2,"%s",uid);R(4,"S%u B%u TYPE %u",sector(backup.block),backup.block,backup.type);}
    if(confirm&&mode==1){hex((offset<2?payload:prior)+(offset%2)*8,8,uid);R(4,"%s %s",offset<2?"NEW":"OLD",uid);}
    R(5,confirm?(mode==1?"OK Yes; L/R Preview":"OK Yes; Back Cancel"):(mode>=2?"Up/Dn Mode; OK Run":"Hold L: Block setup"));return;
  }
  if(screen==15){R(0,"TAG INVENTORY");R(1,"COUNT %u %s",inventoryCount,collision?"COLLISION":"");if(inventoryCount&&inventoryCount<=24){const int tag=index>=0&&index<inventoryCount?index:0;hex(inventory[tag].b,inventory[tag].n,uid);R(2,"%s",uid);R(3,"TAG %d/%u",index+1,inventoryCount);}R(4,"%s",inventoryStatus);R(5,"1/2 TAG 3 RUN L/R Back");}
  if(screen==16){R(0,"CHIP DIAGNOSTICS");R(1,"SPI %s VER %02X",version?"RESP":"ERR",version);R(2,"SELF TEST %s",selfTest);R(3,"FIFO %u ERR %02X",diagnosticFifo,diagnosticError);R(4,version?"RF RANGE NOT TESTED":"CHECK 3V3 / SPI / RST");if(offset){R(2,"PICC STATUS %u",rfResult);R(3,"CHECK GND / CS / RST");R(4,"CHECK SPI / SOLDER");}R(5,"1/2 INFO 3 TEST");}
  if(screen==17){
    R(0,"POWER / RF SETTINGS");R(1,"> %s",powerActions[powerItem>=0&&powerItem<5?powerItem:0]);
    R(2,"%s",readerPower==ReaderPower::Soft?"SOFT DOWN":readerPower==ReaderPower::Hard?"HARD DOWN":!version?"RC522 NOT DETECTED":rfEnabled?"RF ON":"RF OFF");
    unsigned g=0;while(g<5&&gainCodes[g]!=(gainBits>>4))++g;
    R(3,"RxGain SET %u dB",gainDb[g]);R(4,"SPI / IRQ UNUSED");
    R(5,powerItem==4?"1/2 ITEM L/R GAIN":"1/2 ITEM 3 APPLY");
  }
  if(screen==1){if(candidate.n){hex(candidate.b,candidate.n,uid);R(2,"%s",uid);}R(1,"%s",candidate.n?"Periksa UID":"Dekatkan kartu");R(3,"%s",msg);}
  if(screen==3||screen==4){if(db.count){const ID& id=db.cards[index];hex(id.b,id.n,uid);R(1,"UID %d/%d",index+1,db.count);R(2,"%s",uid);}else R(1,"Daftar kosong");R(3,"%s",*msg?msg:(db.count?db.labels[index]:""));if(screen==4)R(4,"B3 pilih/hapus");else if(db.count)R(4,"%u %s",db.user[index],db.denied[index]?"DENIED":"ALLOWED");}
  if(screen==2||screen==5||screen==6||screen==10||screen==18){R(1,"S%u B%u KEY %c",block<128?block/4:32+(block-128)/16,block,keyB?'B':'A');R(2,"%s",uid);R(3,"%s",*msg?msg:"OK");
    if(screen==6&&writeReady){hex(payload+(offset%2)*8,8,uid);R(4,"NEW %d %s",offset%2+1,uid);R(5,confirm?"3 CONFIRM L/R PAGE":"3 CHECK L/R PREVIEW");}
    if(hasData){if(offset<2){hex(readback+offset*8,8,uid);R(4,"%d: %s",offset+1,uid);}else{int32_t v;if(screen==5&&offset==3){if((dataBlock(block,type==MFRC522::PICC_TYPE_MIFARE_4K)&&rfidValidateValueBlock(readback,sizeof readback,v,block)))R(4,"VALUE %ld",(long)v);else R(4,"INVALID VALUE BLOCK");}else{for(int j=0;j<16;++j)uid[j]=readback[j]>=32&&readback[j]<=126?readback[j]:'.';uid[16]=0;R(4,"%s",uid);}}R(5,"L/R HEX/ASCII L/R Back");}}
  if(screen==7||screen==14){int j=-1, count=0;for(int a=0;a<db.used;++a){int q=(db.head+MaxEvents-1-a)%MaxEvents;if((screen==14)==(db.op[q]!=0)&&count++==index){j=q;break;}}if(j>=0){const Event& e=db.events[j];hex(e.id.b,e.id.n,uid);R(1,"%lu s #%lu",(unsigned long)db.time[j],(unsigned long)e.seq);R(2,"%s",uid);R(3,"%s",e.allowed?"REGISTERED":"UNKNOWN");const char* ops[]={"SCAN","AUTH","READ","WRITE","ACCESS","VALUE","BACKUP","RESTORE"};R(4,"%s %s",ops[db.op[j]<8?db.op[j]:0],db.auth[j]==1?"AUTH OK":db.auth[j]==2?"AUTH FAIL":"");}else R(1,"Histori kosong");}
  if(screen==6&&confirm&&offset>=2){hex(prior+(offset-2)*8,8,uid);R(4,"OLD %s",uid);}
  if(screen==11){R(1,"S%u B%u KEY %c",block<128?block/4:32+(block-128)/16,block,keyB?'B':'A');R(2,"%s",*msg?msg:"B3 READ TRAILER");
    if(accessValid){unsigned group=unsigned(offset)<4?offset:0;unsigned c=conditions[group]&7;R(3,"GROUP %d C=%u",offset,c);if(offset==3)R(4,"TRAILER PROTECTED");else R(4,"R:%s W:%s",readMask[c]==3?"AB":readMask[c]==2?"B":readMask[c]==1?"A":"-",writeMask[c]==3?"AB":writeMask[c]==2?"B":writeMask[c]==1?"A":"-");}R(5,"1/2 BLOCK L/R GROUP");}
  if(screen==12||screen==13){R(1,"B%u %s",block,valueModes[mode>=0&&mode<5?mode:0]);if(confirm){if(mode>=2)R(2,"OLD %ld",(long)balance);R(3,"NEW %ld POINTS",(long)expected);}else{R(2,"%s",msg);if(hasData)R(3,"%ld POINTS",(long)balance);else if(mode>=1&&mode<=3)R(3,"AMOUNT %ld",(long)amount);}R(4,confirm?"B3 CONFIRM / L/R BACK":"B3 RUN / L/R BACK");R(5,"1/2 MODE L/R AMOUNT");}
  if(screen==8&&offset==1){R(0,"GLOBAL READ-ONLY");R(1,"MODE: %s",readOnly?"ON":"OFF");R(2,"Card writes only");R(3,"%s",msg);R(4,"L/R: Storage");R(5,policyConfirm?"OK Yes / Back Cancel":"OK Change / Back");return;}
  if(screen==3)R(5,"Hold L: delete");
  if(screen==8){R(1,"LOCAL NVS STORAGE");R(2,"UID %u/%u %s",db.count,MaxCards,StorageHealth::label());R(3,"%s",*msg?msg:databaseWritable?"L/R: Write policy":"DB WRITE BLOCKED");R(4,"Records only");R(5,resetPending?"OK Reset / Back No":"OK Reset / L/R Page");}
  if(!saveOK&&(screen==0||screen==7))R(4,"NVS ERROR");
  #undef R
}
}
