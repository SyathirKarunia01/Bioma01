#pragma once
#include <cassert>
#include <climits>
#include <cstdint>
#include <cstring>
#include <cstdio>
// In firmware, MFRC522.h provides byte. With BIOMA_NFC_HOST_FIXTURE,
// the fixture header must provide byte and the MFRC522 scope (PICC_Type,
// PICC_TYPE_*, STATUS_*) before including this file.
#ifndef BIOMA_NFC_HOST_FIXTURE
#include <MFRC522.h> // adjusted to project layout
#endif
#include "rfid_id.h" // adjusted to project layout

// Included after RFID internals. Only the main RFID loop owns SPI.
// Include contract: these symbols must already be visible from the enclosing
// RFID scope (including declarations from headers and the Arduino core):
// activeMode / Mode::Reader, screen, sak, atqaValid, atqaBytes, type,
// readerPower / ReaderPower::Awake, version, rfEnabled, inventoryResetPending,
// Telemetry::recoverField, Telemetry::readPublicPages, checkChip,
// inventoryActive, collision, present, latest, millis(),
// Buttons::{Back, Right, Up, Down, Ok}, nfcText(), hex(), ID, valid(), same().
namespace RFID::NFC {
struct Scan { ID id{}; uint8_t sak=0, atqa[2]{}; bool aq=false; MFRC522::PICC_Type kind=MFRC522::PICC_TYPE_UNKNOWN; };
inline Scan live, pair[2], jobTarget, readTarget;
inline unsigned jobSlot=0;
inline unsigned slot=0, infoView=0, pageView=0;
// Uid/TagType share value space with Page4/Page5; infoView and pageView are independent indices.
enum class View : uint8_t { Uid=0, TagType=1, Page4=0, Page5=1, Page6=2, Page7=3 };
constexpr bool validSlot(unsigned index){return index<2;}
static_assert(validSlot(0)&&validSlot(1)&&!validSlot(2)&&!validSlot(UINT_MAX),"NFC slot bounds");
// Up decrements to the previous item; down increments. Both wrap; index >= count returns 0.
constexpr unsigned stepView(unsigned index,unsigned count,bool up){
 return index>=count?0:up?(index?index-1:count-1):(index==count-1?0:index+1);
}
static_assert(stepView(0,0,true)==0&&stepView(0,2,true)==1&&stepView(1,2,false)==0&&
 stepView(0,4,true)==3&&stepView(3,4,false)==0&&stepView(UINT_MAX,4,false)==0,"NFC navigation");
enum State { Idle, NoCard, Missing, NotReady, Changed, Multi, Unsupported, CCRead, CCInvalid,
             Map, Denied, ReadFailed, RecheckFailed, Mismatch, Timeout, SelectFailed, Waiting, Match, Saved, Cleared, RFOff, Recovering, PollFailed, CRCFailed, FrameInvalid, InvalidSlot, UnsupportedAccess, TagNak, RFTimeout, StateCount };
inline State readStatus=Idle, slotStatus=Idle, scanState=NoCard;
enum Job { None, Container, First, Again, Store };
inline Job job=None;
inline bool commitReady=false;
inline uint32_t started=0;
constexpr bool expired(uint32_t now,uint32_t start){return uint32_t(now-start)>=1500u;}
static_assert(expired(1000u,UINT32_MAX-499u)&&!expired(999u,UINT32_MAX-499u),"NFC deadline rollover");
inline uint8_t raw[16]{}, first[16]{};
inline bool route(){return activeMode==Mode::Reader&&screen>=20&&screen<=22;}
inline const char* title(int s){return s==20?nfcText("INFO KARTU NFC","NFC CARD INFO"):s==21?nfcText("BACA MEMORI NFC","NFC MEMORY READ"):nfcText("BANDING KARTU","CARD COMPARISON");}
inline bool readResultValid=false;
inline bool readJob(){return job==Container||job==First||job==Again;}
inline void clearJob(){job=None;commitReady=false;jobTarget={};jobSlot=0;started=0;memset(first,0,sizeof first);}
inline void invalidateRead(State reason){
 readResultValid=false;readTarget={};memset(raw,0,sizeof raw);readStatus=reason;
}
inline void stopRead(State reason){clearJob();invalidateRead(reason);}
inline void stopStore(State reason){clearJob();slotStatus=reason;}
inline void stop(State reason){if(job==Store)stopStore(reason);else if(readJob())stopRead(reason);}
inline bool wasInNfc=false;
inline void reset(){
 clearJob();invalidateRead(Idle);slotStatus=Idle;live={};scanState=NoCard;
 infoView=pageView=0;wasInNfc=false;
}
inline void lost(State reason){
 live={};scanState=reason;stop(reason);
 if(readResultValid)invalidateRead(reason);
}
inline void tick(uint32_t now){
 const bool inNfc=route();
 if(!inNfc&&(wasInNfc||job!=None))reset();
 wasInNfc=inNfc;
 if(job!=None&&expired(now,started))stop(Timeout);
}
inline bool sameScan(const Scan& a,const Scan& b){
 return valid(a.id)&&valid(b.id)&&same(a.id,b.id)&&a.kind==b.kind&&a.sak==b.sak&&
        (!a.aq||!b.aq||!memcmp(a.atqa,b.atqa,2));
}
inline void capture(const ID& id){
 if(!route())return;
 if(!valid(id)){lost(SelectFailed);return;}
 Scan next{};next.id=id;next.sak=sak;next.aq=atqaValid;next.kind=type;
 if(next.aq)memcpy(next.atqa,atqaBytes,2);
 if(job!=None&&!sameScan(jobTarget,next))stop(Changed);
 if(readResultValid&&!sameScan(readTarget,next))invalidateRead(Changed);
 live=next;scanState=Idle;
}
inline State availability(){
 if(readerPower!=ReaderPower::Awake)return NotReady;
 if(!version)return Missing;
 if(!rfEnabled)return RFOff;
 if(inventoryResetPending||Telemetry::recoverField)return Recovering;
 if(checkChip||inventoryActive)return NotReady;
 if(collision)return Multi;
 if(!present||!valid(live.id))return scanState==Idle?NoCard:scanState;
 Scan current{latest,sak,{},atqaValid,type};
 if(current.aq)memcpy(current.atqa,atqaBytes,sizeof current.atqa);
 if(!sameScan(live,current))return Changed;
 return Idle;
}
constexpr State checkCC(uint8_t magic,uint8_t version,uint8_t size,uint8_t access){
 // CC size counts eight-byte units starting at page 4. Only pages 4–7
 // are supported here: this is a window check, not tag certification.
 const unsigned readAccess=access>>4;
 return magic!=0xe1||unsigned(size)*8u<sizeof first?CCInvalid:version!=0x10?Map:
        readAccess==0?Idle:readAccess==0xf?Denied:UnsupportedAccess;
}
// CRC_A, ISO/IEC 14443-A: reflected polynomial 0x8408, initial 0x6363.
constexpr uint16_t crcA(const byte* p,unsigned n){
 uint16_t crc=0x6363;
 for(unsigned i=0;i<n;++i){crc^=p[i];for(unsigned b=0;b<8;++b)crc=(crc>>1)^((crc&1)?0x8408:0);}
 return crc;
}
constexpr bool validFrame(const byte* frame,unsigned length){
 return frame&&length==18&&crcA(frame,16)==(uint16_t(frame[17])<<8|frame[16]);
}
// Reference: 16 zero bytes, CRC_A on the wire low byte first.
constexpr byte zeroFrame[18]={0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0x37,0x49};
constexpr byte corruptFrame[18]={1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0x37,0x49};
static_assert(validFrame(zeroFrame,18)&&!validFrame(corruptFrame,18)&&
 !validFrame(zeroFrame,17)&&!validFrame(zeroFrame,19)&&!validFrame(nullptr,18),"NFC frame contract");
// Independent MSB-first 0x1021 reference with reflected input/output.
constexpr byte rampFrame[18]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,0x77,0xf5};
static_assert(validFrame(rampFrame,18),"NFC ramp payload CRC_A");
constexpr byte readCommand[]={0x30,0x04};
static_assert(crcA(readCommand,2)==0xee26,"READ page 4 CRC_A");
static_assert(checkCC(0xe1,0x10,6,0xf)==Idle&&checkCC(0xe1,0x10,0x12,0)==Idle&&
 checkCC(0xe1,0x10,0x3e,0)==Idle&&checkCC(0xe1,0x10,0x6d,0)==Idle&&
 checkCC(0,0x10,6,0)==CCInvalid&&checkCC(0xe1,0x11,6,0)==Map&&
 checkCC(0xe1,0x10,5,0)==Idle&&checkCC(0xe1,0x10,2,0)==Idle&&
 checkCC(0xe1,0x10,1,0)==CCInvalid&&checkCC(0xe1,0x10,0,0)==CCInvalid,"CC window");
