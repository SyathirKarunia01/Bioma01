#pragma once
#include <esp_timer.h>
namespace Management {
using namespace PlantEngine;
constexpr unsigned cap=8;
constexpr uint64_t minute=60000000ULL;
uint64_t clockNow(){return esp_timer_get_time();}
constexpr bool due(uint64_t elapsed,unsigned minutes){return minutes&&elapsed>=minutes*minute;}
constexpr double difference(double a,double b){return a-b;}
static_assert(!due(minute-1,1)&&due(minute,1)&&!due(minute,0)&&difference(13,10)==3,"schedule and delta");
const char* names[]={"Care tasks","Profile comparison","Experiments","Maintenance","Data quality","Snapshots","Installation guide"};
const char* categories[]={"Watering","Fertilizing","Pruning","Soil replacement","Pest inspection","Leaf inspection","Plant cleaning","General maintenance","Custom task"};
const char* taskStates[]={"PENDING","IN PROGRESS","COMPLETED","POSTPONED","CANCELLED"};
const char* expStates[]={"PLANNED","RUNNING","PAUSED","COMPLETED","CANCELLED"};
const char* modes[]={"Daily interval","Weekly interval","Custom interval","Event based","Manual schedule"};
const char* labels[]={"Temp","RH","Soil","VPD","Pressure","Dew","Abs humidity","Comfort"};
const char* unit[]={"C","%RH","%rel","kPa","hPa","C","g/m3","/100"};
constexpr unsigned channel[]={0,0,2,0,1,0,0,0};
enum Quality:uint8_t{Valid,Stale,Estimated,Invalid,Uncalibrated,Error,Missing};
const char* qualities[]={"VALID","STALE","ESTIMATED","INVALID","NOT CALIBRATED","SENSOR ERROR","INSUFFICIENT DATA"};
Quality qualityOf(unsigned sensor){auto& s=SensorHealth::sensors[sensor];if(s.failures)return s.error==SensorHealth::BadData||s.error==SensorHealth::Rail||s.error==SensorHealth::Spike?Invalid:Error;if(!s.seen)return Missing;if(!s.fresh())return Stale;if(sensor==2&&!Advanced::calibrated())return Uncalibrated;return Valid;}
struct Frame {double value[8]{};uint8_t state[8]{};uint32_t session=0;uint64_t at=0;uint8_t stage=0,plant=0,calibrated=0;int8_t stress=-1;int dry=0,wet=0;uint8_t reserved[11]{};};
Frame capture(unsigned p){Frame f{};float x[5];live(x);auto a=Advanced::airMetrics();double values[]={x[0],x[1],x[2],x[3],x[4],a.dew,a.absolute,NAN};
 double scores[4];bool complete=true;auto& profile=db.plant[p];for(unsigned i=0;i<4;++i){auto r=profile.target[profile.stage][i];complete&=isfinite(x[i]);scores[i]=Wellbeing::component(x[i],r.lo,r.goal,r.hi);}if(complete)values[7]=Wellbeing::combine(scores,Wellbeing::cfg);
 for(unsigned i=0;i<8;++i){auto q=qualityOf(channel[i]);f.state[i]=q==Valid&&!isfinite(values[i])?Missing:q;if(f.state[i]==Valid)f.value[i]=values[i];}
 f.session=db.session;f.at=clockNow();f.stage=profile.stage;f.plant=p;f.calibrated=Advanced::calibrated();f.dry=Advanced::cfg.dry;f.wet=Advanced::cfg.wet;f.stress=complete&&p==db.active&&millis()-Wellbeing::sampled<=7500?Wellbeing::risk:-1;return f;
}
bool comparable(const Frame& a,const Frame& b,unsigned i){return a.state[i]==Valid&&b.state[i]==Valid&&(i!=2||(a.dry==b.dry&&a.wet==b.wet));}
struct Record {uint8_t version=1,used=0,plant=0,category=0,state=0,priority=1,enabled=0,mode=4,favorite=0,results=0;uint16_t minutes=60;uint32_t session=0;uint64_t at=0;char name[17]{},notes[17]{},objective[17]{};Frame baseline{},current{},previous{};uint32_t hash=0;};
uint32_t checksum(const Record& r){uint32_t h=2166136261u;auto b=reinterpret_cast<const uint8_t*>(&r);for(unsigned i=0;i<offsetof(Record,hash);++i)h=(h^b[i])*16777619u;return h;}
bool valid(const Record& r){if(r.version!=1||r.used>1||r.plant>=profiles||r.category>=9||r.state>=5||r.priority>=4||r.enabled>1||r.mode>=5||r.favorite>1||r.results>2||!r.minutes||r.minutes>10080||r.name[16]||r.notes[16]||r.objective[16]||r.hash!=checksum(r))return false;for(auto f:{&r.baseline,&r.current,&r.previous}){if(f->plant>=profiles||f->stage>=4||f->calibrated>1||f->stress< -1||f->stress>4)return false;for(unsigned i=0;i<8;++i)if(f->state[i]>Missing||!isfinite(f->value[i]))return false;}return true;}
struct TaskIndex {uint64_t at;uint32_t session;uint16_t minutes;uint8_t state,enabled,mode,used,priority;};
TaskIndex index[cap]{};bool notified[cap]{};uint64_t lastTone=0;int pending=-1;
void indexTask(unsigned i,const Record& r){index[i]={r.at,r.session,r.minutes,r.state,r.enabled,r.mode,r.used,r.priority};notified[i]=false;}
int compareSlot=-1;int section=0,view=-1,slotNo=0,field=0,detailPage=0,confirm=0,editingText=-1;bool editing=false,loaded=false,available=false;Record record{},draftRecord{};TextEditor keyboard;const char* message="";
unsigned kind(){return view==2?1:view==5?2:0;}
void key(char (&s)[12],unsigned k,unsigned i){snprintf(s,sizeof s,"pm1_%u_%u",k,i);}
bool load(unsigned k,unsigned i,Record& r){char s[12];key(s,k,i);r={};if(!nvs)return false;if(!prefs.isKey(s))return true;return loadConfig(s,r)&&valid(r);}
bool persist(Record r){char s[12];key(s,kind(),slotNo);for(auto f:{&r.baseline,&r.current,&r.previous})memset(f->reserved,0,sizeof f->reserved);r.hash=checksum(r);Record check;if(!available||!valid(r)){message="STORAGE ERROR";return false;}if(record.hash!=r.hash&&(!saveConfig(s,r)||!loadConfig(s,check)||!valid(check)||check.hash!=r.hash)){message="WRITE ERROR";return false;}record=r;if(kind()==0)indexTask(slotNo,r);message="SAVED";return true;}
void select(){available=load(kind(),slotNo,record);message=available?"":"STORAGE ERROR";detailPage=0;}
void init(){for(unsigned i=0;i<cap;++i){Record r;if(load(0,i,r))indexTask(i,r);}loaded=true;}
bool elapsedDue(const TaskIndex& t,uint64_t now){return t.used&&t.state<4&&(t.state!=2||t.mode<=2)&&t.session==db.session&&now>=t.at&&due(now-t.at,t.minutes)&&t.mode<=2;}
void tick(){if(!loaded)return;pending=-1;auto now=clockNow();for(unsigned i=0;i<cap;++i){auto& t=index[i];if(!elapsedDue(t,now))continue;if(pending<0||t.priority>index[pending].priority)pending=i;}
 if(pending>=0&&index[pending].enabled&&!notified[pending]&&now-lastTone>=minute){notified[pending]=true;lastTone=now;Buzzer::notify(millis(),160);}}
int plantPick(){return db.active;}
void open(int s){section=s;compareSlot=-1;view=-1;slotNo=field=detailPage=confirm=0;editing=false;editingText=-1;screen=16;}
int item(){return section==0?slotNo:section==1?4+slotNo:6;}
void beginEdit(){draftRecord=record;if(!record.used){draftRecord={};draftRecord.used=1;draftRecord.plant=plantPick();draftRecord.session=db.session;draftRecord.at=clockNow();snprintf(draftRecord.name,17,"%s",view==2?"Experiment":view==5?"Snapshot":"Care task");if(view==5)draftRecord.baseline=capture(draftRecord.plant);}field=0;editing=true;}
char* textField(){return editingText==0?draftRecord.name:editingText==1?draftRecord.notes:draftRecord.objective;}
extern uint8_t checklist[3];
void input(int b){int d=b==0||b==4?-1:1;
 if(editingText>=0){int r=keyboard.button(b,false);if(r>0)snprintf(textField(),17,"%.16s",keyboard.text);if(r)editingText=-1;return;}
 if(confirm){if(b==2){Record blank;persist(blank);}if(b==2||b==3)confirm=0;return;}
 if(editing){unsigned n=view==5?5:view==2?6:10;if(b==3){editing=false;return;}if(b<2){field=(field+n+d)%n;return;}
  if(b==2){if(field<=2){editingText=field;keyboard.start();snprintf(keyboard.text,sizeof keyboard.text,"%s",textField());keyboard.pos=keyboard.len=strlen(keyboard.text);}else if(field==int(n)-1){auto& t=draftRecord;if(kind()==0){if(t.mode<2)t.minutes=t.mode==0?1440:10080;t.session=db.session;t.at=clockNow();}if(view==2&&t.state==1&&(!record.used||!record.baseline.session))t.baseline=capture(t.plant);if(persist(t))editing=false;}return;}
  auto& t=draftRecord;if(field==3){if(view==5)t.favorite=!t.favorite;else if(view==2&&t.baseline.session){}else t.plant=(t.plant+profiles+d)%profiles;}
  if(field==4){if(view==2)t.state=(t.state+5+d)%5;else t.category=(t.category+9+d)%9;}
  if(kind()==0){if(field==5)t.priority=(t.priority+4+d)%4;if(field==6)t.mode=(t.mode+5+d)%5;if(field==7)t.minutes=constrain(int(t.minutes)+d,1,10080);if(field==8)t.enabled=!t.enabled;}return;
 }
 if(b==3){if(view<0)screen=-3;else{view=-1;slotNo=0;}return;}
 if(view<0){int n=section==0?4:section==1?2:1;if(b<2)slotNo=(slotNo+n+d)%n;if(b==2){view=item();slotNo=detailPage=0;if(view==0||view==2||view==3||view==5)select();}return;}
 if(view==1||view==4||view==6){int n=view==6?36:view==1?profiles*5:3;if(b<2)detailPage=(detailPage+n+d)%n;if(view==6&&b==2&&detailPage%12>=5&&detailPage%12<11)checklist[detailPage/12]^=1u<<(detailPage%12-5);return;}
 if(b<2){slotNo=(slotNo+cap+d)%cap;select();return;}if(b==4){if(record.used)detailPage=(detailPage+1)%(view==5?18:view==2?14:7);return;}
 if(b==2&&available){if(record.used&&detailPage==(view==5?17:view==2?13:6)){confirm=1;return;}beginEdit();return;}
 if(b==5&&record.used){if(view==5){compareSlot=compareSlot==slotNo?-1:slotNo;return;}auto r=record;if(kind()==0){r.session=db.session;r.at=clockNow();r.state=detailPage==2?3:detailPage==3?1:detailPage==4?4:detailPage==5?0:2;if(r.state==3){r.minutes=15;r.mode=2;}persist(r);}else if(view==2&&r.state==1&&r.baseline.session){r.previous=r.current;r.current=capture(r.plant);if(r.results<2)++r.results;persist(r);}}
}
uint8_t checklist[3]{};
constexpr uint8_t toggleCheck(uint8_t mask,unsigned i){return mask^(1u<<i);}
static_assert(toggleCheck(0,2)==4&&toggleCheck(4,2)==0,"checklist toggle");
void draw(){const char* footer="1/2 SEL 3 OK L/R Back";
 if(view<0){drawStatusBar(section==0?"PLANT MANAGEMENT":section==1?"DATA INTELLIGENCE":"SENSOR SUPPORT","");drawMenuList(slotNo,section==0?4:section==1?2:1,[](int i){return names[i+(section==0?0:section==1?4:6)];});drawMenuFooter(footer);return;}
 drawStatusBar(names[view],"");
 if(editingText>=0){line(15,keyboard.text);char s[20];snprintf(s,sizeof s,"Key [%c]",keyboard.chars()[keyboard.selected]);line(27,s);line(40,"CTRL: S save C cancel");footer="1/2 KEY 3 ADD L/R GRP";}
 else if(confirm){line(19,"Delete this record?");footer="3 DELETE L/R Back";}
 else if(editing){auto& r=draftRecord;const char* priorities[]={"LOW","NORMAL","HIGH","URGENT"};line(14,field==0?"Name":field==1?"Notes":field==2?(view==2?"Objective":view==5?"Category label":"Description / date"):field==3?(view==5?"Favorite":"Plant profile"):field==4?(view==5?"Save":view==2?"Experiment status":"Task category"):field==5?(view==2?"Save":"Priority"):field==6?"Schedule type":field==7?"Interval":field==8?"Reminder":"Save");
 if(field<=2)line(28,field==0?r.name:field==1?r.notes:r.objective);else if(field==3)line(28,view==5?(r.favorite?"YES":"NO"):db.plant[r.plant].name);else if(field==4&&view!=5)line(28,view==2?expStates[r.state]:categories[r.category]);else if(field==5&&kind()==0)line(28,priorities[r.priority]);else if(field==6)line(28,modes[r.mode]);else if(field==7)val(28,"Interval",r.minutes,"min");else if(field==8)line(28,r.enabled?"ON":"OFF");line(43,message);footer="1/2 FLD 3 OK L/R +/-";
 }else if(view==1){struct Match{int id;double score;};Match ranks[profiles];double parts[profiles][4];float x[5];live(x);bool complete=true;for(int j=0;j<4;++j)complete&=isfinite(x[j]);for(int i=0;i<profiles;++i){auto& p=db.plant[i];for(int j=0;j<4;++j){auto r=p.target[p.stage][j];parts[i][j]=isfinite(x[j])?Wellbeing::component(x[j],r.lo,r.goal,r.hi):NAN;}ranks[i]={i,complete?Wellbeing::combine(parts[i],Wellbeing::cfg):0};}std::sort(ranks,ranks+profiles,[](Match a,Match b){return a.score==b.score?a.id<b.id:a.score>b.score;});unsigned pg=detailPage%(profiles*5),k=pg%profiles;int p=ranks[k].id;line(13,db.plant[p].name);line(24,stages[db.plant[p].stage]);if(!complete){line(37,"INSUFFICIENT DATA");}else if(pg<profiles){val(35,k==0?"Best":k==1?"Second":k==2?"Third":"Score",ranks[k].score,"/100");line(46,ranks[k].score>=90?"EXCELLENT MATCH":ranks[k].score>=75?"GOOD MATCH":ranks[k].score>=60?"MODERATE MATCH":"LOW MATCH");}else{unsigned j=(pg/profiles-1)%4;val(37,labels[j],parts[p][j],"/100");}}
 else if(view==4){unsigned i=detailPage%3;auto& s=SensorHealth::sensors[i];auto q=qualityOf(i);line(13,SensorHealth::names[i]);line(24,qualities[q]);if(q!=Valid)line(35,SensorHealth::fault(s.error));else{auto& st=Intelligence::stats[i==0?0:i==1?2:3];double points=65+20*std::min(1.,s.successes/6.)+(st.n>=6&&!st.changing?15:0);val(35,"Quality",points,"/100");}line(46,"Not absolute accuracy");}
 else if(view==6){const char* sensors[]={"BMP280","AHT20","SOIL SENSOR"};const char* guide[][5]={{"Air pressure, hPa","Keep dry, away from heat","Power off; check I2C","Check live pressure","Allow ambient airflow"},{"Air temperature and RH","Ventilate, away from heat","Keep dry; check I2C","Check live temp and RH","Avoid condensation"},{"Relative soil reading","Insert probe, not PCB","Keep position stable","Dry/wet: Calibration","Clean with power off"}};const char* checks[]={"Hardware connected","Wiring checked","Sensor detected","Reading valid","Calibration complete","Installation complete"};int s=(detailPage/12)%3,p=detailPage%12;line(13,sensors[s]);if(p<5)line(26,guide[s][p]);else if(p<11){line(26,checks[p-5]);line(39,checklist[s]&(1<<(p-5))?"CHECKED (manual)":"NOT CHECKED");}else line(26,qualities[qualityOf(s==0?1:s==1?0:2)]);footer="1/2 PG 3 CHECK L/R Back";}
 else{char buf[22];snprintf(buf,sizeof buf,"Slot %d/%u",slotNo+1,cap);line(13,buf);auto& r=record;line(24,!available?"STORAGE ERROR":r.used?r.name:"EMPTY - 3 CREATE");footer="1/2 SLOT 3 EDIT 5 PG";
 if(r.used){if(view==5||view==2){auto& a=r.baseline;Frame b=view==5?capture(r.plant):r.current;if(view==5&&compareSlot>=0&&compareSlot!=slotNo){Record other;if(load(2,compareSlot,other)&&other.used)b=other.baseline;else b={};}unsigned j=(detailPage-1u)%8;
 if(detailPage==0){line(35,db.plant[r.plant].name);line(46,view==2?expStates[r.state]:compareSlot<0?"6 PIN FOR COMPARE":compareSlot==slotNo?"PINNED - PICK SLOT":"VS PINNED SNAPSHOT");}
 else if(detailPage==(view==5?17:13)){line(39,"3 DELETE RECORD");}
 else if(detailPage<=8){val(35,labels[j],a.state[j]==Valid&&a.session?a.value[j]:NAN,unit[j]);if(a.session&&b.session&&comparable(a,b,j))val(46,"Delta",difference(b.value[j],a.value[j]),unit[j]);else line(46,a.session&&a.state[j]!=Valid?qualities[a.state[j]]:"NO VALID COMPARISON");}
 else if(detailPage==9){line(35,r.notes);line(46,r.objective);}else if(detailPage==10){val(35,"Session",a.session);val(46,"Uptime",a.at/1000000.,"s");}else if(detailPage==11){line(35,a.session&&a.session!=db.session?"DATA GAP / RESTART":"SESSION BASED");val(46,"Stress",a.stress>=0?a.stress:NAN);}else if(view==2){unsigned obs=0,w=0;for(unsigned i=0;i<db.used;++i)if(db.log[i].plant==r.plant&&db.log[i].session==a.session&&db.log[i].seconds>=a.at/1000000&&db.log[i].category!=12)++obs;for(unsigned i=0;i<Intelligence::waterCount;++i){const auto* e=Intelligence::water(i);w+=e&&e->id.plant==r.plant&&e->id.session==a.session&&e->at>=a.at/1000;}val(35,"Observations",obs);val(46,"Water records",w);}else {unsigned count=0;for(unsigned i=0;i<cap;++i){char keyName[12];key(keyName,2,i);count+=prefs.isKey(keyName);}val(35,"Slot limit",cap);val(46,"Blob bytes",count*sizeof(Record));}}
 else {auto t=index[slotNo];auto now=clockNow();bool ready=elapsedDue(t,now);if(detailPage==0){line(35,categories[r.category]);line(46,r.session!=db.session?"6 RESYNC / DATA GAP":ready?"DUE - 6 COMPLETE":taskStates[r.state]);}else if(detailPage==1){line(35,r.notes);line(46,"6 COMPLETE");}else if(detailPage<=6){const char* actions[]={"6 POSTPONE 15 MIN","6 START TASK","6 CANCEL TASK","6 RESYNC INTERVAL","3 DELETE TASK"};line(35,actions[detailPage-2]);if(detailPage==5)val(46,"Interval",r.minutes,"min");}footer="3 EDIT 5 PG 6 ACTION";}}
 else if(view==0||view==3){float x[5];live(x);line(36,water(x[2],profile().target[profile().stage][2]));}
 if(*message&&detailPage==0)line(46,message);
 }drawMenuFooter(footer);
}
}
