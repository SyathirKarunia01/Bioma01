#pragma once
#include "text_editor.h"
namespace Wellbeing {extern bool editing;void draw(bool,int);void input(int);}
namespace Management {void input(int);void draw();}
namespace Intelligence {void input(int,int);void draw(int);extern int detail;}
namespace PlantEngine {
constexpr unsigned capacity=289, period=300000;
constexpr int profiles=7, journalCap=16;
const char* const stages[]={"SEEDLING","VEGETATIVE","FLOWERING","FRUITING"};
const char* const params[]={"Temperature","Humidity","Soil","VPD","Pressure"};
const char* const units[]={"C","%RH","% rel","kPa","hPa"};
const char* const categories[]={"YELLOW LEAVES","WILTING","NEW LEAF","SLOW GROWTH","ROOT CONDITION","FLOWERING","FRUITING","WATERING","FERTILIZING","PRUNING","SOIL CONDITION","GENERAL","STAGE CHANGE"};
const char* const states[]={"NORMAL","NEED ATTENTION","IMPROVING","WORSENING","COMPLETED"};
struct Range {float lo,goal,hi;};
struct Profile {char name[17]; uint8_t stage,kind; Range target[4][4]; uint8_t reserved[11]; uint16_t exposureMinutes;};
struct Entry {uint32_t session,seconds; uint8_t plant,category,state; uint8_t reserved[11]; char text[17];};
struct Store {uint32_t version=1,session=0;uint8_t active=0,used=0;Profile plant[profiles]{};Entry log[journalCap]{};uint32_t hash=0;} db;
bool ready=false;const char* notice="";
uint32_t checksum(const Store& s){uint32_t h=2166136261u;auto b=reinterpret_cast<const uint8_t*>(&s);for(size_t i=0;i<offsetof(Store,hash);++i)h=(h^b[i])*16777619u;return h;}
Profile example(int i){Profile p{};const int map[]={0,1,2,4,3,4,4};int k=map[i];p.kind=k;p.exposureMinutes=60;snprintf(p.name,sizeof p.name,"%s",i<5?PlantIntel::names[k]:"Custom Plant");auto& x=PlantIntel::defaults[k].x;for(int st=0;st<4;++st)for(int j=0;j<4;++j){float a=x[2*j],b=x[2*j+1];p.target[st][j]={a,a+(b-a)*(st==0&&j==1?.65f:st>=2&&j==3?.65f:.5f),b};}return p;}
constexpr int side(double x,Range r){return x<r.lo?-1:x>r.hi?1:0;}
constexpr double estimate(double x,double target,double slope){return slope<0&&x>target?(x-target)/-slope:-1;}
constexpr uint32_t duration(uint32_t delta,bool a,bool b){return a&&b&&delta<=period+5000?delta:0;}
static_assert(side(19,{20,24,28})==-1&&side(28,{20,24,28})==0&&side(29,{20,24,28})==1,"stage thresholds");
static_assert(estimate(50,30,-4)==5&&estimate(50,30,4)==-1&&duration(period,true,true)==period&&duration(period,true,false)==0,"duration / watering");
bool valid(const Store& d){if(d.version!=1||d.active>=profiles||d.used>journalCap)return false;for(auto& p:d.plant){if(p.stage>=4||p.kind>=5||!p.exposureMinutes||p.name[16])return false;for(auto& t:p.target)for(int j=0;j<4;++j){auto r=t[j];if(!(r.lo>=(j==0?-40:0)&&r.hi<=(j==3?10:100)&&r.lo<r.hi&&r.goal>=r.lo&&r.goal<=r.hi))return false;}}for(int i=0;i<d.used;++i){auto& e=d.log[i];if(e.plant>=profiles||e.category>=13||e.state>=5||e.text[16])return false;}return true;}
bool commit(Store& d){if(!valid(d)){notice="INVALID RANGE";return false;}for(auto& p:d.plant)memset(p.reserved,0,sizeof p.reserved);for(auto& e:d.log)memset(e.reserved,0,sizeof e.reserved);d.hash=checksum(d);if(d.hash==db.hash){notice="UNCHANGED";return true;}static Store read; if(saveConfig("plantEngine1",d)&&loadConfig("plantEngine1",read)&&valid(read)&&read.hash==d.hash&&checksum(read)==read.hash){db=read;notice="SAVED";return true;}notice="STORAGE ERROR";return false;}
void init(){for(int i=0;i<profiles;++i)db.plant[i]=example(i);static Store d; if(nvs&&prefs.isKey("plantEngine1")){if(!loadConfig("plantEngine1",d)||!valid(d)||d.hash!=checksum(d)){notice="INTEGRITY ERROR";return;}db=d;}d=db;++d.session;ready=commit(d);}
struct Point {uint32_t at;float x[5];int8_t exposure[4];uint8_t plant;};
Point ring[capacity]{};unsigned head=0,count=0;uint32_t sampled=0;int dry=0,wet=0;uint8_t samplePlant=255,sampleStage=255;bool boundary=true;
const Point& get(unsigned age){return ring[(head+capacity-1-age)%capacity];}
const Profile& profile(){return db.plant[db.active];}
void live(float (&x)[5]){x[0]=Advanced::reading(0);x[1]=Advanced::reading(1);x[2]=Advanced::calibrated()?Advanced::reading(3):NAN;x[3]=PlantIntel::vapor(x[0],x[1]).vpd;x[4]=Advanced::reading(2);}
struct Quality {uint32_t ok=0,bad=0,transport=0,rejected=0,since=0,outage=0;unsigned streak=0,previous=0;bool failing=false;};Quality quality[3];
void record(unsigned i,uint32_t now,int code){if(i>=3)return;auto& q=quality[i];if(code){++q.bad;if(code<16||code==SensorHealth::ShortRead)++q.transport;else ++q.rejected;if(!q.failing){q.since=now;q.failing=true;}++q.streak;}else{++q.ok;if(q.failing){q.outage+=now-q.since;q.previous=q.streak;q.failing=false;}q.streak=0;}}
void tick(uint32_t now){if(now-sampled<period)return;sampled=now;
 if(dry!=Advanced::cfg.dry||wet!=Advanced::cfg.wet){for(unsigned i=0;i<count;++i){auto& p=ring[(head+capacity-1-i)%capacity];p.x[2]=NAN;p.exposure[2]=2;}dry=Advanced::cfg.dry;wet=Advanced::cfg.wet;boundary=true;}
 Point p{};p.at=now;p.plant=db.active;live(p.x);auto& a=profile();const bool same=!boundary&&samplePlant==db.active&&sampleStage==a.stage&&count&&now-get(0).at<=period+5000;
 for(int j=0;j<4;++j){int k=isfinite(p.x[j])?side(p.x[j],a.target[a.stage][j]):2;p.exposure[j]=same&&isfinite(get(0).x[j])&&k==side(get(0).x[j],a.target[a.stage][j])?k:2;}
 samplePlant=db.active;sampleStage=a.stage;boundary=false;ring[head]=p;head=(head+1)%capacity;if(count<capacity)++count;
}
struct Fit {unsigned n=0;double mx=0,my=0,xx=0,yy=0,xy=0;constexpr void add(double x,double y){++n;double dx=x-mx,dy=y-my;mx+=dx/n;my+=dy/n;xx+=dx*(x-mx);yy+=dy*(y-my);xy+=dx*(y-my);}constexpr double slope()const{return n>=6&&xx>0?xy/xx:0;}constexpr double r2()const{return xx>0&&yy>0?xy*xy/xx/yy:-1;}double r()const{return n>=6&&r2()>=0?copysign(sqrt(constrain(r2(),0.,1.)),xy):NAN;}};
constexpr Fit testFit(){Fit f;for(int i=0;i<6;++i)f.add(i,10-2*i);return f;}
static_assert(testFit().slope()==-2&&testFit().r2()==1,"regression and Pearson squared");
Fit fit(int a,int b,uint32_t window){Fit f;if(!count)return f;auto now=get(0).at;for(unsigned i=0;i<count;++i){auto& p=get(i);uint32_t dt=now-p.at;if(dt>window)break;double x=a<0?-double(dt)/3600000.:p.x[a],y=p.x[b];if(isfinite(x)&&isfinite(y))f.add(x,y);}return f;}
struct Exposure {uint32_t total=0,current=0,longest=0,gap=0,valid=0;unsigned events=0;};
Exposure exposure(int param,int sign,uint32_t window){Exposure e;uint32_t run=0;bool newest=true;if(!count)return e;for(unsigned i=0;i+1<count;++i){auto& p=get(i);uint32_t age=get(0).at-p.at;if(age>=window)break;auto dt=min(p.at-get(i+1).at,window-age);if(p.plant==db.active&&p.exposure[param]!=2)e.valid+=dt;if(p.plant==db.active&&p.exposure[param]==sign){if(!run)++e.events;run+=dt;e.total+=dt;e.longest=max(e.longest,run);if(newest)e.current=run;}else{if(p.plant!=db.active||p.exposure[param]==2)e.gap+=dt;run=0;newest=false;}}return e;}
int screen=-3,row=0,detail=0,windowIndex=0,phase=0,part=0,edit=0,slot=0,confirmation=0;bool sensorMenu=false;
Store draft;Entry entry{};TextEditor keys;
const char* const menus[]={"Growth Stage Manager","Exposure Tracker","Observation Journal","Watering Planner","Intelligence Report","Sensor Confidence","Correlation Analysis","Pattern Recognition","Plant Stress Warning","Plant Comfort Index","Watering Response","Plant Progress Tracker","Plant Risk History","Sensor Drift Monitor","Adaptive Sampling","Sensor Cross-Validation"};
int menuIndex(int i){return sensorMenu?(i<3?i+5:i+10):(i<5?i:i+3);}
const uint32_t windows[]={86400000,3600000,21600000,43200000,86400000};
const char* const windowNames[]={"SESSION / RETAINED","LAST 1 HOUR","LAST 6 HOURS","LAST 12 HOURS","LAST 24 HOURS"};
const int pairs[][2]={{0,1},{0,3},{1,3},{2,0},{2,1},{4,0}};
void open(bool sensors){sensorMenu=sensors;screen=-1;row=detail=edit=confirmation=0;notice=ready?"":"STORAGE UNAVAILABLE";}
bool saveDraft(){if(!ready){notice="STORAGE UNAVAILABLE";return false;}if(!commit(draft))return false;return true;}
void append(Entry& e,int index){draft=db;if(index>=draft.used){if(draft.used==journalCap){notice="JOURNAL FULL";return;}index=draft.used++;}draft.log[index]=e;if(saveDraft())edit=0;}
void textEdit(const char* text,int mode){keys.start();keys.len=keys.pos=strlen(text);memcpy(keys.text,text,keys.len+1);edit=mode;}
void input(int b){int d=b==0||b==4?-1:1;
 if(edit==2||edit==4){int r=keys.button(b,false);if(r<0)edit=edit==2?0:3;if(r>0){if(edit==2){snprintf(draft.plant[draft.active].name,17,"%.16s",keys.text);if(saveDraft())edit=0;}else{snprintf(entry.text,17,"%.16s",keys.text);edit=3;}}return;}
 if(confirmation){if(b==2){draft=db;if(confirmation==1){for(int i=row;i+1<draft.used;++i)draft.log[i]=draft.log[i+1];--draft.used;if(saveDraft())row=0;}else{draft.plant[db.active]=example(db.active);if(saveDraft())boundary=true;}}if(b==2||b==3)confirmation=0;return;}
 if(edit==1){auto& p=draft.plant[draft.active];if(b==3)edit=0;else if(b<2)part=(part+14+d)%14;else if(b>=4){if(part==12)p.exposureMinutes=constrain(int(p.exposureMinutes)+5*d,5,1440);else if(part==13)p.kind=(p.kind+5+d)%5;else{auto& r=p.target[phase][part/3];float* v=part%3==0?&r.lo:part%3==1?&r.goal:&r.hi;*v+=d*(part>=9?.1f:1.f);}}else if(saveDraft()){edit=0;boundary=true;}return;}
 if(edit==3){if(b==3){edit=0;return;}if(b<2){part=(part+5+d)%5;return;}if(b>=4){if(part==0)entry.category=(entry.category+12+d)%12;if(part==1)entry.state=(entry.state+5+d)%5;if(part==2){entry.plant=(entry.plant+profiles+d)%profiles;}return;}if(part==3)textEdit(entry.text,4);if(part==4)append(entry,slot);return;}
 if(screen==16){Management::input(b);return;}
 if(screen>=10){Intelligence::input(screen,b);return;}
 if(screen>=8&&(Wellbeing::editing||b!=3)){if(!Wellbeing::editing&&b<2)row=(row+(b?1:4))%5;else Wellbeing::input(b);return;}
 if(b==3){if(screen<0)screen=-3;else{screen=-1;row=0;}return;}
 if(screen<0){int n=sensorMenu?6:10;if(b<2)row=(row+n+d)%n;if(b==2){screen=menuIndex(row);Intelligence::detail=0;row=detail=0;phase=profile().stage;}return;}
 if(screen==0){if(b<2){row=(row+6+d)%6;return;}if(b>=4){phase=(phase+4+d)%4;return;}
 draft=db;auto& p=draft.plant[draft.active];switch(row){case 0:draft.active=(draft.active+1)%profiles;if(saveDraft()){phase=profile().stage;boundary=true;}break;case 1:if(p.stage!=phase){if(draft.used==journalCap){notice="EVENT LOG FULL";break;}auto& e=draft.log[draft.used++];e={db.session,millis()/1000,db.active,12,0,{},{}};snprintf(e.text,17,"%s",stages[phase]);p.stage=phase;if(saveDraft())boundary=true;}break;case 2:part=0;edit=1;break;case 3:textEdit(p.name,2);break;case 4:{int dest=db.active==5?6:5;if(strcmp(db.plant[dest].name,"Custom Plant")){notice="RESET COPY SLOT FIRST";break;}bool used=false;for(int i=0;i<db.used;++i)used|=db.log[i].plant==dest;if(used){notice="COPY SLOT HAS LOGS";break;}draft.plant[dest]=p;draft.active=dest;if(saveDraft())boundary=true;break;}case 5:confirmation=2;break;}return;}
 if(screen==2){if(b<2)row=(row+db.used+1+d)%(db.used+1);if(b==2){slot=row;if(row==db.used){uint8_t id=db.active;entry={db.session,millis()/1000,id,11,0,{},{}};}else{entry=db.log[row];if(entry.category==12){notice="STAGE EVENT READ ONLY";return;}}part=0;edit=3;}if(b==4&&row<db.used)confirmation=1;if(b==5){for(int i=0;i<db.used;++i){const auto& a=db.log[i];Serial.printf("PLANT,%lu,%lu,%u,%s,%s,%s\n",(unsigned long)a.session,(unsigned long)a.seconds,a.plant+1,categories[a.category],states[a.state],a.text);}}return;}
 const int pages[]={1,8,1,3,5,3,6,5};if(b<2)row=(row+pages[screen]+d)%pages[screen];if(b==2)detail=(detail+1)%4;if(b>=4)windowIndex=(windowIndex+5+d)%5;
}
constexpr double score(double success,double coverage,double freshness,double stability){return 100*(.45*success+.2*coverage+.2*freshness+.15*stability);}
constexpr int direction(double slope,double dead){return slope>dead?1:slope< -dead?-1:0;}
static_assert(score(1,1,1,1)>99.99&&score(0,0,0,0)==0&&direction(-2,1)==-1&&direction(.2,1)==0,"confidence and pattern");
const double noise[]={.4,2,3,.1,.35};
const char* pattern(int j,Fit f){if(f.n<6)return "INSUFFICIENT DATA";int flips=0,prev=0;double ema=NAN;bool jump=false;for(unsigned i=count;i>0;--i){auto& p=get(i-1);if(get(0).at-p.at>windows[windowIndex])continue;double v=p.x[j];if(!isfinite(v)){ema=NAN;prev=0;continue;}if(isfinite(ema)){int s=direction(v-ema,noise[j]);if(prev&&s&&s!=prev)++flips;if(s)prev=s;jump|=fabs(v-ema)>6*noise[j];ema+=.3*(v-ema);}else ema=v;}if(flips>=4)return "FLUCTUATING";if(f.r2()>.55&&direction(f.slope(),noise[j]))return f.slope()>0?"INCREASING":"DECREASING";return jump?"SUDDEN CHANGE":sqrt(max(0.,f.yy/f.n))>noise[j]?"VARIABLE":"STABLE";}
const int sensorParam[]={0,4,2};
const char* water(double s,Range r){return !isfinite(s)?"INSUFFICIENT DATA":s>r.hi?"SOIL TOO WET":s<r.lo?"CHECK WATERING":s<r.goal?"MONITOR SOIL":"SOIL SUFFICIENT";}
void val(int y,const char* label,double x,const char* unit=""){PlantIntel::value(y,label,x,unit);}
void line(int y,const char* s){textAt(2,y,s);}
void draw(){
 if(screen==16){Management::draw();return;}
 if(screen>=8&&screen<10){Wellbeing::draw(screen==9,row);return;}
 if(screen<0){drawStatusBar(sensorMenu?"SENSOR INTELLIGENCE":"PLANT INTELLIGENCE","");drawMenuList(row,sensorMenu?6:10,[](int i){return menus[menuIndex(i)];});NavHint::menu();return;}
 if(screen>=10){Intelligence::draw(screen);return;}
 char pos[8];snprintf(pos,sizeof pos,"%d",row+1);drawStatusBar(menus[screen],pos);float x[5];live(x);auto& p=profile();auto& target=p.target[p.stage];uint32_t w=windows[windowIndex];const char* footer="1/2 PAGE 3 DETAIL";
 if(edit==2||edit==4){line(15,keys.text);char s[20];snprintf(s,sizeof s,"Key [%c] pos %d",keys.chars()[keys.selected],keys.pos+1);line(28,s);line(40,"CTRL: S save C cancel");footer="1/2 KEY 3 ADD L/R GRP";}
 else if(confirmation){line(18,confirmation==1?"Delete this entry?":"Reset profile only?");footer="3 CONFIRM L/R Back";}
 else if(edit==1){auto& a=draft.plant[draft.active];line(15,stages[phase]);if(part<12){line(26,params[part/3]);auto r=a.target[phase][part/3];val(38,part%3==0?"Min":part%3==1?"Goal":"Max",part%3==0?r.lo:part%3==1?r.goal:r.hi,units[part/3]);}else if(part==12)val(33,"Exposure",a.exposureMinutes,"min");else line(33,PlantIntel::names[a.kind]);line(47,notice);footer="1/2 FIELD L/R +/- 3 S";}
 else if(edit==3){const char* labels[]={"Category","Status","Plant","Edit note","Save entry"};line(15,labels[part]);line(27,part==0?categories[entry.category]:part==1?states[entry.state]:part==2?db.plant[entry.plant].name:part==3?entry.text:notice);footer="1/2 FIELD L/R +/- 3 OK";}
 else if(screen==0){const char* choices[]={"Next profile","Apply chosen stage","Edit phase targets","Rename plant","Copy to custom slot","Reset profile"};line(13,p.name);line(23,choices[row]);line(33,stages[phase]);line(43,*notice?notice:phase==p.stage?"Active / reference":"Preview only");footer="1/2 ACT L/R STG 3 OK";}
 else if(screen==1){int j=row/2,sign=row%2?1:-1;auto a=exposure(j,sign,w);line(13,params[j]);line(23,detail?windowNames[windowIndex]:sign>0?"Above target":"Below target");if(count<2||(windowIndex&&get(0).at-get(count-1).at<w)){line(36,"INSUFFICIENT HISTORY");}else if(detail==1){val(34,"Current",a.current/60000.,"min");val(44,"Longest",a.longest/60000.,"min");}else if(detail==2){val(34,"Events",a.events);val(44,"Gap",a.gap/60000.,"min");}else{val(34,"Total",a.total/60000.,"min");line(44,!a.valid?"INSUFFICIENT DATA":a.total>=p.exposureMinutes*60000UL?"PROLONGED EXPOSURE":a.total>=p.exposureMinutes*30000UL?"HIGH EXPOSURE":a.total>=p.exposureMinutes*15000UL?"MODERATE EXPOSURE":"LOW EXPOSURE");}}
 else if(screen==2){if(row==db.used){line(14,"New observation");line(26,p.name);val(39,"Used",db.used,"/16");}else{const auto& e=db.log[row];line(13,categories[e.category]);line(23,e.text);val(33,"Session",e.session);val(43,"Uptime",e.seconds,"s");}footer="3 EDIT 5 DEL 6 EXPORT";}
 else if(screen==3){auto f=fit(-1,2,3600000);double rate=f.n>=6?f.slope():NAN;double eta=f.r2()>=.65&&rate<-.25?estimate(x[2],target[2].lo,rate):-1;if(row==0){line(14,water(x[2],target[2]));val(26,"Soil",x[2],"% rel");val(38,"Check in",eta>=0&&eta<=48?eta:NAN,"h");}else if(row==1){val(15,"Slope",rate,"pp/h");val(26,"R2",f.n>=6&&f.r2()>=0?f.r2():NAN);val(37,"Samples",f.n);}else{line(14,"Log watering manually");for(int i=db.used-1;i>=0;--i)if(db.log[i].category==7&&db.log[i].plant==db.active){val(27,"Session",db.log[i].session);val(39,"Uptime",db.log[i].seconds,"s");break;}}}
 else if(screen==4){line(13,p.name);line(23,stages[p.stage]);if(row==0){int below=0,above=0,k=0;for(int i=0;i<4;++i)if(isfinite(x[i])){++k;int s=side(x[i],target[i]);below+=s<0;above+=s>0;}line(39,k<4?"INSUFFICIENT DATA":below&&above?"NEED ATTENTION":below?"BELOW TARGET":above?"ABOVE TARGET":"OPTIMAL");}else if(row==1){val(34,"Soil",x[2],"% rel");val(44,"Air VPD",x[3],"kPa");}else if(row==2){line(36,water(x[2],target[2]));}else if(row==3){line(36,pattern(2,fit(-1,2,w)));}else val(38,"Journal entries",db.used);}
 else if(screen==5){auto& q=quality[row];int j=sensorParam[row];auto f=fit(-1,j,w);auto& s=SensorHealth::sensors[row];line(13,SensorHealth::names[row]);if(detail==0){double a=q.ok+double(q.bad),coverage=min(1.,f.n/12.);double c=a&&f.n>=6?score(q.ok/a,coverage,s.fresh()?1:0,1/(1+sqrt(max(0.,f.yy/f.n))/noise[j])):NAN;val(25,"Quality",c,"/100");line(38,row==2&&!Advanced::calibrated()?"NOT CALIBRATED":PlantIntel::health(row));}else if(detail==1){val(24,"Good",q.ok);val(34,"Failed",q.bad);val(44,"Consecutive",q.streak);}else if(detail==2){val(24,"Comm errors",q.transport);val(34,"Rejected",q.rejected);val(44,"Outage",(q.outage+(q.failing?millis()-q.since:0))/1000.,"s");}else{val(24,"Mean",f.n?f.my:NAN,units[j]);val(34,"SD",f.n>1?sqrt(max(0.,f.yy/(f.n-1))):NAN,units[j]);val(44,"Slope",f.n>=6?f.slope():NAN,"/h");}}
 else if(screen==6){auto a=pairs[row][0],b=pairs[row][1];auto f=fit(a,b,w);double r=f.r();line(13,params[a]);line(23,params[b]);if(detail==0){val(33,"Pearson r",r);line(44,!isfinite(r)?"INSUFFICIENT DATA":fabs(r)<.15?"NO CLEAR LINEAR LINK":fabs(r)<.35?(r<0?"WEAK NEGATIVE":"WEAK POSITIVE"):fabs(r)<.7?(r<0?"MODERATE NEGATIVE":"MODERATE POSITIVE"):(r<0?"STRONG NEGATIVE":"STRONG POSITIVE"));}else if(detail==1){val(34,"Valid pairs",f.n);val(44,"Span",count?min(w,get(0).at-get(count-1).at)/3600000.:0,"h");}else{val(33,"R2",isfinite(r)?f.r2():NAN);line(44,"Not cause and effect");}}
 else{auto f=fit(-1,row,w);line(13,params[row]);line(24,pattern(row,f));val(35,detail?"Samples":"Slope",detail?f.n:f.n>=6?f.slope():NAN,detail?"":"/h");line(45,windowNames[windowIndex]);}
 drawMenuFooter(footer);
}
}
