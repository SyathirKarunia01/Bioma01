#pragma once
#include <cstddef>
#include <cstring>
#include <cstdio>

// Include contract: include at global scope after the RFID block helpers.
// RFID context: activeMode / Mode::*, screen, rfEnabled, present, collision,
// latest, sak, atqaValid, atqaBytes, type, readerPower / ReaderPower::Awake,
// version, nv, saveOK, reader (uid, PICC_GetType), storage (putBytes, remove),
// millis(), Buttons::{Back, Ok, Up, Down, Right, fence}, Layout::english,
// ScanStore::{tr, inspect, Slot}, Telemetry::{available, recoverField, selected,
// snapshot, Operation, Count}, FactoryReset::rfid.
// MFRC522::{PICC_Type, PICC_TYPE_MIFARE_1K, PICC_TYPE_MIFARE_4K,
// PICC_GetType, PICC_GetTypeName, StatusCode, STATUS_*}.
// NVS: nvs_open, nvs_close, nvs_get_blob, nvs_get_str,
// nvs_get_{u8,i8,u16,i16,u32,i32,u64,i64}, nvs_handle_t, NVS_READONLY,
// ESP_OK, ESP_ERR_NVS_NOT_FOUND, ESP_ERR_NVS_TYPE_MISMATCH, ESP_FAIL.
// RFID helpers/state: ID, valid, same, hex, RFIDKeyboard::erase, keyboard.reset,
// editor, keyType, keyOperation, keyCard, keyRoute, keyBlock, configured,
// lastAuth, keyB, sector, block, dataBlock, rfidValidateAccessBits,
// rfidTrailerAllows, rfidBlockGroup, rfidPermits, ClassicOp::{Read, Write},
// authorizeClassic, readAt, clearKey, db, MaxCards.
namespace RFID::Expansion {
enum View { Closed, Map, Compatibility, Recovery, Performance, Health };
inline View view=Closed;
inline unsigned address=0,mapPage=0,metric=0;
inline unsigned compatibilitySample=0;
inline bool awaitingSampleKey=false, sample1OK=false, sample4OK=false;
inline bool closeReady=false, closingMismatch=false;
inline uint8_t confirmedCardBytes[16]{};
inline bool detail=false, closeConfirm=false, discardConfirm=false;
inline const char* text(const char* id,const char* en){return ScanStore::tr(id,en);}
inline ID target{};
inline bool pending=false,reading=false, reselect=false;
inline uint8_t targetSak=0;
inline uint32_t requested=0, phaseStarted=0;
inline uint8_t targetATQA[2]{};
inline bool discardMismatch=false;
inline uint8_t bytes[16]{};
inline const char* result="";
inline const char* permission="";
inline void resetConfirmation();
inline bool publishReady=false;
inline void lost(const char* why,bool failed=false,bool keepConfirmation=false){
  if(why&&*why&&(failed||target.n||pending||reading||closeConfirm||reselect||discardConfirm||awaitingSampleKey||closeReady||publishReady))result=why;
  if(awaitingSampleKey&&keyRoute==100+Compatibility){
    if(editor==2||editor==5){keyboard.reset();editor=0;Buttons::fence(millis());}
    clearKey();
  }
  if(!keepConfirmation)resetConfirmation();
  publishReady=false;
  pending=reading=closeConfirm=reselect=discardConfirm=discardMismatch=false;target={};compatibilitySample=0;awaitingSampleKey=false;
  permission=text("IZIN BELUM DIKETAHUI","WRITE UNKNOWN");
  requested=phaseStarted=0;targetSak=0;memset(targetATQA,0,sizeof targetATQA);
  sample1OK=sample4OK=closeReady=closingMismatch=false;
  memset(confirmedCardBytes,0,sizeof confirmedCardBytes);
  memset(bytes,0,sizeof bytes);
}
constexpr uint32_t transactionBudget=10000, initialSelectBudget=4000, reselectBudget=2500, rfPhaseBudget=1500;
constexpr bool expired(uint32_t now,uint32_t start,uint32_t budget){return now-start>=budget;}
static_assert(!expired(1,UINT32_MAX,3)&&expired(2,UINT32_MAX,3),"Millis rollover");
inline void tick(uint32_t now){
  if(!pending&&!awaitingSampleKey)return;
  if(expired(now,requested,transactionBudget))lost("TRANSACTION TIMEOUT",true);
  else if(pending&&expired(now,phaseStarted,reselect?reselectBudget:initialSelectBudget))
    lost(reselect?"RESELECT TIMEOUT":"SELECT TIMEOUT",true);
}
struct Journal { uint32_t format; ID id; uint8_t type,block,operation; uint8_t desired[16]; uint32_t crc; };
inline Journal journal{};
enum JournalState { Empty, Valid, Corrupted, Unsupported, Unavailable, ReadError, InvalidSize, WrongType };
inline JournalState journalState=Unavailable;
inline bool outstanding=false,journalChecked=false;
constexpr size_t wireSize=36;
enum JournalOperation : uint8_t { Overwrite=6, RestoreBlock=19 };
static_assert(sizeof(Journal)==40 && offsetof(Journal,id)==4 && offsetof(Journal,type)==15 && offsetof(Journal,block)==16 && offsetof(Journal,operation)==17 && offsetof(Journal,desired)==18 && offsetof(Journal,crc)==36,"Legacy journal layout");
static_assert(sizeof(ID)==11 && offsetof(ID,n)==0 && offsetof(ID,b)==1,"Legacy UID layout");
// Bounded exact snapshots. Larger entries stay visible but are never erased.
constexpr size_t journalCapacity=512;
inline uint8_t journalImage[journalCapacity]{};
inline uint8_t entryType=0;
inline bool imageComplete=false;
inline size_t imageSize=0,blobSize=0;

struct Snapshot { JournalState state; size_t size, materialized; uint8_t type; bool complete; uint8_t image[journalCapacity]; };
inline Snapshot confirmed{}, writeSnapshot{};
inline void resetConfirmation(){confirmed={};}
inline void captureJournalSnapshot(Snapshot& x){
  x.state=journalState;x.size=blobSize;x.materialized=imageSize;x.type=entryType;x.complete=imageComplete;
  memcpy(x.image,journalImage,sizeof x.image);
}
constexpr bool exactSize(size_t size,size_t a,size_t b,size_t limit){return size<=limit&&a==size&&b==size;}
static_assert(exactSize(512,512,512,512)&&!exactSize(513,513,513,512)&&!exactSize(40,36,40,512),"Journal snapshot bounds");
inline bool unchanged(const Snapshot& x){
  return x.state==journalState&&x.complete&&imageComplete&&x.type==entryType&&x.size==blobSize&&
         blobSize<=sizeof x.image&&exactSize(blobSize,x.materialized,imageSize,sizeof journalImage)&&
         !memcmp(x.image,journalImage,blobSize);
}
inline bool discardable(){return journalState==Corrupted||journalState==Unsupported||journalState==InvalidSize||journalState==WrongType;}
constexpr char journalKey[]="exp-journal";
inline uint32_t crc(const uint8_t* p,size_t n){
  uint32_t s=~0u;
  while(n--){s^=*p++;for(int b=0;b<8;++b)s=(s>>1)^((s&1)?0xedb88320u:0);}
  return ~s;
}
constexpr bool journalUidLength(size_t n){return (n==4||n==7)&&n<=sizeof(ID::b);}
static_assert(journalUidLength(4)&&journalUidLength(7)&&!journalUidLength(10),"Classic journal UID bounds");
inline bool decodeJournalUid(ID& id,uint8_t n,const uint8_t* source){
  id={};
  if(!journalUidLength(n))return false;
  memcpy(id.b,source,n);id.n=n;return true;
}
inline bool validJournal(const Journal& j){
  const bool four=j.type==MFRC522::PICC_TYPE_MIFARE_4K;
  return journalUidLength(j.id.n)&&valid(j.id)&&(four||j.type==MFRC522::PICC_TYPE_MIFARE_1K)&&dataBlock(j.block,four)
    &&(j.operation==Overwrite||j.operation==RestoreBlock); // Classic overwrite and block restore routes.
}
inline bool encodeJournal(const Journal& j,uint8_t (&w)[wireSize]){
  if(!validJournal(j))return false;
  memset(w,0,sizeof w);w[0]='E';w[1]=2;w[2]=j.id.n;memcpy(w+3,j.id.b,j.id.n);
  w[13]=j.type;w[14]=j.block;w[15]=j.operation;memcpy(w+16,j.desired,16);
  uint32_t c=crc(w,32);for(unsigned i=0;i<4;++i)w[32+i]=c>>(8*i);
  return true;
}
// Typed getters work on the installed NVS API without iterator-version dependencies.
// None of these probes modifies the key.
inline void inspectWrongType(nvs_handle_t h){
  #define EXP_PROBE(T, suffix, kind) do { T v{}; if(nvs_get_##suffix(h,journalKey,&v)==ESP_OK){entryType=kind;blobSize=imageSize=sizeof v;memcpy(journalImage,&v,sizeof v);imageComplete=true;return;} } while(0)
  EXP_PROBE(uint8_t,u8,1); EXP_PROBE(int8_t,i8,2);
  EXP_PROBE(uint16_t,u16,3); EXP_PROBE(int16_t,i16,4);
  EXP_PROBE(uint32_t,u32,5); EXP_PROBE(int32_t,i32,6);
  EXP_PROBE(uint64_t,u64,7); EXP_PROBE(int64_t,i64,8);
  #undef EXP_PROBE
  size_t n=0;
  if(nvs_get_str(h,journalKey,nullptr,&n)!=ESP_OK)return;
  entryType=9;blobSize=n;
  if(n&&n<=sizeof journalImage&&nvs_get_str(h,journalKey,reinterpret_cast<char*>(journalImage),&n)==ESP_OK&&n==blobSize){imageSize=n;imageComplete=true;}
}
inline bool retryDelayed=false;
inline uint32_t lastJournalTry=0;
inline bool inspectJournal(){
  if(journalChecked)return true;
  if(retryDelayed&&millis()-lastJournalTry<1000)return false;
  outstanding=false;journal={};journalState=Unavailable;
  imageSize=blobSize=0;imageComplete=false;entryType=0;memset(journalImage,0,sizeof journalImage);
  if(!nv)return true;
  lastJournalTry=millis();retryDelayed=true;
  nvs_handle_t h;
  // Preferences uses the default NVS partition with this same namespace.
  auto opened=nvs_open(FactoryReset::rfid,NVS_READONLY,&h);
  if(opened==ESP_ERR_NVS_NOT_FOUND){journalChecked=true;retryDelayed=false;journalState=Empty;return true;}
  if(opened!=ESP_OK){journalState=ReadError;return true;}
  size_t n=0;
  auto rc=nvs_get_blob(h,journalKey,nullptr,&n);
  if(rc==ESP_OK){entryType=10;blobSize=n;}
  if(rc==ESP_ERR_NVS_TYPE_MISMATCH)inspectWrongType(h);
  if(rc==ESP_OK&&n>0&&n<=sizeof journalImage){
    rc=nvs_get_blob(h,journalKey,journalImage,&n);
    if(rc==ESP_OK&&n==blobSize){imageSize=n;imageComplete=true;}else rc=ESP_FAIL;
  }
  nvs_close(h);
  if(rc!=ESP_OK&&rc!=ESP_ERR_NVS_NOT_FOUND&&rc!=ESP_ERR_NVS_TYPE_MISMATCH){journalState=ReadError;return true;}
  journalChecked=true;retryDelayed=false;
  if(rc==ESP_ERR_NVS_NOT_FOUND){journalState=Empty;return true;}
  if(rc==ESP_ERR_NVS_TYPE_MISMATCH){journalState=WrongType;return true;}
  if(blobSize!=wireSize&&blobSize!=sizeof journal){journalState=InvalidSize;return true;}
  journalState=Corrupted;
  const auto* w=journalImage;
  if(imageSize==wireSize&&w[0]=='E'){
    if(w[1]!=2){journalState=Unsupported;return true;}
    uint32_t c=0;for(unsigned i=0;i<4;++i)c|=uint32_t(w[32+i])<<(8*i);
    if(c!=crc(w,32))return true;
    if(!decodeJournalUid(journal.id,w[2],w+3))return true;
    journal.format=2;
    journal.type=w[13];journal.block=w[14];journal.operation=w[15];memcpy(journal.desired,w+16,16);
  }else if(imageSize==sizeof journal){
    // Compatibility with the original ESP32 native-layout record, read only.
    const auto* legacy=journalImage;
    auto le32=[](const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
    if(le32(legacy)!=1){journalState=Unsupported;return true;}
    if(le32(legacy+36)!=crc(legacy,36))return true;
    if(!decodeJournalUid(journal.id,legacy[4],legacy+5))return true;
    journal.format=1;
    journal.type=legacy[15];journal.block=legacy[16];journal.operation=legacy[17];
    memcpy(journal.desired,legacy+18,16);
  }else return true;
  if(validJournal(journal)){outstanding=true;journalState=Valid;}
  return true;
}
enum class Inspection { Cached, Deferred, Failed, Fresh };
inline Inspection load(bool fresh=false){
  if(fresh)journalChecked=retryDelayed=false;
  if(journalChecked)return Inspection::Cached;
  if(!inspectJournal())return Inspection::Deferred;
  if(journalChecked)return Inspection::Fresh;
  return Inspection::Failed;
}
inline const char* prepareError="JOURNAL NOT READY";
inline bool prepare(uint8_t operation,const uint8_t (&data)[16]){
  prepareError="JOURNAL NOT READY";
  writeSnapshot.complete=false;
  if(!nv||readerPower!=ReaderPower::Awake||!rfEnabled||!present||collision||!Telemetry::available()||Telemetry::recoverField||
     !Telemetry::selected||reader.uid.size!=latest.n||!valid(latest)||
     memcmp(reader.uid.uidByte,latest.b,latest.n)||reader.uid.sak!=sak||
     reader.PICC_GetType(sak)!=type)return false;
  load(true);
  if(!journalChecked||journalState!=Empty){prepareError=outstanding?"JOURNAL STILL OPEN":"CHECK JOURNAL NVS";return false;}
  Journal next{};next.id=latest;next.type=type;next.block=block;next.operation=operation;
  if(!validJournal(next))return false;
  memcpy(next.desired,data,16);uint8_t w[wireSize];if(!encodeJournal(next,w))return false;
  const size_t written=storage.putBytes(journalKey,w,sizeof w);
  journalChecked=retryDelayed=false;
  load(); // Read through a fresh NVS handle even after a short write.
  if(!journalChecked||written!=sizeof w||journalState!=Valid||!outstanding||!imageComplete||
     blobSize!=sizeof w||imageSize!=sizeof w||memcmp(w,journalImage,sizeof w)){
    prepareError="JOURNAL WRITE UNKNOWN";
    return false;
  }
  captureJournalSnapshot(writeSnapshot);return true;
}
inline bool clear(bool discard=false,const Snapshot* confirmation=nullptr){
  if(!nv||!(discard?discardable():outstanding))return false;
  if(!confirmation&&discard)return false;
  const Snapshot& expected=confirmation?*confirmation:writeSnapshot;
  load(true);
  // Journal writers and erasers run synchronously on the firmware loop.
  // Require a complete typed snapshot; size alone never authorizes erase.
  if(!journalChecked||!(discard?discardable():outstanding)||!unchanged(expected))return false;
  const bool removed=storage.remove(journalKey);
  load(true);
  return removed&&journalChecked&&journalState==Empty;
}
inline bool four(){return type==MFRC522::PICC_TYPE_MIFARE_4K;}
inline bool classic(){return four()||type==MFRC522::PICC_TYPE_MIFARE_1K;}
inline void read(){
  pending=reselect=reading=false;RFIDKeyboard::erase(bytes,sizeof bytes);permission=text("IZIN BELUM DIKETAHUI","WRITE UNKNOWN");
  if(!same(latest,target)){result=text("KARTU BERUBAH","CARD CHANGED");return;}
  
  if(!classic()){result=text("TAK DIDUKUNG","NOT SUPPORTED");return;}
  // ATQA arrives in RF byte order. Check UID size coding, not a
  // vendor-specific full ATQA value. Type is derived from SELECT SAK.
  if(!atqaValid||(latest.n!=4&&latest.n!=7)||
     (atqaBytes[0]&0xc0)!=(latest.n==7?0x40:0)||sak!=(four()?0x18:0x08)){
    result="INVALID METADATA";return;
  }
  unsigned a=view==Recovery?journal.block:view==Compatibility?(compatibilitySample?4:1):address;
  if(view==Recovery&&(!outstanding||!same(journal.id,latest)||journal.type!=type)){result=text("TARGET TIDAK COCOK","TARGET MISMATCH");return;}
  if(a>=(four()?256u:64u)){result=text("BLOK DI LUAR BATAS","BLOCK OUT OF RANGE");return;}
  unsigned trailer=a<128?(a|3):(a|15);
  if(!a){result="MANUFACTURER BLOCK";return;}
  if(a==trailer){result=text("TRAILER DILINDUNGI","TRAILER PROTECTED");return;}
  uint32_t readStarted=millis();
  auto timedOut=[&](const char* phase){
    const uint32_t now=millis();
    if(expired(now,requested,transactionBudget))lost("TRANSACTION TIMEOUT",true);
    else if(expired(now,readStarted,rfPhaseBudget))lost(phase,true);
    else {readStarted=now;return false;}
    return true;
  };
  const auto authError=authorizeClassic(a,100+view);
  if(timedOut("AUTH TIMEOUT"))return;
  if(authError){awaitingSampleKey=view==Compatibility&&compatibilitySample==1&&editor==5;result=editor==5?text("PERLU KUNCI A/B","KEY A/B REQUIRED"):text("AUTENTIKASI GAGAL","AUTHENTICATION FAIL");return;}
  uint8_t ac[4]{},raw[16]{};
  const bool trailerOK=readAt(trailer,raw);
  if(timedOut("TRAILER TIMEOUT")){RFIDKeyboard::erase(raw,sizeof raw);return;}
  if(!trailerOK){RFIDKeyboard::erase(raw,sizeof raw);result=text("GAGAL BACA TRAILER","TRAILER READ FAILED");return;}
  const bool decoded=rfidValidateAccessBits(raw,sizeof raw,ac);RFIDKeyboard::erase(raw,sizeof raw);
  if(!decoded){result=text("BIT AKSES RUSAK","ACCESS BITS ERROR");return;}
  if(!rfidTrailerAllows(ac[3],keyB)){lastAuth=2;result=text("KUNCI TRAILER DITOLAK","TRAILER KEY DENIED");return;}
  const unsigned group=rfidBlockGroup(a,four());
  if(group>=3){result=text("BLOK DILINDUNGI","BLOCK PROTECTED");return;}
  if(!rfidPermits(ClassicOp::Read,ac[group],keyB)){result=text("BACA DIBATASI","READ RESTRICTED");return;}
  const char* verifiedPermission=!rfidPermits(ClassicOp::Write,ac[group],keyB)?text("TULIS DILINDUNGI","WRITE PROTECTED"):text("IZIN TULIS ADA","ACCESS ALLOWS WRITE");
  uint8_t data[16]{};
  const bool dataOK=readAt(a,data);
  if(timedOut("READ TIMEOUT")){RFIDKeyboard::erase(data,sizeof data);return;}
  if(!dataOK){RFIDKeyboard::erase(data,sizeof data);result=text("GAGAL BACA","READ FAILED");return;}
  if(!present||collision||!same(latest,target)){RFIDKeyboard::erase(data,sizeof data);lost(text("KARTU BERUBAH","CARD CHANGED"),true);return;}
  permission=verifiedPermission;
  memcpy(bytes,data,sizeof bytes);RFIDKeyboard::erase(data,sizeof data);
  if(view==Compatibility){if(a==1)sample1OK=true;else if(a==4)sample4OK=true;}
  phaseStarted=millis();pending=reselect=true;
}
inline void publish(){
  pending=reselect=false;reading=true;
  if(view==Compatibility){if(!sample1OK||!sample4OK){lost("SAMPLE NOT VERIFIED",true);return;}result=text("2 SAMPEL TERBACA","2 SAMPLES READ");return;}
  result=view==Recovery?(memcmp(bytes,journal.desired,16)?text("BERBEDA: TANPA TULIS","MISMATCH: HOLD R"):text("COCOK: OK TUTUP","MATCH: OK RECHECK")):text("BACA BERHASIL","READ OK");
}
// Called only after successful SELECT, on the sole reader-owning loop.
inline uint32_t lastSelectEvent=0;
inline bool selectEventSeen=false;
inline void service(uint32_t now,uint32_t selectEvent){
  tick(now);
  if(target.n&&(!Telemetry::available()||Telemetry::recoverField||!Telemetry::selected||!present||collision||!valid(latest)||!same(latest,target)||sak!=targetSak||reader.PICC_GetType(sak)!=type)){lost("CARD SESSION LOST");return;}
  if(target.n&&(!atqaValid||memcmp(atqaBytes,targetATQA,sizeof targetATQA))){lost("ATQA CHANGED");return;}
  if(selectEventSeen&&selectEvent==lastSelectEvent)return;
  selectEventSeen=true;
  lastSelectEvent=selectEvent;
  if(view==Map&&!four()&&address>=64){address%=64;lost("BLOCK RANGE CHANGED");}
  if(!pending)return;
  if(!rfEnabled||readerPower!=ReaderPower::Awake||!Telemetry::available()||Telemetry::recoverField||!Telemetry::selected||!present||collision||!valid(latest)){
    lost(text("PEMBACA BELUM SIAP","READER NOT READY"));return;
  }
  if(!same(latest,target)||reader.uid.size!=latest.n||memcmp(reader.uid.uidByte,latest.b,latest.n)||reader.uid.sak!=sak||sak!=targetSak){lost(text("KARTU BERUBAH","CARD CHANGED"));return;}
  if(view==Recovery&&!reselect){
    if(load(true)!=Inspection::Fresh||!unchanged(confirmed)){lost("JOURNAL CHECK FAILED",true);return;}
    if(expired(millis(),requested,transactionBudget)){lost("RECOVERY TIMEOUT",true);return;}
  }
  if(!reselect){read();if(!pending)closeConfirm=discardMismatch=false;return;}
  // Sample a second sector only on the fresh, identity-checked SELECT.
  if(view==Compatibility&&!compatibilitySample&&sample1OK){
    compatibilitySample=1;reselect=false;read();return;
  }
  const bool closing=closeConfirm, mismatch=discardMismatch;closeConfirm=discardMismatch=false;
  if(view==Recovery){
    load(true);
    if(expired(millis(),requested,transactionBudget)){lost("RECOVERY TIMEOUT",true);return;}
    if(!unchanged(confirmed)){lost("JOURNAL CHANGED",true);return;}
  }
  if(closing&&view==Recovery){
    if(memcmp(bytes,confirmedCardBytes,sizeof bytes)||((memcmp(bytes,journal.desired,16)!=0)!=mismatch)){
      lost("CARD DATA CHANGED",true);return;
    }
    pending=reselect=false;closeReady=true;closingMismatch=mismatch;return;
  }
  pending=reselect=false;publishReady=true;
}
inline void complete(){
  if(!closeReady&&!publishReady)return;
  const bool mismatch=closingMismatch;
  if(expired(millis(),requested,transactionBudget)||!Telemetry::available()||Telemetry::recoverField||
     !present||collision||!same(target,latest)||sak!=targetSak||!atqaValid||memcmp(atqaBytes,targetATQA,2)){
    lost("CARD SESSION LOST",true);return;
  }
  if(publishReady){publishReady=false;publish();return;}
  const bool closed=clear(false,&confirmed);
  lost(closed?(mismatch?text("JURNAL DIBUANG","RECORD DISCARDED"):text("JURNAL DITUTUP","JOURNAL CLOSED")):text("GALAT NVS","CLOSE NOT VERIFIED"),true);
}
inline void open(View v){view=v;address=block%(type==MFRC522::PICC_TYPE_MIFARE_4K?256u:64u);mapPage=metric=0;detail=discardConfirm=false;lost("");result=text("BELUM DIUJI","NOT TESTED");permission=text("IZIN BELUM DIKETAHUI","WRITE UNKNOWN");if(v==Recovery){load(true);}Buttons::fence(millis());}
inline bool input(int i,bool held){
  if(view==Closed)return false;
  if(i==Buttons::Back){open(Closed);clearKey();return true;}
  if(view==Performance){if(!held&&i==Buttons::Up)metric=(metric+Telemetry::Count-1)%Telemetry::Count;if(!held&&i==Buttons::Down)metric=(metric+1)%Telemetry::Count;if(!held&&i==Buttons::Ok)detail=!detail;return true;}
  if(view==Health||pending)return true;
  if(view==Map){
    if(!held&&(i==Buttons::Up||i==Buttons::Down)){unsigned n=four()?256:64;address=(address+n+(i==Buttons::Down?1:-1))%n;lost("");result=text("BELUM DIUJI","NOT TESTED");permission=text("IZIN BELUM DIKETAHUI","WRITE UNKNOWN");}
    if(held&&i==Buttons::Right)mapPage=(mapPage+1)%4;
  }
  if(view==Recovery&&held&&i==Buttons::Right&&outstanding&&reading&&memcmp(bytes,journal.desired,16)){
    if(load(true)!=Inspection::Fresh||!unchanged(confirmed)){lost("JOURNAL CHECK FAILED",true);return true;}
    discardMismatch=true;result="OK DISCARD; NO WRITE?";return true;
  }
  if(view==Recovery&&!reading&&held&&i==Buttons::Right&&discardable()){
    if(load(true)!=Inspection::Fresh||!discardable()||!imageComplete){result="DISCARD NOT SAFE";return true;}
    captureJournalSnapshot(confirmed);discardConfirm=true;result=text("OK BUANG JURNAL?","OK DISCARD RECORD?");return true;
  }
  if(held||i!=Buttons::Ok)return true;
  if(view==Compatibility&&awaitingSampleKey){
    const uint32_t now=millis();tick(now);
    if(!awaitingSampleKey)return true;
    if(!present||collision||!rfEnabled||!Telemetry::available()||!same(latest,target)||sak!=targetSak||!atqaValid||memcmp(atqaBytes,targetATQA,sizeof targetATQA)){lost("CARD SESSION LOST",true);return true;}
    if(!configured||keyType!=type||keyOperation!=-1||!same(keyCard,target)||keyRoute!=100+view||sector(keyBlock)!=sector(4)){result="BLOCK 4 KEY REQUIRED";return true;}
    awaitingSampleKey=false;pending=true;phaseStarted=now;result="WAITING FOR SELECT";return true;
  }
  if(view==Recovery&&discardConfirm){
    const bool removed=clear(true,&confirmed);
    lost(removed?text("JURNAL DIBUANG","RECORD DISCARDED"):text("BUANG TAK TERVERIF.","DISCARD NOT VERIFIED"),true);return true;
  }
  if(view==Recovery&&load(true)!=Inspection::Fresh){lost("NVS CHECK FAILED",true);return true;}
  if(view==Recovery&&!outstanding){if(reading)lost("JOURNAL CHANGED",true);return true;}
  if(view==Recovery&&discardMismatch&&(!reading||!same(target,latest))){lost("CARD CHANGED",true);return true;}
  const bool matched=view==Recovery&&reading&&same(target,latest)&&(!memcmp(bytes,journal.desired,16)||discardMismatch);
  if(matched&&(!atqaValid||sak!=targetSak||memcmp(atqaBytes,targetATQA,2))){lost("CARD SESSION LOST",true);return true;}
  if(matched&&!unchanged(confirmed)){lost("JOURNAL CHANGED",true);return true;}
  const bool mismatch=matched&&discardMismatch;
  uint8_t previous[16]{};if(matched)memcpy(previous,bytes,sizeof previous);
  lost("",false,matched);
  if(matched)memcpy(confirmedCardBytes,previous,sizeof previous);
  if(!nv&&view==Recovery)result=text("NVS TAK TERSEDIA","NVS UNAVAILABLE");
  else if(!rfEnabled)result=text("RF MATI","RF OFF");
  else if(!version)result=text("PEMBACA TAK ADA","READER UNAVAILABLE");
  else if(collision)result=text("BANYAK KARTU","MULTIPLE CARDS");
  else if(!present||!valid(latest))result=text("TEMPELKAN KARTU","PLACE CARD");
  else if(!atqaValid)result="ATQA UNAVAILABLE";
  else {if(view==Recovery&&!matched)captureJournalSnapshot(confirmed);target=latest;targetSak=sak;memcpy(targetATQA,atqaBytes,2);requested=phaseStarted=millis();pending=true;closeConfirm=matched;discardMismatch=mismatch;result=text("MENUNGGU SELEKSI","WAITING FOR SELECT");}
  return true;
}
inline bool render(char (&l)[6][22]){
  if(view==Closed)return false;
  memset(l,0,sizeof l);
  #define E(i,...) snprintf(l[i],sizeof l[i],__VA_ARGS__)
  E(5,"%s",text("OK UJI / OK LAMA","OK TEST / HOLD OK"));
  if(view==Performance){
    using namespace Telemetry;
    const auto op=static_cast<Operation>(metric<Count?metric:0);
    const auto m=Telemetry::snapshot(op);
    const char* en[]={"POLL","SELECT","AUTH","READ","WRITE","PAGE WRITE","VALUE"};
    const char* id[]={"PINDAI","SELEKSI","AUTENTIKASI","BACA","TULIS","TULIS HALAMAN","NILAI"};
    const auto tr=ScanStore::tr;
    // Compact notation leaves room for 64-bit counters on 128x64 OLED.
    auto number=[](uint64_t v,char (&out)[21]){
      if(v<1000000000ULL)snprintf(out,sizeof out,"%llu",(unsigned long long)v);
      else if(v>=1000000000000000ULL)snprintf(out,sizeof out,"~%lluT",(unsigned long long)(v/1000000000000ULL));
      else snprintf(out,sizeof out,"~%lluG",(unsigned long long)(v/1000000000ULL));
    };
    char n[21];
    #define M(row,label,value) do{number(value,n);E(row,"%s%s",label,n);}while(0)
    E(0,"%s%s",tr(id[op],en[op]),m.saturated?" SAT":"");
    static_assert(sizeof en/sizeof en[0]==Count && sizeof id/sizeof id[0]==Count,"Telemetry labels");
    if(!m.calls)E(4,"%s",text("BELUM DIUKUR","NOT MEASURED"));
    if(!detail){
      M(1,tr("Operasi ","Calls "),m.calls);M(2,"OK ",m.ok);
      M(3,tr("Gagal ","Fail "),m.fail);if(m.calls){M(4,text("Waktu habis ","Timeout "),m.timeout);}
    }else{
      M(1,tr("Tak ada ","No card "),m.noCard);M(2,tr("Tabrakan ","Collision "),m.collision);
      M(3,"us ",m.total);if(m.timed){M(4,tr("Rerata us ","Avg us "),m.average());if(m.saturated)E(4,"AVG NOT RELIABLE");}else E(4,"%s",tr("BELUM DIUKUR","NOT MEASURED"));
    }
    E(5,"%s",tr("OK RINCI / OK LAMA","OK MORE / HOLD OK"));
    #undef M
  }else if(view==Health){
    unsigned invalid=0,duplicate=0;
    for(unsigned i=0;i<db.count&&i<MaxCards;++i){
      invalid+=!valid(db.cards[i])||db.denied[i]>1||!memchr(db.labels[i],0,sizeof db.labels[i]);
      for(unsigned j=0;j<i;++j)if(valid(db.cards[i])&&valid(db.cards[j])&&same(db.cards[i],db.cards[j])){++duplicate;break;}
    }
    E(0,"%s",text("KESEHATAN BASIS DATA","DATABASE HEALTH"));E(1,"RAM %u/%u%s",unsigned(db.count),unsigned(MaxCards),db.count>MaxCards?" !":"");
    E(2,text("RUSAK %u GANDA %u","INVALID %u DUP %u"),invalid,duplicate);
    E(3,"NVS %s",nv?(saveOK?text("TANPA GALAT","NO KNOWN ERROR"):text("GALAT SIMPAN","SAVE ERROR")):text("TAK TERSEDIA","UNAVAILABLE"));
    E(4,"%s",text("FLASH BELUM DIAUDIT","FLASH NOT AUDITED"));E(5,"%s",text("OK LAMA: KEMBALI","HOLD OK: BACK"));
  }else if(view==Map){
    unsigned base=address<128?address&~3u:address&~15u;
    unsigned count=address<128?4:16;
    E(0,"%s",text("PETA SEKTOR","VISUAL SECTOR MAP"));E(1,"S%u B%u %s",sector(address),address,!address?text("PABRIKAN","MANUFACTURER"):address==(address<128?(address|3):(address|15))?"TRAILER":"DATA");
    for(unsigned j=0;j<count;++j)l[2][j]=base+j==address?'#':j==count-1?'T':base+j==0?'M':'.';l[2][count]=0;
    E(3,"%s",pending?text("MEMPROSES","BUSY"):result);
    if(mapPage&&reading){if(mapPage<3)hex(bytes+(mapPage-1)*8,8,l[4]);else{for(int j=0;j<16;++j)l[4][j]=bytes[j]>=32&&bytes[j]<127?bytes[j]:'.';l[4][16]=0;}}
    else E(4,"%s",reading?permission:text("IZIN BELUM DIKETAHUI","WRITE UNKNOWN"));
    if(reading)E(5,"%s",text("TAHAN R: DATA","HOLD R: DATA"));
  }else if(view==Recovery){
    E(0,"%s",text("PEMULIHAN OPERASI","OPERATION RECOVERY"));
    const char* states[]={text("TIDAK ADA JURNAL","NO PENDING RECORD"),text("PERLU VERIFIKASI","VERIFY REQUIRED"),text("JURNAL RUSAK","CORRUPTED"),text("VERSI TAK DIDUKUNG","UNSUPPORTED VERSION"),text("NVS TAK TERSEDIA","NVS UNAVAILABLE"),"NVS READ ERROR","INVALID BLOB SIZE","WRONG NVS TYPE"};
    const unsigned state=journalState;
    E(1,"%s",state<sizeof states/sizeof states[0]?states[state]:"NVS STATE UNKNOWN");E(4,"%s",pending?text("MEMPROSES","BUSY"):result);
    if(discardable()&&!imageComplete)E(5,"CANNOT VERIFY RECORD");
    else if(discardable())E(5,"%s",discardConfirm?text("OK BUANG / KEMBALI","OK DISCARD / BACK"):text("TAHAN R: BUANG","HOLD R: DISCARD"));
    if(outstanding){hex(journal.id.b,journal.id.n,l[2]);E(3,"OP%u S%u B%u",journal.operation,sector(journal.block),journal.block);E(4,"%s",pending?text("MEMPROSES","BUSY"):result);}
  }else{
    E(0,"%s",text("UJI SAMPEL","SAMPLE TEST"));E(1,"%s",pending?"BUSY":*result?result:text("BELUM DIUJI","NOT TESTED"));
    if(present&&valid(latest)&&version&&rfEnabled&&readerPower==ReaderPower::Awake&&!collision){hex(latest.b,latest.n,l[2]);E(3,"SAK %02X / UID %u B",sak,latest.n);E(4,"%s",(const char*)MFRC522::PICC_GetTypeName(type));}
    else E(4,"%s",!version?text("PEMBACA TAK ADA","READER UNAVAILABLE"):!rfEnabled?text("RF MATI","RF OFF"):text("BELUM TERPILIH","NOT SELECTED"));
    if(reading){E(4,"%u BLOCKS / %u SECT",four()?256u:64u,four()?40u:16u);E(5,"2 BLOCKS / 2 SECTORS");}
    else if(sample1OK)E(5,"B1 OK; B4 %s",pending?"BUSY":awaitingSampleKey?"KEY A/B; OK":"FAILED");
  }
  #undef E
  return true;
}
}
