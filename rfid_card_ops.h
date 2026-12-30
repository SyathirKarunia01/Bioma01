#pragma once
// Included inside RFID. No authentication, lock writes, or configuration writes.
namespace CardOps {
enum class State { Idle, Checking, Confirm, Writing, Erasing, Verifying, Success, Failed, Partial, Cancelled, Uncertain };
enum class Reply { None, Ack, Nak, Timeout, Crc, Collision, BufferTooSmall, InvalidArgument, Communication, InternalError, Other };
constexpr Reply classify(MFRC522::StatusCode status){
 switch(status){
 case MFRC522::STATUS_OK:return Reply::Ack;
 case MFRC522::STATUS_MIFARE_NACK:return Reply::Nak;
 case MFRC522::STATUS_TIMEOUT:return Reply::Timeout;
 case MFRC522::STATUS_CRC_WRONG:return Reply::Crc;
 case MFRC522::STATUS_COLLISION:return Reply::Collision;
 case MFRC522::STATUS_NO_ROOM:return Reply::BufferTooSmall;
 case MFRC522::STATUS_INVALID:return Reply::InvalidArgument;
 case MFRC522::STATUS_INTERNAL_ERROR:return Reply::InternalError;
 case MFRC522::STATUS_ERROR:return Reply::Communication;
 default:return Reply::Other;
 }
}
static_assert(classify(MFRC522::STATUS_INVALID)==Reply::InvalidArgument &&
 classify(MFRC522::STATUS_ERROR)==Reply::Communication &&
 classify(MFRC522::STATUS_NO_ROOM)==Reply::BufferTooSmall &&
 classify(MFRC522::STATUS_INTERNAL_ERROR)==Reply::InternalError &&
 classify(MFRC522::STATUS_OK)==Reply::Ack &&
 classify(MFRC522::STATUS_MIFARE_NACK)==Reply::Nak &&
 classify(MFRC522::STATUS_TIMEOUT)==Reply::Timeout &&
 classify(MFRC522::STATUS_CRC_WRONG)==Reply::Crc,"WRITE response classification");
inline const char* replyLabel(Reply reply){
 switch(reply){
 case Reply::Ack:return "ACK OK";
 case Reply::Nak:return "NAK";
 case Reply::Timeout:return "RF TIMEOUT";
 case Reply::Crc:return "CRC ERROR";
 case Reply::Collision:return "COLLISION";
 case Reply::BufferTooSmall:return "BUFFER TOO SMALL";
 case Reply::InternalError:return "INTERNAL ERROR";
 case Reply::InvalidArgument:return "INVALID ARGUMENT";
 case Reply::Communication:return "COMMUNICATION ERROR";
 case Reply::Other:return "UNKNOWN STATUS";
 default:return "NO WRITE";
 }
}
struct Operation {
 State state=State::Idle;
 ID target{};
 ScanStore::Record source{};
 int slot=0,page=0,next=0,end=0,ok=0,already=0,failed=0,model=0;
 uint32_t started=0,pageStarted=0,verifyStarted=0;
 enum class PageResult : uint8_t { Pending, Already, Verified, Failed, Uncertain };
 PageResult pages[4]{};
 byte before[4]{};
 MFRC522::StatusCode writeStatus=MFRC522::STATUS_ERROR;
 Reply warning=Reply::None;
 bool erase=false,reported=false,attempted=false,uncertain=false,ackMissing=false;
 bool pageReady=false;
 const char* en="PLACE TARGET CARD";
 const char* id="DEKATKAN KARTU";
};
inline Operation op, results[2];
static_assert(sizeof op.source.bytes==4*4,"CardOps source must hold exactly four pages");
static_assert(ScanStore::Slots >= 2, "CardOps requires two slots");
constexpr int nextSlot(int i){return i<0||i>=ScanStore::Slots-1?0:i+1;}
static_assert(nextSlot(-1)==0 && nextSlot(0)==1 && nextSlot(ScanStore::Slots-1)==0, "CardOps slot wrap");
inline bool route(){return activeMode==Mode::Writer&&screen>=28&&screen<=31;}
inline bool active(){switch(op.state){case State::Checking:case State::Confirm:case State::Writing:case State::Erasing:case State::Verifying:return true;default:return false;}}
inline void reset(){op=Operation{};}
inline bool selectedTarget();
// Record evidence in the validated RF session; pageReady gates advancement.
inline bool recordReadyPage(bool already){
 if(op.pageReady||op.next<0||op.next>=op.end||op.end>4||
    op.pages[op.next]!=Operation::PageResult::Pending||already==op.attempted||
    !selectedTarget()||collision||Telemetry::recoverField||!Telemetry::available()||
    !present||!valid(latest)||!same(latest,op.target))return false;
 op.pages[op.next]=already?Operation::PageResult::Already:Operation::PageResult::Verified;
 if(already)++op.already;
 else if(const auto reply=classify(op.writeStatus);reply!=Reply::Ack){
  op.ackMissing=true;
  if(op.warning==Reply::None)op.warning=reply;
 }
 ++op.ok;op.attempted=false;op.pageStarted=millis();
 ++op.next;op.pageReady=true;
 return true;
}
inline void stop(const char* en,const char* id,bool cancel=false){
 if(op.attempted){if(op.next>=0&&op.next<4)op.pages[op.next]=Operation::PageResult::Uncertain;op.uncertain=true;++op.failed;op.attempted=false;}
 op.pageReady=false;
 op.en=en;op.id=id;op.reported=true;
 op.state=op.ok?State::Partial:op.uncertain?State::Uncertain:cancel?State::Cancelled:State::Failed;
 results[op.erase]=op;

}
inline void lost(const char* en){
 if(!active())return;
 if(!strcmp(en,"CANCELLED"))stop(en,"DIBATALKAN",true);
 else if(!strcmp(en,"CARD REMOVED"))stop(en,"KARTU DILEPAS");
 else if(!strcmp(en,"RF OFF"))stop(en,"RF NONAKTIF");
 else if(!strcmp(en,"READER UNAVAILABLE"))stop(en,"PEMBACA NONAKTIF");
 else if(!strcmp(en,"RF RECOVERING"))stop(en,"PEMULIHAN RF");
 else if(!strcmp(en,"SPI ERROR"))stop(en,"SPI GAGAL");
 else if(!strcmp(en,"READER SLEEP"))stop(en,"PEMBACA TIDUR");
 else if(!strcmp(en,"MULTIPLE CARDS"))stop(en,"BEBERAPA KARTU");
 else if(!strcmp(en,"SELF TEST"))stop("SELF TEST","UJI PEMBACA",true);
 else stop(en,"SELEKSI GAGAL");
}
constexpr uint16_t crcA(const byte* p, unsigned n){
 uint16_t crc=0x6363;
 while(n--){byte x=*p++^byte(crc);x^=x<<4;crc=(crc>>8)^(uint16_t(x)<<8)^(uint16_t(x)<<3)^(x>>4);}
 return crc;
}
constexpr byte crcVector[]={0x30,4};
static_assert(crcA(crcVector,2)==0xee26,"CRC_A READ(4)");
constexpr bool frameOK(const byte* data,unsigned length,unsigned capacity,unsigned payload){
 return data&&length<=capacity&&length>=2&&payload==length-2&&
  crcA(data,payload)==(uint16_t(data[payload+1])<<8|data[payload]);
}
constexpr byte frameVector[]={0x30,4,0x26,0xee};
constexpr byte corruptFrame[]={0x30,4,0x27,0xee};
static_assert(!frameOK(corruptFrame,4,4,2)&&!frameOK(frameVector,4,3,2),"CardOps CRC and capacity rejection");
static_assert(frameOK(frameVector,4,4,2)&&!frameOK(nullptr,4,4,2)&&
 !frameOK(frameVector,3,4,2)&&!frameOK(frameVector,5,4,2)&&
 !frameOK(frameVector,4,4,1),"CardOps frame bounds");
inline bool read(uint8_t address,byte (&data)[18]){
 byte n=sizeof data;
 const auto rc=Telemetry::readBlock(address,data,&n);
 if(rc==MFRC522::STATUS_OK&&n==sizeof data&&frameOK(data,n,sizeof data,16))return true;
 Telemetry::recoverField=true;
 if(rc==MFRC522::STATUS_CRC_WRONG)stop("CRC FAILED","CRC GAGAL");
 return false;
}
inline bool selectedTarget(){
 return valid(op.target)&&op.target.n==7&&reader.uid.size==7&&reader.uid.sak==0&&Telemetry::kind()==MFRC522::PICC_TYPE_MIFARE_UL&&
  !memcmp(reader.uid.uidByte,op.target.b,7);
}
inline bool singleTarget(){
 // The owner polled WUPA and selected a UID through all cascade levels.
 // Halt it and probe the remaining responders. Any extra response vetoes
 // the operation; we do not need to resolve every UID once it is unsafe.
 if(!selectedTarget()){stop("CARD CHANGED","KARTU BERUBAH");return false;}
 if(Telemetry::finish()!=MFRC522::STATUS_OK){stop("HALT FAILED","HALT GAGAL");return false;}
 byte atqa[2],n=sizeof atqa;
 const auto extra=Telemetry::poll(false,atqa,n);
 if(extra!=MFRC522::STATUS_TIMEOUT){
  Telemetry::recoverField=true;
  const bool multiple=extra==MFRC522::STATUS_OK||extra==MFRC522::STATUS_COLLISION;
  stop(multiple?"MULTIPLE CARDS":"INVENTORY UNCERTAIN",multiple?"BEBERAPA KARTU":"INVENTARIS TAK PASTI");return false;
 }
 // Timeout is only a negative observation. WUPA also wakes halted tags;
 // the following selector rejects unresolved UID collisions at both levels.
 n=sizeof atqa;
 const auto rc=Telemetry::poll(true,atqa,n);
 if(rc==MFRC522::STATUS_COLLISION){Telemetry::recoverField=true;lost("MULTIPLE CARDS");return false;}
 if(rc!=MFRC522::STATUS_OK||n!=sizeof atqa||atqa[0]!=0x44||atqa[1]!=0){
  Telemetry::recoverField=true;stop("RESELECT FAILED","SELEKSI ULANG GAGAL");return false;
 }
 const auto selection=Telemetry::selectType2Unbranched();
 if(selection!=MFRC522::STATUS_OK){
  stop(selection==MFRC522::STATUS_COLLISION?"UID COLLISION":"INVENTORY UNCERTAIN",
       selection==MFRC522::STATUS_COLLISION?"TABRAKAN UID":"INVENTARIS TAK PASTI");return false;
 }
 if(!selectedTarget()){Telemetry::recoverField=true;stop("CARD CHANGED","KARTU BERUBAH");return false;}
 return true;
}
// Page 2 byte 2: bits 0..2 are block locks; bits 4..7 are L4..L7.
constexpr bool pageLocked(byte lock0,unsigned p){return p>=4&&p<=7&&(lock0&(1u<<p));}
constexpr bool lockFixture(){
 for(unsigned m=0;m<256;++m){
  if(pageLocked(byte(m),4)!=bool(m&16)||pageLocked(byte(m),5)!=bool(m&32)||
     pageLocked(byte(m),6)!=bool(m&64)||pageLocked(byte(m),7)!=bool(m&128))return false;
 }
 return true;
}
static_assert(lockFixture(),"NTAG21x static locks L4-L7");
inline int configPage(){
 byte cmd[3]={0x60},response[10],n=sizeof response,bits=0;
 const byte prefix[]={0,4,4,2,1,0};
 if(reader.PCD_CalculateCRC(cmd,1,cmd+1)!=MFRC522::STATUS_OK||
    reader.PCD_TransceiveData(cmd,sizeof cmd,response,&n,&bits,0,true)!=MFRC522::STATUS_OK||
    n!=sizeof response||bits||!frameOK(response,n,sizeof response,8))return -1;
 if(memcmp(response,prefix,sizeof prefix)||response[7]!=3)return -2;
 switch(response[6]){case 0x0f:return 0x29;case 0x11:return 0x83;case 0x13:return 0xe3;default:return -3;}
}
// FAST_READ only CFG0 and CFG1, not the following PWD/PACK pages.
inline bool readConfig(byte page,byte (&cfg)[10]){
 byte cmd[5]={0x3a,page,byte(page+1)},n=sizeof cfg,bits=0;
 return reader.PCD_CalculateCRC(cmd,3,cmd+3)==MFRC522::STATUS_OK&&
  reader.PCD_TransceiveData(cmd,sizeof cmd,cfg,&n,&bits,0,true)==MFRC522::STATUS_OK&&
  n==sizeof cfg&&!bits&&frameOK(cfg,n,sizeof cfg,8);
}
enum class Mirror { Safe, Invalid, Overlap };
constexpr Mirror checkMirror(unsigned config,unsigned mode,unsigned page,unsigned offset){
 if(!mode)return Mirror::Safe;
 if(mode>3||(config!=0x29&&config!=0x83&&config!=0xe3))return Mirror::Invalid;
 const unsigned last=config-2, tail=mode==1?3:mode==2?1:5;
 if(page<4||page>last-tail||offset>3||(page==last-tail&&offset>(mode==3?2u:1u)))return Mirror::Invalid;
 const unsigned start=4*page+offset, end=start+(mode==1?14:mode==2?6:21);
 if(end>4*(last+1))return Mirror::Invalid;
 return start<32&&end>16?Mirror::Overlap:Mirror::Safe;
}
constexpr bool mirrorFixture(){
 for(unsigned cfg: {0x29u,0x83u,0xe3u})for(unsigned mode=1;mode<=3;++mode){
  const unsigned tail=mode==1?3:mode==2?1:5;
  const unsigned bound=cfg-2-tail;
  for(unsigned offset=0;offset<4;++offset){
   if(checkMirror(cfg,mode,7,offset)!=Mirror::Overlap||
      checkMirror(cfg,mode,8,offset)!=Mirror::Safe||
      checkMirror(cfg,mode,bound-1,offset)!=Mirror::Safe||
      checkMirror(cfg,mode,bound+1,offset)!=Mirror::Invalid||
      checkMirror(cfg,mode,bound,offset)!=(offset<=(mode==3?2u:1u)?Mirror::Safe:Mirror::Invalid))return false;
  }
 }
 return true;
}
static_assert(mirrorFixture(),"NTAG21x mirror offsets and bounds");
static_assert(checkMirror(0x29,1,36,1)==Mirror::Safe &&
 checkMirror(0x29,1,36,2)==Mirror::Invalid && checkMirror(0x29,1,37,0)==Mirror::Invalid &&
 checkMirror(0x83,2,128,1)==Mirror::Safe && checkMirror(0x83,2,129,0)==Mirror::Invalid &&
 checkMirror(0xe3,3,220,2)==Mirror::Safe && checkMirror(0xe3,3,221,0)==Mirror::Invalid &&
 checkMirror(0x29,3,7,2)==Mirror::Overlap && checkMirror(0x29,0,0,3)==Mirror::Safe,
 "CardOps mirror boundaries");
inline bool operationRoute(){return route()&&screen==(op.erase?29:28);}
inline void tick(uint32_t now){
 if(active()&&!operationRoute()){lost("CANCELLED");return;}
 if(!active())return;
 if(op.state==State::Confirm){
  if(uint32_t(now-op.started)>=30000u)stop("CONFIRM EXPIRED","KONFIRMASI HABIS",true);
  return;
 }
 if(op.state==State::Verifying&&uint32_t(now-op.verifyStarted)>=2500u)
  stop("VERIFY TIMEOUT","WAKTU VERIFIKASI HABIS");
 else if(uint32_t(now-op.started)>=30000u)stop("OPERATION TIMEOUT","WAKTU OPERASI HABIS");
 else if(uint32_t(now-op.pageStarted)>=6500u)stop("PAGE TIMEOUT","WAKTU HALAMAN HABIS");
}
inline void verifiedPage(){
 if(op.next==op.end){
  op.state=State::Success;
  op.en=op.already==op.ok?"ALREADY MATCHED":op.ackMissing?"DATA VERIFIED":op.erase?"ZERO FILL VERIFIED":"WRITE VERIFIED";
  op.id=op.already==op.ok?"DATA SUDAH COCOK":"DATA TERVERIFIKASI";
  results[op.erase]=op;
 }else{
  op.state=op.erase?State::Erasing:State::Writing;
  op.en=op.erase?"ZERO FILL":"WRITING";op.id=op.erase?"MENGISI NOL":"MENULIS";
 }
}
inline void complete(){
 if(!op.pageReady)return;
 tick(millis());
 if(!active()||!op.pageReady)return;
 if(Telemetry::recoverField||!Telemetry::available()){lost("RF RECOVERING");return;}
 if(!present||!valid(latest)||!same(latest,op.target)){lost("CARD REMOVED");return;}
 op.pageReady=false;
 op.pageStarted=millis();
 verifiedPage();
}
inline void service(const ID& id){
 tick(millis());
 if(!active()||op.state==State::Confirm||op.pageReady)return;
 if(collision){stop("MULTIPLE CARDS","BEBERAPA KARTU");return;}
 if(!valid(id)||!same(id,op.target)){stop("CARD CHANGED","KARTU BERUBAH");return;}
 if(readOnly){stop("READ ONLY","HANYA BACA");return;}
 if(readerPower!=ReaderPower::Awake){lost("READER SLEEP");return;}
 if(!version){lost("READER UNAVAILABLE");return;}
 if(Telemetry::recoverField||inventoryResetPending){lost("RF RECOVERING");return;}
 if(!rfEnabled){lost("RF OFF");return;}
 if(!present||!valid(latest)||!same(latest,id)){lost("CARD REMOVED");return;}
 if(inventoryActive){stop("INVENTORY BUSY","INVENTARIS AKTIF");return;}
 if(!Telemetry::available()){lost("READER UNAVAILABLE");return;}
 if(op.next<0||op.next>=op.end||op.end>4){stop("INVALID PAGE","HALAMAN TIDAK SAH");return;}
 if(type!=MFRC522::PICC_TYPE_MIFARE_UL||id.n!=7){stop("UNSUPPORTED TAG","TAG TAK DIDUKUNG");return;}
 if(!atqaValid||atqaBytes[0]!=0x44||atqaBytes[1]!=0){stop("UNSUPPORTED ATQA","ATQA TAK DIDUKUNG");return;}
 if(!singleTarget())return;
 byte data[4]{};
 if(!op.erase)memcpy(data,op.source.bytes+4*op.next,sizeof data);
 {
  const int config=configPage();
  if(config<0){if(config==-1){Telemetry::recoverField=true;stop("GET_VERSION FAILED","GET_VERSION GAGAL");}else if(config==-3)stop("UNSUPPORTED TAG","TAG TAK DIDUKUNG");else stop("INVALID TAG VERSION","VERSI TAG TIDAK SAH");return;}
  const int model=config==0x29?213:config==0x83?215:216;
  if(op.model&&op.model!=model){stop("TAG MODEL CHANGED","MODEL TAG BERUBAH");return;}
  op.model=model;
  byte map[18],cfg[10];
  // READ(2): static locks at offsets 2/3; CC at offsets 4..7.
  if(!read(2,map)){if(active())stop("CC / LOCK READ FAILED","BACA CC / KUNCI GAGAL");return;}
  const byte capacity=config==0x29?0x12:config==0x83?0x3e:0x6d;
  if(map[4]!=0xe1){stop("CC INVALID","CC TIDAK SAH");return;}
  if(map[5]!=0x10||map[6]<2||map[6]>capacity){stop("UNSUPPORTED MAP","PETA TAK DIDUKUNG");return;}
  if(map[7]&0xf0){stop("READ ACCESS DENIED","AKSES BACA DITOLAK");return;}
  if(map[7]&0x0f){stop("WRITE ACCESS DENIED","AKSES TULIS DITOLAK");return;}
  for(int p=op.next;p<op.end;++p)if(pageLocked(map[2],4+p)){stop("PAGE LOCKED","HALAMAN TERKUNCI");return;}
  if(!readConfig(config,cfg)){Telemetry::recoverField=true;stop("CONFIG UNAVAILABLE","KONFIG TAK TERBACA");return;}
  const byte auth0=cfg[3],access=cfg[4],mirrorMode=cfg[0]>>6,mirrorPage=cfg[2];
  // PROT affects reads; AUTH0 protects writes regardless of PROT.
  // CFGLCK protects configuration, not pages 4..7.
  if(auth0<4+op.end){if(access&0x80)stop("READ/WRITE NEED AUTH","BACA/TULIS PERLU IZIN");else stop("AUTH REQUIRED","PERLU AUTENTIKASI");return;}
  const auto mirror=checkMirror(config,mirrorMode,mirrorPage,(cfg[0]>>4)&3);
  if(mirror==Mirror::Invalid){stop("INVALID MIRROR CONFIG","KONFIG CERMIN SALAH");return;}
  if(mirror==Mirror::Overlap){stop("MIRROR OVERLAP RISK","RISIKO CERMIN DATA");return;}
  if(op.state==State::Checking){
   op.started=millis();op.state=State::Confirm;op.en=op.erase?"CONFIRM ZERO FILL":"CONFIRM OVERWRITE";
   op.id=op.erase?"KONFIRMASI ISI NOL":"KONFIRMASI TIMPA";
   Buttons::fence(millis());return;
  }
 }
 if(op.state!=State::Verifying){
  byte before[18];
  if(!read(4,before)){if(active())stop("TARGET READ FAILED","BACA TARGET GAGAL");return;}
  memcpy(op.before,before+4*op.next,4);
  tick(millis());
  if(!active())return;
  if(!memcmp(op.before,data,4)){
   if(!recordReadyPage(true))stop("INVALID PAGE RESULT","HASIL TIDAK SAH");
   return;
  }
  op.attempted=true;
  op.writeStatus=Telemetry::PageWriter::writePage(4+op.next,data);
  if(op.writeStatus==MFRC522::STATUS_COLLISION){
   Telemetry::recoverField=true;stop("WRITE COLLISION","TABRAKAN RF");return;
  }
  op.verifyStarted=millis();op.state=State::Verifying;op.en="VERIFYING";op.id="MEMVERIFIKASI";
  return; // Reselect and verify in the next poll. Never retry a write.
 }
 byte verify[18];
 if(!read(4,verify)){if(active())stop("VERIFY READ FAILED","BACA ULANG GAGAL");return;}
 // Interpret the validated frame before any timeout or teardown.
 const byte* actual=verify+4*op.next;
 if(memcmp(actual,data,4)){
  if(!memcmp(actual,op.before,4)){
   op.pages[op.next]=Operation::PageResult::Failed;op.attempted=false;++op.failed;
   if(op.writeStatus==MFRC522::STATUS_TIMEOUT)stop("WRITE TIMEOUT","WAKTU TULIS HABIS");
   else if(op.writeStatus==MFRC522::STATUS_MIFARE_NACK)stop("WRITE NAK","TULIS DITOLAK");
   else if(op.writeStatus==MFRC522::STATUS_OK)stop("VERIFY FAILED","VERIFIKASI GAGAL");
   else stop(replyLabel(classify(op.writeStatus)),"VERIFIKASI GAGAL");
  }else stop("VERIFY MISMATCH","DATA BACA BERBEDA");
  return;
 }
 if(!recordReadyPage(false))stop("INVALID PAGE RESULT","HASIL TIDAK SAH");
}
inline bool input(int i,bool held){
 if(!route())return false;
 if(i==Buttons::Back){if(active()){lost("CANCELLED");}else screen=-1;return true;}
 if(held||screen>=30)return true;
 if(!active()&&op.reported&&op.erase!=(screen==29)){const int slot=op.slot;reset();op.slot=slot;}
 if(op.state==State::Confirm){
  if(i==Buttons::Ok&&uint32_t(millis()-op.started)<30000u){op.started=op.pageStarted=millis();op.state=op.erase?State::Erasing:State::Writing;op.en=op.erase?"ZERO FILL":"WRITING";op.id=op.erase?"MENGISI NOL":"MENULIS";}
  return true;
 }
 if(active())return true;
 if((i==Buttons::Up&&screen==28)||i==Buttons::Down){
  const int slot=i==Buttons::Up?nextSlot(op.slot):op.slot;
  const int page=i==Buttons::Down?(op.page+1)%5:op.page;
  reset();op.slot=slot;op.page=page;return true;
 }
 if(i!=Buttons::Ok)return true;
 const int slot=op.slot,page=op.page;
 reset();op.slot=slot;op.page=page;op.erase=screen==29;
 if(readOnly){stop("READ ONLY","HANYA BACA");return true;}
 if(readerPower!=ReaderPower::Awake){stop("READER SLEEP","PEMBACA TIDUR");return true;}
 if(!version){stop("READER UNAVAILABLE","PEMBACA NONAKTIF");return true;}
 if(Telemetry::recoverField||inventoryResetPending){stop("RF RECOVERING","PEMULIHAN RF");return true;}
 if(inventoryActive){stop("INVENTORY BUSY","INVENTARIS AKTIF");return true;}
 if(page<0||page>4){stop("INVALID PAGE","HALAMAN TIDAK SAH");return true;}
 if(!rfEnabled){stop("RF OFF","RF NONAKTIF");return true;}
 if(collision){stop("MULTIPLE CARDS","BEBERAPA KARTU");return true;}
 if(!present||!valid(latest)){stop("NO TARGET CARD","TANPA KARTU TARGET");return true;}
 if(!op.erase){
  if(slot<0||slot>=ScanStore::Slots){stop("INVALID SOURCE SLOT","SLOT TIDAK SAH");return true;}
  const auto sourceState=ScanStore::inspect(slot,op.source,true);
  if(sourceState!=ScanStore::Slot::Valid){
   if(sourceState==ScanStore::Slot::Empty)stop("SOURCE SLOT EMPTY","SLOT SUMBER KOSONG");
   else if(sourceState==ScanStore::Slot::Unavailable)stop("STORAGE UNAVAILABLE","SIMPANAN TAK TERSEDIA");
   else stop("INVALID SOURCE DATA","DATA SUMBER RUSAK");
   return true;
  }
  if(op.source.count!=16||op.source.sak!=0||!valid(op.source.id)||op.source.id.n!=7||!op.source.aq||op.source.atqa[0]!=0x44||op.source.atqa[1]!=0){stop("NO TYPE 2 DATA","TANPA DATA TYPE 2");return true;}
  if(same(op.source.id,latest)){stop("SOURCE IS TARGET","SUMBER = TARGET");return true;}
 }
 op.target=latest;op.next=page==4?0:page;op.end=page==4?4:page+1;
 op.started=op.pageStarted=millis();op.state=State::Checking;op.reported=true;op.en="CHECKING TARGET";op.id="MEMERIKSA TARGET";
 return true;
}
inline bool render(char (&l)[6][22]){
 if(!route())return false;
 memset(l,0,sizeof l);
 #define C(i,...) snprintf(l[i],sizeof l[i],__VA_ARGS__)
 const bool id=!Layout::english;
 C(0,"%s",id?(screen==28?"TULIS TYPE 2":screen==29?"ISI NOL HAL. PILIHAN":screen==30?"HASIL WRITE TYPE 2":"HASIL ZERO FILL"):names[screen]);
 const bool history=screen>=30;
 const bool erase=screen==29||screen==31;
 const Operation& view=history?results[erase]:op;
 const bool reported=view.reported&&view.erase==erase;
 const ID& uid=reported?view.target:latest;
 if((reported||(!history&&present))&&valid(uid))hex(uid.b,uid.n,l[1]);
 if(history&&!reported){C(3,"%s",id?"BELUM ADA HASIL":"NO RESULT");return true;}
 const int p=reported||!view.reported?view.page:0;
 const char* range=p==4?"4-7":p==0?"4":p==1?"5":p==2?"6":"7";
 if(erase)C(2,"%s %s A:%d",id?"Hal":"Page",range,reported?view.already:0);
 else C(2,"Slot %02d %s A:%d",view.slot,range,reported?view.already:0);
 C(3,"%s",reported&&view.uncertain?(view.ok?"PARTIAL UNCERTAIN":"UNCERTAIN"):reported?(id?view.id:view.en):(id?"DEKATKAN KARTU":"PLACE TARGET CARD"));
 if(reported&&view.end){
  const int left=(p==4?4:1)-view.ok-view.failed;
  C(4,"OK %d %s %d %s %d",view.ok,id?"Ggl":"Fail",view.failed,id?"Sisa":"Left",left>0?left:0);
 }
 if(!history&&reported&&view.state==State::Confirm)C(5,"NTAG%d | OK?",view.model);
 else if(reported&&view.uncertain)C(5,"%s",id?view.id:view.en);
 else if(reported&&view.ackMissing){
  C(5,"%s",replyLabel(view.warning));
 }
 else if(reported&&view.model)C(5,"NTAG%d V:%d A:%d",view.model,view.ok-view.already,view.already);
 else C(5,"%s",screen==28?"^Slot vPage OK <>":screen==29?"vPage OK <>":"BACK = HOLD OK");
 #undef C
 return true;
}
}