constexpr bool ccAccessFixture(){
 for(unsigned a=0;a<256;++a){
   const auto expected=a<0x10?Idle:a>=0xf0?Denied:UnsupportedAccess;
   if(checkCC(0xe1,0x10,2,byte(a))!=expected)return false;
 }
 return true;
}
static_assert(ccAccessFixture(),"CC read access independent of write nibble");
constexpr bool readNak(byte value,unsigned length,unsigned bits){
 const byte nibble=value&0x0f;
 return length==1&&bits==4&&(nibble==0||nibble==1||nibble==4||nibble==5);
}
static_assert(readNak(0,1,4)&&readNak(1,1,4)&&readNak(0xf4,1,4)&&readNak(5,1,4)&&
 !readNak(0xa,1,4)&&!readNak(2,1,4)&&!readNak(0,1,0)&&!readNak(0,0,4),"NFC four-bit NAK");
inline void service(){
 if(job==None)return;
 if(!route()){reset();return;}
 if(commitReady)return;
 if(expired(millis(),started)){stop(Timeout);return;}
 const State available=availability();if(available!=Idle){stop(available);return;}
 if(!sameScan(jobTarget,live)){stop(Changed);return;}
 if(job==Store){if(!validSlot(jobSlot)){stopStore(InvalidSlot);return;}commitReady=true;return;}
 if(live.kind!=MFRC522::PICC_TYPE_MIFARE_UL||live.id.n!=7||!live.aq||live.atqa[0]!=0x44||live.atqa[1]!=0){stop(Unsupported);return;}
 // READ (30h) returns four pages plus CRC_A. Probe only pages 3–6;
 // supported public window is fixed to 4–7, never inferred from SAK or CC size.
 byte command[4]={0x30,byte(job==Container?3:4),0,0};
 const uint16_t crc=crcA(command,2);
 command[2]=byte(crc);command[3]=byte(crc>>8);
 byte frame[18]{}, length=0, bits=0;
 const auto result=Telemetry::readPublicPages(command,frame,length,bits);
 if(expired(millis(),started)){stop(Timeout);return;}
 if(result==MFRC522::STATUS_COLLISION){lost(Multi);return;}
 if(result==MFRC522::STATUS_TIMEOUT){stopRead(RFTimeout);return;}
 if(result==MFRC522::STATUS_CRC_WRONG){stop(CRCFailed);return;}
 if(result==MFRC522::STATUS_NO_ROOM){stop(FrameInvalid);return;}
 if(result==MFRC522::STATUS_MIFARE_NACK||
    (result==MFRC522::STATUS_OK&&length==1&&readNak(frame[0],length,bits))){stop(TagNak);return;}
 if(result==MFRC522::STATUS_OK&&(length!=sizeof frame||bits)){stop(FrameInvalid);return;}
 if(result==MFRC522::STATUS_OK&&!validFrame(frame,length)){stop(CRCFailed);return;}
 if(result!=MFRC522::STATUS_OK){stop(job==Container?CCRead:job==First?ReadFailed:RecheckFailed);return;}
 if(job==Container){
   const State cc=checkCC(frame[0],frame[1],frame[2],frame[3]);
   if(cc!=Idle){stop(cc);return;}
   job=First;return;
 }
 if(job==First){memcpy(first,frame,sizeof first);job=Again;return;}
 if(memcmp(first,frame,sizeof first)){stop(Mismatch);return;}
 commitReady=true;
}
// Commit only after the RFID loop has successfully closed the session.
inline void complete(const Scan& observed){
 if(job==None)return;
 if(!route()){reset();return;}
 if(!commitReady)return;
 if(expired(millis(),started)){stop(Timeout);return;}
 const State available=availability();if(available!=Idle){stop(available);return;}
 if(!sameScan(jobTarget,live)||!sameScan(jobTarget,observed)||!sameScan(live,observed)){
   lost(Changed);return;
 }
 // Missing ATQA is not a mismatch, but cannot substitute for known ATQA at commit.
 if((jobTarget.aq||live.aq)&&!observed.aq){lost(SelectFailed);return;}
 if(job==Store){
   if(!validSlot(jobSlot)){stopStore(InvalidSlot);return;}
   assert(validSlot(jobSlot));
   pair[jobSlot]=observed;stopStore(Saved);return;
 }
 if(job!=Again){stop(RecheckFailed);return;}
 memcpy(raw,first,sizeof raw);readTarget=observed;readResultValid=true;
 clearJob();readStatus=Match;
}
inline bool input(int i,bool held){
 if(!route()||i==Buttons::Back)return false;
 if(job!=None)return true;
 if(screen==22&&held&&i==Buttons::Right){pair[0]={};pair[1]={};slotStatus=Cleared;return true;}
 if(held)return true;
 if(i==Buttons::Up||i==Buttons::Down){
   if(screen==20)infoView=stepView(infoView,2,i==Buttons::Up);
   if(screen==21)pageView=stepView(pageView,4,i==Buttons::Up);
   if(screen==22){slot=validSlot(slot)?slot^1u:0u;slotStatus=Idle;}
 }
 if(i==Buttons::Ok&&screen!=20){
   if(screen==22&&!validSlot(slot)){slotStatus=InvalidSlot;return true;}
   const auto ready=availability();
   job=screen==21?Container:Store;
   if(ready!=Idle){stop(ready);return true;}
   if(readJob())invalidateRead(Idle);
   jobSlot=slot;jobTarget=live;started=millis();
   (job==Store?slotStatus:readStatus)=Waiting;
 }
 return true;
}
inline const char* label(State s){
 static const char* const id[]={"Belum diuji","Tidak ada kartu","RC522 tak terdeteksi","RC522 belum siap","Kartu berubah","Benturan kartu","Tipe tak didukung","Gagal baca CC","CC tidak sah","Peta tak didukung","Baca tak diizinkan","Gagal baca data","Gagal baca ulang","Hasil baca berbeda","Waktu habis","Gagal pilih kartu","Tunggu pemindaian","16 byte cocok","Disimpan di RAM","Slot dikosongkan","RF mati","Pemulihan RC522","Gagal pindai","CRC tidak cocok","Respons tidak sah","Slot tidak sah","Akses tak didukung","Tag menolak baca","Waktu RF habis"};
 static const char* const en[]={"Not tested","No card","RC522 not detected","RC522 not ready","Card changed","Card collision","Unsupported type","CC read failed","Invalid CC","Unsupported map","Read denied","Data read failed","Recheck failed","Read mismatch","Read timeout","Selection failed","Waiting for scan","16 bytes match","Saved in RAM","Slots cleared","RF off","Reader recovering","Poll failed","CRC mismatch","Invalid response","Invalid slot","Unsupported access","Tag rejected read","RF timeout"};
 static_assert(sizeof id/sizeof *id==StateCount&&sizeof en/sizeof *en==StateCount,"NFC labels");
 const unsigned index=unsigned(s);return index<StateCount?nfcText(id[index],en[index]):nfcText("Status tak dikenal","Unknown status");
}
inline bool render(char (&l)[6][22]){
 if(!route())return false;
 memset(l,0,sizeof l);
 #define N(i,...) snprintf(l[i],sizeof l[i],__VA_ARGS__)
 N(0,"%s",title(screen));
 if(screen==20){
   N(5,"%s",nfcText("^v Info","^v Info"));
   const State a=availability();if(a!=Idle){N(2,"%s",label(a));return true;}
   if(infoView==static_cast<unsigned>(View::Uid)&&2u*live.id.n<sizeof l[1]){hex(live.id.b,live.id.n,l[1]);N(2,"UID: %u byte",unsigned(live.id.n));
     if(live.aq)N(3,"ATQA %02X%02X SAK %02X",live.atqa[0],live.atqa[1],live.sak);else N(3,"SAK %02X",live.sak);
     if(!live.aq)N(4,"%s",nfcText("ATQA tidak ada","ATQA unavailable"));
   }else{
     N(1,"%s",nfcText("Indikasi dari SAK","SAK indication"));
     N(2,"%s",live.kind==MFRC522::PICC_TYPE_MIFARE_UL?"Ultralight / Type 2":live.kind==MFRC522::PICC_TYPE_MIFARE_1K?"MIFARE Classic 1K":live.kind==MFRC522::PICC_TYPE_MIFARE_4K?"MIFARE Classic 4K":nfcText("Tipe tak diketahui","Unknown type"));
     N(4,"%s",nfcText("Kapasitas tak pasti","Capacity unverified"));
   }
 }else if(screen==21){
   N(1,"%s 4-7",nfcText("Halaman","Pages"));
   const State a=availability();
   const bool verified=readResultValid&&readStatus==Match&&a==Idle&&sameScan(readTarget,live);
   const State shown=readStatus==Match&&!verified?(a!=Idle?a:Changed):
                     (readStatus==Idle||readStatus==Waiting)&&a!=Idle?a:readStatus;
   N(2,"%s",label(shown));
   if(readJob()&&a==Idle)N(3,"%s",job==Container?nfcText("Baca CC","Reading CC"):job==First?nfcText("Baca data","Reading data"):nfcText("Baca ulang","Rechecking"));
   if(verified&&pageView<=static_cast<unsigned>(View::Page7)){hex(raw+4*pageView,4,l[3]);N(4,"%s %u",nfcText("Halaman","Page"),4+pageView);}
   N(5,"%s",nfcText("^v Data OK Baca","^v Data OK Read"));
 }else{
   const bool a=valid(pair[0].id), b=valid(pair[1].id);
   N(1,"%c UID%s SAK%s ATQA%s",validSlot(slot)?int('A'+slot):'?',
     !a||!b?"?":same(pair[0].id,pair[1].id)?"=":"!",
     !a||!b?"?":pair[0].sak==pair[1].sak?"=":"!",
     !a||!b||!pair[0].aq||!pair[1].aq?"?":memcmp(pair[0].atqa,pair[1].atqa,2)?"!":"=");
   // A ten-byte UID occupies 20 characters: reserve the whole line for it.
   if(a)hex(pair[0].id.b,pair[0].id.n,l[2]);else N(2,"A: %s",nfcText("kosong","empty"));
   if(b)hex(pair[1].id.b,pair[1].id.n,l[3]);else N(3,"B: %s",nfcText("kosong","empty"));
   N(4,"%s",!validSlot(slot)?label(InvalidSlot):slotStatus==Idle?"^v A/B OK RAM":label(slotStatus));
   N(5,"%s",nfcText("Tahan >: hapus RAM","Hold >: clear RAM"));
 }
 #undef N
 return true;
}
}
