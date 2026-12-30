#pragma once
namespace Wellbeing {
constexpr double component(double x,double lo,double goal,double hi){
 const double span=hi-lo;
 if(!(span>0&&goal>=lo&&goal<=hi)||!(x>=lo-span&&x<=hi+span))return 0;
 if(x<lo)return 60*(1-(lo-x)/span);
 if(x>hi)return 60*(1-(x-hi)/span);
 return x==goal?100:x<goal?60+40*(x-lo)/(goal-lo):60+40*(hi-x)/(hi-goal);
}
constexpr int category(double v){return v>=90?4:v>=75?3:v>=60?2:v>=40?1:0;}
constexpr int level(unsigned n,uint32_t age,uint32_t limit,double deviation,bool worsening){return !n?0:age<limit?1:age>=limit*3&&n>=2&&deviation>=.5?4:n>=2||deviation>=.5||worsening?3:2;}
static_assert(component(24,20,24,28)==100&&component(22,20,24,28)==80&&component(20,20,24,28)==60&&component(12,20,24,28)==0&&component(36,20,24,28)==0,"comfort curve");
static_assert(category(90)==4&&category(75)==3&&category(60)==2&&category(40)==1&&category(39)==0,"categories");
static_assert(level(1,0,60000,2,true)==1&&level(2,180000,60000,.6,false)==4,"confirmed exposure");
struct Config {uint8_t version=1,w[4]={25,20,25,30},enabled=0,sensitivity=2,threshold=3,reserved=0;uint16_t minutes=15;uint32_t hash=0;} cfg,draft;
constexpr unsigned weight(const Config& c){return c.w[0]+c.w[1]+c.w[2]+c.w[3];}
constexpr double combine(const double (&x)[4],const Config& c){return weight(c)?(x[0]*c.w[0]+x[1]*c.w[1]+x[2]*c.w[2]+x[3]*c.w[3])/weight(c):-1;}
constexpr double testScores[]={100,50,0,100};
static_assert(combine(testScores,Config{})==65,"weighted score");
uint32_t checksum(const Config& c){uint32_t h=2166136261u;auto b=reinterpret_cast<const uint8_t*>(&c);for(unsigned i=0;i<offsetof(Config,hash);++i)h=(h^b[i])*16777619u;return h;}
bool valid(const Config& c){return c.version==1&&weight(c)==100&&c.w[0]<=100&&c.w[1]<=100&&c.w[2]<=100&&c.w[3]<=100&&c.enabled<=1&&c.sensitivity>=1&&c.sensitivity<=3&&c.threshold>=1&&c.threshold<=4&&c.minutes>=5&&c.minutes<=240&&c.hash==checksum(c);}
void init(){Config c;if(loadConfig("plantHealth1",c)&&valid(c))cfg=c;}
struct Sample {uint32_t at; double total,parts[4]; uint8_t plant,stage;};
Sample ring[48]{};unsigned head=0,count=0;
struct State {int8_t side=0,candidate=0;uint8_t votes=0;uint32_t since=0;};State state[4];
int risk=-1; uint32_t contextAt=0,sampled=0,lastHistory=0;float observed[4]={NAN,NAN,NAN,NAN};double parts[4]={NAN,NAN,NAN,NAN},total=NAN;unsigned complete=0,generation=0;bool pressureOnMemory=false;
const Sample& get(unsigned i){return ring[(head+48-1-i)%48];}
void resetHistory(){count=head=0;lastHistory=0;for(auto& s:state)s={};}
void tick(uint32_t now){
 using namespace PlantEngine;
 static uint8_t plant=255,stage=255;static int dry=0,wet=0;static Range targets[4]{};static unsigned gen=0;
 auto& p=profile();auto& target=p.target[p.stage];
 if(plant!=db.active||stage!=p.stage||memcmp(targets,target,sizeof targets)||dry!=Advanced::cfg.dry||wet!=Advanced::cfg.wet||gen!=generation){resetHistory();contextAt=now;total=NAN;complete=0;risk=-1;for(auto& v:parts)v=NAN;plant=db.active;stage=p.stage;memcpy(targets,target,sizeof targets);dry=Advanced::cfg.dry;wet=Advanced::cfg.wet;gen=generation;}
 const uint32_t dt=now-sampled;if(dt<5000)return;sampled=now;
 if(dt>7500)for(auto& s:state)s={};
 float x[5];live(x);complete=0;unsigned n=0;uint32_t age=0;double deviation=0;bool worsening=false;
 for(int j=0;j<4;++j){auto& s=state[j];auto r=target[j];auto& sensor=SensorHealth::sensors[j==2?2:0];auto& q=quality[j==2?2:0];
  if(!isfinite(x[j])||sensor.successes<3||q.failing){observed[j]=NAN;parts[j]=NAN;s={};continue;}
  observed[j]=x[j];++complete;parts[j]=component(x[j],r.lo,r.goal,r.hi);
  double span=r.hi-r.lo, h=span*(4-cfg.sensitivity)*.01;
  int sign=x[j]<r.lo+(s.side<0?h:-h)?-1:x[j]>r.hi+(s.side>0?-h:h)?1:0;
  if(sign!=s.candidate){s.candidate=sign;s.votes=1;}else if(s.votes<3)++s.votes;
  if(s.votes>=3&&s.side!=sign){s.side=sign;s.since=now;}
  if(s.side){++n;age=max(age,now-s.since);if(!boundary&&samplePlant==db.active&&sampleStage==p.stage&&dt<=7500&&now-contextAt>=period&&PlantEngine::count>1&&now-PlantEngine::sampled<=period+5000)age=max(age,exposure(j,s.side,min(86400000UL,(unsigned long)(PlantEngine::sampled-contextAt))).current);deviation=max(deviation,max(double(r.lo)-x[j],x[j]-double(r.hi))/span);}
 }
 total=complete==4?combine(parts,cfg):NAN;
 worsening=::Wellbeing::count>=3&&isfinite(total)&&get(2).total-total>=10&&get(1).total>get(0).total&&get(0).total>total;
 risk=complete<4?-1:level(n,age,uint32_t(cfg.minutes)*60000,deviation,worsening);
 if(!pressureOnMemory&&isfinite(total)&&(!lastHistory||now-lastHistory>=period)){lastHistory=now;auto& a=::Wellbeing::ring[::Wellbeing::head];a.at=now;a.total=total;memcpy(a.parts,parts,sizeof parts);a.plant=plant;a.stage=stage;::Wellbeing::head=(::Wellbeing::head+1)%48;if(::Wellbeing::count<48)++::Wellbeing::count;}
 auto& alarm=Advanced::alarms[Advanced::plantStressSlot];
 if(!cfg.enabled){alarm={};alarm.suspended=true;alarm.unknown=false;}
 else if(risk<0){alarm.suspended=false;alarm.unknown=true;alarm.votes=0;}
 else Advanced::alert(Advanced::plantStressSlot,Advanced::plantStressType,0,risk>=cfg.threshold,risk,cfg.threshold,now,2);
}
const char* const risks[]={"NORMAL","EARLY WARNING","MODERATE RISK","HIGH STRESS RISK","CRITICAL ENV WARNING"};
const char* const classes[]={"CRITICAL","POOR","MODERATE","GOOD","EXCELLENT"};
int field=0;bool editing=false;const char* note="";
void input(int b){if(b==3){editing=false;return;}if(!editing){if(b==2){draft=cfg;editing=true;field=0;note="";}return;}
 if(b<2){field=(field+(b?1:7))%8;return;}
 if(b==2){draft.hash=checksum(draft);Config check;if(!valid(draft)){note="WEIGHTS MUST SUM 100";return;}if(draft.hash==cfg.hash||(saveConfig("plantHealth1",draft)&&loadConfig("plantHealth1",check)&&valid(check)&&check.hash==draft.hash)){cfg=draft;++generation;editing=false;}else note="STORAGE ERROR";return;}
 int d=b==4?-1:1;note="";if(field<4)draft.w[field]=constrain(int(draft.w[field])+d,0,100);else if(field==4)draft.enabled^=1;else if(field==5)draft.sensitivity=constrain(int(draft.sensitivity)+d,1,3);else if(field==6)draft.threshold=constrain(int(draft.threshold)+d,1,4);else draft.minutes=constrain(int(draft.minutes)+5*d,5,240);
}
void draw(bool comfort,int row){
 using PlantEngine::line;using PlantEngine::val;using PlantEngine::params;
 drawStatusBar(comfort?"PLANT COMFORT":"STRESS WARNING","");
 if(editing){const char* names[]={"Temperature weight","Humidity weight","Soil weight","VPD weight","Sound / Smart Alert","Sensitivity","Risk threshold","Exposure threshold"};line(13,names[field]);unsigned values[]={draft.w[0],draft.w[1],draft.w[2],draft.w[3],draft.enabled,draft.sensitivity,draft.threshold,draft.minutes};val(25,"Set",values[field],field<4?"%":field==7?"min":"");val(36,"Weight sum",weight(draft),"%");line(46,note);drawMenuFooter("1/2 FLD L/R +/- 3 SAVE");return;}
 if(comfort){if(row==0){if(isfinite(total)){char s[16];snprintf(s,sizeof s,"%.1f/100",total);oled.setTextSize(2);textAt(3,14,s);oled.setTextSize(1);line(34,classes[category(total)]);line(45,"Environment only");}else{line(16,complete?"PARTIAL DATA":"INSUFFICIENT DATA");line(31,"No combined score");}}
 else if(row<=2){for(int k=0;k<2;++k){int j=(row-1)*2+k;val(16+k*15,params[j],parts[j],"/100");}line(46,"Missing = no score");}
 else if(row==3){if(count<2)line(20,"INSUFFICIENT HISTORY");else{double lo=100,hi=0,sum=0;for(unsigned i=0;i<count;++i){double v=get(i).total;lo=min(lo,v);hi=max(hi,v);sum+=v;}val(14,"Previous",get(0).total);val(25,"Mean",sum/count);val(36,"Min",lo);val(46,"Max",hi);}}
 else if(count<2)line(20,"INSUFFICIENT HISTORY");else{double d=get(0).total-get(count-1).total;line(12,d>3?"IMPROVING":d< -3?"DECLINING":"STABLE");for(unsigned i=1;i<count;++i)if(get(i-1).at-get(i).at<=PlantEngine::period+10000)oled.drawLine(124-2*(i-1),49-int(get(i-1).total*.25),124-2*i,49-int(get(i).total*.25),1);}}
 else if(!row){line(13,PlantEngine::profile().name);line(24,PlantEngine::stages[PlantEngine::profile().stage]);line(36,risk<0?"INSUFFICIENT DATA":risks[risk]);line(46,"Risk, not diagnosis");}
 else{int j=row-1;auto s=state[j];line(13,params[j]);line(24,!isfinite(parts[j])?"DATA GAP / UNAVAILABLE":s.side<0?"BELOW TARGET":s.side>0?"ABOVE TARGET":"NO CONFIRMED ALERT");if(s.side){val(35,"Confirmed",(millis()-s.since)/60000.,"min");const char* tips[][2]={{"Review cold exposure","Review heat / airflow"},{"Check ambient RH","Review ventilation"},{"Check watering need","Check soil drainage"},{"Review air moisture","Review heat and RH"}};line(46,tips[j][s.side>0]);}}
 drawMenuFooter("1/2 PAGE 3 SET L/R Back");
}
}
