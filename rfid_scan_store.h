#pragma once
// Included inside RFID. Separate records leave the legacy card database intact.
namespace ScanStore {
struct Record {
 uint32_t magic, sequence;
 ID id;
 uint8_t sak, aq, atqa[2], count, bytes[16];
};
constexpr uint32_t Magic=0x53434e31;
constexpr int Slots=16;
static_assert(Slots>0 && Slots<=99,"Invalid scan slot count");
enum SessionState { RFID_IDLE, RFID_DETECTED, RFID_READING, RFID_DATA_READY,
 RFID_CARD_REMOVED, RFID_SAVING, RFID_SAVED, RFID_DISCARD_CONFIRM, RFID_CLEARED, RFID_ERROR };
struct RFIDSession {
 Record record{}, replacement{};
 uint32_t readTimestamp=0, replacementTimestamp=0;
 bool cardPresent=false;
 SessionState state=RFID_IDLE;
} session;
Record& last=session.record;
Record shown{};
int replaceAction=0;
ID pending{}, observed{}, failedTarget{};
int saved=-1, cursor=0, action=0, detail=0;
bool autoSave=false, clearing=false, deleting=false;
uint32_t sequence=0;
uint8_t absent=0, pendingSAK=0, observedSAK=0, failedSAK=0;
uint32_t failedAt=0;
const char* tr(const char* id,const char* en){return Layout::english?en:id;}
unsigned pendingATQA=0, observedATQA=0, failedATQA=0;
unsigned currentATQA(){return atqaValid?0x10000u|(unsigned(atqaBytes[0])<<8)|atqaBytes[1]:0;}
bool matchesCurrent(const Record& r){
 return present&&!collision&&same(latest,r.id)&&sak==r.sak&&
  bool(r.aq)==atqaValid&&(!r.aq||!memcmp(atqaBytes,r.atqa,2));
}
const char* snapshotStatus(const Record& r){
 return !valid(r.id)?"":r.count==16?tr("DATA TERVERIFIKASI","DATA VERIFIED"):tr("UID TERBACA","UID READ");
}
bool retryWait=false;
const char* databaseStatus="";
const char* notice="";
const char* readStatus="";
const char* activeReadStatus="";
const char* replacementReadStatus="";
static_assert(sizeof(Record)==40 && offsetof(Record,bytes)==24,"Legacy scan layout");
struct Stored { Record record; uint32_t crc; };
static_assert(sizeof(Stored)==44,"Scan CRC layout");
enum class Slot { Empty, Valid, Corrupt, Unavailable };
void keyFor(int i,char (&key)[12]){key[0]=0;if(i>=0&&i<Slots)snprintf(key,sizeof key,"scan-%02d",i);}
bool sane(const Record& r){return r.magic==Magic&&valid(r.id)&&r.aq<=1&&(r.count==0||(r.count==16&&r.sak==0&&r.id.n==7));}
uint32_t digest(const Record& r){
 uint32_t h=0xffffffffu;
 auto add=[&](uint8_t b){h^=b;for(int j=0;j<8;++j)h=(h>>1)^((h&1)?0xedb88320u:0);};
 for(unsigned j=0;j<32;j+=8)add(r.magic>>j);
 for(unsigned j=0;j<32;j+=8)add(r.sequence>>j);
 add(r.id.n);for(auto b:r.id.b)add(b);
 add(r.sak);add(r.aq);for(auto b:r.atqa)add(b);add(r.count);for(auto b:r.bytes)add(b);
 return ~h;
}
bool equal(const Record& a,const Record& b){
 return a.magic==b.magic&&a.sequence==b.sequence&&a.id.n==b.id.n&&
 !memcmp(a.id.b,b.id.b,sizeof a.id.b)&&a.sak==b.sak&&a.aq==b.aq&&
 !memcmp(a.atqa,b.atqa,sizeof a.atqa)&&a.count==b.count&&!memcmp(a.bytes,b.bytes,sizeof a.bytes);
}
bool sameContent(const Record& a,const Record& b){
 return same(a.id,b.id)&&a.sak==b.sak&&a.aq==b.aq&&
 (!a.aq||!memcmp(a.atqa,b.atqa,2))&&a.count==b.count&&
 (a.count==0||(a.count==16&&!memcmp(a.bytes,b.bytes,16)));
}
Slot inspect(int i,Record& r,bool requireCRC=false){
 r={};if(i<0||i>=Slots||!nv)return Slot::Unavailable;
 char k[12];keyFor(i,k);
 nvs_handle_t h;
 if(nvs_open(FactoryReset::rfid,NVS_READONLY,&h)!=ESP_OK)return Slot::Unavailable;
 size_t n=0;auto e=nvs_get_blob(h,k,nullptr,&n);
 Stored blob{};const bool sized=n==sizeof(Record)||n==sizeof(Stored);
 if(e==ESP_OK&&sized){const size_t expected=n;e=nvs_get_blob(h,k,&blob,&n);if(e!=ESP_OK||n!=expected)e=ESP_FAIL;}
 nvs_close(h);
 if(e==ESP_ERR_NVS_NOT_FOUND)return Slot::Empty;
 if(e==ESP_ERR_NVS_TYPE_MISMATCH)return Slot::Corrupt;
 if(e!=ESP_OK)return Slot::Unavailable;
 if((requireCRC&&n!=sizeof(Stored))||!sized||!sane(blob.record)||(n==sizeof(Stored)&&blob.crc!=digest(blob.record)))return Slot::Corrupt;
 r=blob.record;return Slot::Valid;
}
bool load(int i,Record& r){return inspect(i,r)==Slot::Valid;}
constexpr bool newer(uint32_t a,uint32_t b){return a!=b&&uint32_t(a-b)<0x80000000u;}
static_assert(newer(0,UINT32_MAX)&&!newer(UINT32_MAX,0)&&!newer(5,5)&&newer(6,5)&&!newer(5,6)&&!newer(0x80000000u,0),"Scan serial ordering");
void restore(){
 session={};pending={};observed={};shown={};sequence=0;saved=-1;detail=0;
 cursor=action=replaceAction=0;autoSave=false;notice=readStatus=activeReadStatus=replacementReadStatus="";clearing=deleting=false;
 absent=0;retryWait=false;bool unavailable=false,corrupt=false;
 for(int i=0;i<Slots;++i){Record r{};const auto state=inspect(i,r);
  unavailable|=state==Slot::Unavailable;corrupt|=state==Slot::Corrupt;
  if(state==Slot::Valid&&(saved<0||newer(r.sequence,sequence))){sequence=r.sequence;saved=i;}
 }
 saved=-1;
 databaseStatus=unavailable?tr("NVS TAK TERSEDIA","NVS UNAVAILABLE"):corrupt?tr("ADA SLOT RUSAK","CORRUPT SLOTS FOUND"):"";
}
void save(bool automatic=false){
 if(!sane(last)){notice=tr("BELUM ADA PINDAIAN","NO VALID SCAN");return;}
 if(!nv){notice=tr("NVS TAK TERSEDIA","NVS UNAVAILABLE");return;}
 int freeSlot=-1, duplicate=-1;bool duplicateUID=false;bool unavailable=false,corrupt=false;
 for(int i=0;i<Slots;++i){Record r{};const auto state=inspect(i,r);
  if(state==Slot::Empty&&freeSlot<0)freeSlot=i;
  if(state==Slot::Unavailable)unavailable=true;
  if(state==Slot::Corrupt)corrupt=true;
  if(state==Slot::Valid&&sameContent(last,r)&&(duplicate<0||i==saved))duplicate=i;
  if(state==Slot::Valid&&same(last.id,r.id))duplicateUID=true;
 }
 saved=-1;
 if(duplicate>=0){saved=duplicate;notice=tr("SUDAH TERSIMPAN","ALREADY SAVED");return;}
 if(unavailable){notice=tr("GALAT BASIS DATA","DATABASE ERROR");return;}
 if(automatic&&duplicateUID){notice=tr("UID SUDAH TERSIMPAN","UID ALREADY STORED");return;}
 if(freeSlot<0&&corrupt){notice=tr("ADA SLOT RUSAK","CORRUPT SLOTS FOUND");return;}
 if(freeSlot<0){notice=tr("DATABASE PENUH","SCAN DATABASE FULL");return;}
 char k[12];keyFor(freeSlot,k);const Stored blob{last,digest(last)};
 const bool written=StorageHealth::write(FactoryReset::rfid,k,&blob,sizeof blob,automatic);
 if(!written){notice=StorageHealth::isFullError(StorageHealth::lastWrite)?tr("PENYIMPANAN PENUH","STORAGE FULL"):tr("GALAT PENYIMPANAN","STORAGE ERROR");return;}
 StorageHealth::refresh(millis(),true);
 Record check{};
 // Preserve an uncertain slot for inspection; never erase on a read error.
 if(inspect(freeSlot,check,true)!=Slot::Valid||!equal(check,last)){notice=tr("VERIFIKASI GAGAL","VERIFY FAILED");return;}
 saved=freeSlot;notice=tr("SIMPAN TERVERIFIKASI","SAVE VERIFIED");
}
bool readPage(uint8_t page,byte (&data)[18]){
 byte n=sizeof data;
 if(Telemetry::readBlock(page,data,&n)!=MFRC522::STATUS_OK||n!=sizeof data)return false;
 uint16_t crc=0x6363;
 for(unsigned i=0;i<16;++i){byte x=data[i]^byte(crc);x^=x<<4;crc=(crc>>8)^(uint16_t(x)<<8)^(uint16_t(x)<<3)^(x>>4);}
 return data[16]==byte(crc)&&data[17]==byte(crc>>8);
}
void lost(const char* status,bool timeout=false){
 pending={};session.cardPresent=false;
 if(timeout){if(absent<3)++absent;if(absent>=3){observed={};retryWait=false;}}
 else absent=0;
 if(!timeout||absent>=3){
  if(valid(last.id))session.state=timeout?RFID_CARD_REMOVED:RFID_ERROR;
  if(screen==26)readStatus=status;
 }
}
// Best effort: a second responder may be invisible to anticollision.
bool reselect(const Record& target){
 const ID& id=target.id;
 const uint8_t expectedSAK=target.sak;
 if(Telemetry::finish()!=MFRC522::STATUS_OK){lost(tr("HALT GAGAL","HALT FAILED"));return false;}
 byte aq[2],n=2;
 const auto extra=Telemetry::poll(false,aq,n);
 if(extra!=MFRC522::STATUS_TIMEOUT){lost(tr("KARTU LAIN / RF","EXTRA CARD / RF"));return false;}
 n=2;const auto wake=Telemetry::poll(true,aq,n);
 if(wake==MFRC522::STATUS_TIMEOUT){lost(tr("KARTU DILEPAS","CARD REMOVED"),true);return false;}
 if(wake==MFRC522::STATUS_COLLISION){lost(tr("BANYAK KARTU","MULTIPLE CARDS"));return false;}
 if(wake!=MFRC522::STATUS_OK||n!=2||Telemetry::selectCard()!=MFRC522::STATUS_OK){lost(tr("SELEKSI ULANG GAGAL","RESELECT FAILED"));return false;}
 if((target.aq&&memcmp(aq,target.atqa,2))||reader.uid.size!=id.n||reader.uid.sak!=expectedSAK||memcmp(reader.uid.uidByte,id.b,id.n)){
  lost(tr("KARTU BERUBAH","CARD CHANGED"));return false;
 }
 return true;
}
void publish(Record next,uint32_t at,const char* status){
 next.sequence=++sequence;last=next;session.readTimestamp=at;
 session.replacement={};replacementReadStatus="";
 readStatus=activeReadStatus=status;session.cardPresent=matchesCurrent(last);
 session.state=session.cardPresent?RFID_DATA_READY:RFID_CARD_REMOVED;
 saved=-1;detail=0;notice="";
 // Recognize an identical verified snapshot even when auto-save is off.
 for(int i=0;i<Slots;++i){Record stored{};
  if(load(i,stored)&&sameContent(last,stored)){saved=i;break;}
 }
 if(saved>=0)session.state=RFID_SAVED;
 else if(autoSave){save(true);if(saved>=0)session.state=RFID_SAVED;}
}
void observe(const ID& id){
 absent=0;
 if(screen!=26||collision||!valid(id)||!present||!rfEnabled||!version||clearing){pending={};return;}
 const unsigned aq=currentATQA();
 session.cardPresent=valid(last.id)&&matchesCurrent(last);
 if(valid(session.replacement.id)){pending={};return;}
 if(session.cardPresent){pending={};session.state=saved>=0?RFID_SAVED:RFID_DATA_READY;return;}
 if(same(observed,id)&&observedSAK==sak&&observedATQA==aq){pending={};return;}
 if(!same(pending,id)||pendingSAK!=sak||pendingATQA!=aq){
  pending=id;pendingSAK=sak;pendingATQA=aq;observed={};
  session.state=RFID_DETECTED;notice="";
  readStatus=tr("PERIKSA KARTU","CHECKING CARD");return;
 }
 if(retryWait&&same(failedTarget,id)&&failedSAK==sak&&failedATQA==aq&&uint32_t(millis()-failedAt)<750)return;
 auto retry=[&](){session.state=RFID_ERROR;pending=id;pendingSAK=sak;pendingATQA=aq;failedTarget=id;failedSAK=sak;failedATQA=aq;failedAt=millis();retryWait=true;};
 session.state=RFID_READING;
 Record next{};next.magic=Magic;next.id=id;next.sak=sak;
 next.aq=atqaValid;if(next.aq)memcpy(next.atqa,atqaBytes,2);
 if(!reselect(next)){retry();return;}
 const bool type2=reader.PICC_GetType(reader.uid.sak)==MFRC522::PICC_TYPE_MIFARE_UL;
 readStatus=type2?tr("TIPE 2 TAK DIDUKUNG","UNSUPPORTED TYPE 2"):snapshotStatus(next);
 if(type2&&next.sak==0&&id.n==7){
  byte a[18]{},b[18]{};
  if(!readPage(3,a)){readStatus=tr("BACA CC GAGAL","CC READ FAILED");retry();return;}
  if(a[0]!=0xe1||a[1]!=0x10||a[2]<2||(a[3]>>4)!=0){
   readStatus=tr("CC TAK DIDUKUNG","CC NOT SUPPORTED");
  }else{
   if(!readPage(4,a)){readStatus=tr("BACA DATA GAGAL","MEMORY READ FAILED");retry();return;}
   readStatus=tr("MEMORI TERBACA","MEMORY READ");
   if(!reselect(next)){retry();return;}
   if(!readPage(4,b)||memcmp(a,b,16)){
    readStatus=tr("DATA BELUM TERVERIF.","DATA NOT VERIFIED");retry();return;
   }
   next.count=16;memcpy(next.bytes,a,16);
  }
  if(!reselect(next)){retry();return;}
  if(next.count)readStatus=snapshotStatus(next);
 }
 if(Telemetry::finish()!=MFRC522::STATUS_OK){lost(tr("HALT GAGAL","HALT FAILED"));retry();return;}
 observed=id;observedSAK=sak;observedATQA=aq;pending={};retryWait=false;
 // A prior save is only sufficient if the slot is still readable and matches.
 if(saved>=0){Record stored{};if(!load(saved,stored)||!sameContent(last,stored))saved=-1;}
 if(valid(last.id)&&saved<0){replacementReadStatus=readStatus;readStatus=activeReadStatus;session.replacement=next;session.replacementTimestamp=millis();replaceAction=0;return;}
 publish(next,millis(),readStatus);
}
void clearDisplay(){if(valid(last.id)&&matchesCurrent(last)){observed=last.id;observedSAK=last.sak;observedATQA=currentATQA();}session={};session.state=RFID_CLEARED;pending={};saved=-1;detail=0;notice=readStatus=activeReadStatus=replacementReadStatus="";clearing=false;}
Slot deleteState=Slot::Unavailable;
int deleteSlot=-1;
void cancelReplacement(){
 session.replacement={};session.replacementTimestamp=0;replaceAction=0;
 session.state=saved>=0?RFID_SAVED:session.cardPresent?RFID_DATA_READY:RFID_CARD_REMOVED;
 replacementReadStatus="";notice="";readStatus=activeReadStatus;
}
bool input(int i,bool held){
 if(screen<26||screen>27)return false;
 if(i!=Buttons::Up&&i!=Buttons::Down&&i!=Buttons::Left&&i!=Buttons::Right&&i!=Buttons::Ok&&i!=Buttons::Back)return true;
 if(i==Buttons::Ok&&held)i=Buttons::Back;
 if(screen==26&&valid(session.replacement.id)){
  if(i==Buttons::Back){cancelReplacement();return true;}
  if(i==Buttons::Up||i==Buttons::Down)replaceAction=(replaceAction+(i==Buttons::Down?1:2))%3;
  if(i==Buttons::Ok&&!held){
   if(replaceAction==0){session.state=RFID_SAVING;save();if(saved>=0)session.state=RFID_SAVED;else session.state=RFID_ERROR;}
   if(replaceAction==1||(replaceAction==0&&saved>=0))publish(session.replacement,session.replacementTimestamp,replacementReadStatus);
   if(replaceAction==2){cancelReplacement();}
  }
  return true;
 }
 if(i==Buttons::Back){pending={};if(clearing||deleting){
  if(clearing)session.state=saved>=0?RFID_SAVED:session.cardPresent?RFID_DATA_READY:RFID_CARD_REMOVED;
  clearing=deleting=false;deleteSlot=-1;shown={};notice="";return true;
 }notice="";if(screen==27){screen=26;detail=0;return true;}return false;}
 if(clearing){if(!held&&i==Buttons::Up){save();if(saved>=0)clearDisplay();}if(!held&&i==Buttons::Ok)clearDisplay();return true;}
 if(deleting){if(!held&&i==Buttons::Ok){
  const int slot=deleteSlot;
  char k[12];keyFor(slot,k);Record current{};
  bool removed=false;
  const auto state=inspect(slot,current);
  if(state==deleteState&&(state==Slot::Corrupt||(state==Slot::Valid&&equal(shown,current)))){
   nvs_handle_t h;
   if(nvs_open(FactoryReset::rfid,NVS_READWRITE,&h)==ESP_OK){
    auto e=nvs_erase_key(h,k);if(e==ESP_OK)e=nvs_commit(h);
    nvs_close(h);removed=e==ESP_OK;
   }
  }
  const bool ok=removed&&inspect(slot,current)==Slot::Empty;
  if(removed&&saved==slot)saved=-1;
  notice=ok?tr("HAPUS TERVERIFIKASI","DELETE VERIFIED"):tr("HAPUS GAGAL","DELETE FAILED");
  StorageHealth::refresh(millis(),removed);shown={};detail=0;deleting=false;deleteSlot=-1;
 }return true;}
 if(i==Buttons::Left||i==Buttons::Right){detail=(detail+(i==Buttons::Right?1:5))%6;return true;}
 if(held)return true;
 if(screen==26){
  if(i==Buttons::Up||i==Buttons::Down)action=(action+(i==Buttons::Down?1:4))%5;
  if(i==Buttons::Ok)switch(action){case 0:session.state=RFID_SAVING;save();session.state=saved>=0?RFID_SAVED:RFID_ERROR;break;case 1:autoSave=!autoSave;notice="";break;case 2:screen=27;pending={};notice="";detail=0;break;case 3:if(valid(last.id)){clearing=true;session.state=RFID_DISCARD_CONFIRM;}break;case 4:screen=8;offset=1;break;}
 }else{
  if(i==Buttons::Up||i==Buttons::Down){cursor=(cursor+(i==Buttons::Down?1:Slots-1))%Slots;detail=0;notice="";}
  if(i==Buttons::Ok){deleteState=inspect(cursor,shown);deleting=deleteState==Slot::Valid||deleteState==Slot::Corrupt;deleteSlot=deleting?cursor:-1;
   if(!deleting)notice=deleteState==Slot::Empty?tr("SLOT KOSONG","EMPTY SLOT"):tr("NVS TAK TERSEDIA","NVS UNAVAILABLE");
  }
 }
 return true;
}
bool render(char (&l)[6][22]){
 if(screen<26||screen>27)return false;
 memset(l,0,sizeof l);
 #define S(i,...) snprintf(l[i],sizeof l[i],__VA_ARGS__)
 if(screen==26&&valid(session.replacement.id)){
  S(0,"%s",tr("DATA BELUM DISIMPAN","UNSAVED CARD DATA!"));
  S(1,"%c %s",replaceAction==0?'>':' ',tr("SIMPAN LAMA DULU","SAVE OLD CARD FIRST"));
  S(2,"%c %s",replaceAction==1?'>':' ',tr("GANTI DATA","REPLACE DATA"));
  S(3,"%c %s",replaceAction==2?'>':' ',tr("BATAL","CANCEL"));
  S(4,"%s",*notice?notice:replacementReadStatus);S(5,"%s",tr("TAHAN OK: BATAL","HOLD OK: CANCEL"));return true;
 }
 if(clearing&&screen==26){S(0,"%s",tr("BERSIHKAN TAMPILAN?","DISCARD SESSION?"));S(2,"%s",tr("UP SIMPAN DULU","UP SAVE FIRST"));S(3,"%s",tr("OK BUANG","OK DISCARD"));S(4,"%s",notice);S(5,"%s",tr("TAHAN OK: BATAL","HOLD OK: CANCEL"));return true;}
 if(deleting&&screen==27){S(0,"%s",tr("HAPUS PINDAIAN?","DELETE SAVED SCAN?"));if(deleteState==Slot::Valid)hex(shown.id.b,shown.id.n,l[1]);else S(1,"%s",tr("SLOT RUSAK","CORRUPT SLOT"));S(2,"SLOT %02d",deleteSlot);S(4,"%s",tr("OK HAPUS","OK DELETE"));S(5,"%s",tr("TAHAN OK: BATAL","HOLD OK: CANCEL"));return true;}
 const char* actions[]={tr("SIMPAN PINDAIAN","SAVE CARD"),tr("SIMPAN OTOMATIS","TOGGLE AUTO SAVE"),tr("BUKA PINDAIAN","CARD HISTORY"),tr("BERSIHKAN LAYAR","DISCARD DATA"),tr("PENGATURAN KARTU","CARD SETTINGS")};
 Record record{};const Record* r=&last;Slot state=Slot::Valid;
 if(screen==27){S(0,"%s %d/%d",tr("TERSIMPAN","SAVED SCAN"),cursor,Slots-1);state=inspect(cursor,record);r=&record;}
 else if(valid(last.id))S(0,"%s",session.cardPresent?tr("DATA SIAP","DATA READY"):tr("DATA DIPERTAHANKAN","DATA PRESERVED"));
 else S(0,"%s",autoSave?tr("SIMPAN OTO (SESI)","AUTO SAVE (SESSION)"):tr("PINDAI SAJA","SCAN ONLY"));
 const int d=detail>=0&&detail<6?detail:0;
 if(!valid(r->id))S(1,"%s",screen==26?tr("PINDAI SATU KARTU","SCAN ONE CARD"):state==Slot::Empty?tr("SLOT KOSONG","EMPTY SLOT"):state==Slot::Corrupt?tr("SLOT RUSAK","CORRUPT SLOT"):tr("SLOT TAK TERSEDIA","SLOT UNAVAILABLE"));
 else if(!d){hex(r->id.b,r->id.n,l[1]);S(2,"%s %s",r->count?"P4-7":tr("UID SAJA","UID ONLY"),screen==27||saved>=0?tr("TERSIMPAN","SAVED"):tr("BELUM SIMPAN","NOT SAVED"));}
 else if(d==1){S(1,"%s", r->sak==0?"Type 2":r->sak==8?"Classic 1K":r->sak==0x18?"Classic 4K":tr("TIPE LAIN","OTHER TYPE"));if(r->aq)S(2,"ATQA %02X%02X SAK %02X",r->atqa[0],r->atqa[1],r->sak);else S(2,"ATQA N/A SAK %02X",r->sak);}
 else if(r->count==16){hex(r->bytes+4*(d-2),4,l[1]);S(2,"%s %d",tr("HALAMAN PUBLIK","PUBLIC PAGE"),d+2);}
 else S(2,"%s",tr("DATA TIDAK DIBACA","MEMORY NOT READ"));
 S(3,"%s",*notice?notice:screen==26&&*readStatus?readStatus:databaseStatus);
 S(4,"%s",screen==26?actions[action>=0&&action<5?action:0]:tr("OK HAPUS","OK DELETE"));
 S(5,"%s",tr("L/R DETAIL; OK AKSI","L/R DETAIL; OK APPLY"));
 #undef S
 return true;
}
}
