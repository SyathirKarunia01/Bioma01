#pragma once
namespace Wellbeing {extern double total;}
namespace PlantIntel {
static_assert(sizeof(double)==8 && __DBL_MANT_DIG__==53,"binary64 required");
constexpr double soilPercent(double x,double d,double w){return 100*(x-d)/(w-d);}
constexpr double hourly(double delta,double seconds){return delta*3600/seconds;}
static_assert(soilPercent(2550,3400,1700)==50 && hourly(1,1800)==2,"reference cases");
struct Vapor {double svp,avp,vpd,dew,ah;};
Vapor vapor(double t,double h){
 if(!std::isfinite(h)||h<0||h>100)return {NAN,NAN,NAN,NAN,NAN};
 const double sat=Advanced::saturationKPa(t);
 const auto m=deriveAir(true,t,h);
 return {sat,sat*h/100,sat*(1-h/100),m.dew,m.absolute};
}
const char* const names[]={"Tropical","Vegetable","Ornamental","Succulent","General Indoor","Custom"};
struct Profile {float x[10];};
constexpr Profile defaults[]={{{20,30,55,80,35,75,.5,1.3,0,0}},{{18,29,45,75,35,75,.6,1.5,0,0}},{{17,29,45,75,30,70,.5,1.5,0,0}},{{16,32,25,60,10,40,.8,2.5,0,0}},{{18,29,40,70,30,70,.6,1.6,0,0}}};
struct Config {Profile custom=defaults[4];uint8_t active=4,exists=0;uint16_t stable=30,rapid=150;uint32_t hash=0;} cfg;
uint32_t checksum(const Config& c){uint32_t v=2166136261u;auto p=reinterpret_cast<const uint8_t*>(&c);for(unsigned i=0;i<offsetof(Config,hash);++i)v=(v^p[i])*16777619u;return v;}
const char* note="";
bool valid(const Config& c){const auto& x=c.custom.x;return c.active<6&&c.exists<=1&&(c.active<5||c.exists)&&c.stable>=5&&c.rapid>c.stable&&c.rapid<=1000&&
 x[0]>=-40&&x[1]<=85&&x[0]<x[1]&&x[2]>=0&&x[3]<=100&&x[2]<x[3]&&x[4]>=0&&x[5]<=100&&x[4]<x[5]&&x[6]>=0&&x[7]<=10&&x[6]<x[7]&&
 ((x[8]==0&&x[9]==0)||(x[8]>=300&&x[8]<x[9]&&x[9]<=1100));}
void save(Config c){if(!valid(c)){note="INVALID RANGE";return;}c.hash=checksum(c);if(c.hash==cfg.hash){note="UNCHANGED";return;}if(saveConfig("plantIntel1",c)){Config r{};if(loadConfig("plantIntel1",r)&&valid(r)&&r.hash==c.hash&&checksum(r)==r.hash){cfg=r;note="SAVED";return;}}note="STORAGE ERROR";}
constexpr unsigned cap=289; // Five-minute samples, 24 hours plus baseline.
struct Point{uint32_t at;float p;};
Point points[cap]{};unsigned head=0,count=0;
uint32_t window=0,last=0;double sum=0;unsigned samples=0;
void init(){Config c{};if(loadConfig("plantIntel1",c)&&valid(c)&&c.hash==checksum(c))cfg=c;}
Point point(unsigned age){return points[(head+cap-1-age)%cap];}
double change(unsigned minutes){if(count<3)return NAN;auto n=point(0);for(unsigned i=2;i<count;++i){auto p=point(i);uint32_t dt=n.at-p.at;if(dt>=minutes*60000UL)return dt<=minutes*60000UL+330000UL?n.p-p.p:NAN;}return NAN;}
double rate(){if(count<3)return NAN;auto n=point(0);double sx=0,sy=0,sxx=0,sxy=0;unsigned k=0;for(unsigned i=0;i<count;++i){auto p=point(i);auto dt=n.at-p.at;if(dt>3600000)break;double x=-double(dt)/3600000,y=p.p-n.p;sx+=x;sy+=y;sxx+=x*x;sxy+=x*y;++k;}return k>=3&&sxx*k>sx*sx?(k*sxy-sx*sy)/(k*sxx-sx*sx):NAN;}
const char* trend(double r){return !isfinite(r)?"COLLECTING DATA":fabs(r)<cfg.stable*.01?"STABLE":r>0?(r>=cfg.rapid*.01?"RAPIDLY RISING":"RISING"):(-r>=cfg.rapid*.01?"RAPIDLY FALLING":"FALLING");}
const Profile& profile(){return cfg.active==5?cfg.custom:defaults[cfg.active];}
int soilAlert=0,votes=0,lastCandidate=0;uint32_t alertAt=0;
void tick(uint32_t now){
 if(now-window>=300000){window=now;if(samples>=100){points[head]={now,float(sum/samples)};head=(head+1)%cap;if(count<cap)++count;}sum=0;samples=0;}
 if(now-last>=1000){last=now;double p=Advanced::reading(2);if(Weather::valid(2,p)){sum+=p;++samples;}}
 if(now-alertAt>=2000){alertAt=now;auto x=Advanced::reading(3);auto& p=profile().x;int candidate=!isfinite(x)?3:!Advanced::calibrated()?4:x<p[4]?1:x>p[5]?2:0;
 if(candidate!=lastCandidate){lastCandidate=candidate;votes=0;}if(votes<3&&++votes==3&&candidate!=soilAlert){soilAlert=candidate;if(candidate>=1&&candidate<=3)Buzzer::notify(millis(),150);}}
}
int screen=-2,row=0,field=0;bool edit=false,resetSoil=false;Config draft;
const char* const titles[]={"Smart Plant Advisor","Advanced VPD Monitor","Soil Intelligence","Barometric Trend","Plant Profile Manager","Environmental History"};
const char* const fields[]={"Temp min C","Temp max C","RH min %","RH max %","Soil min % rel","Soil max % rel","VPD min kPa","VPD max kPa","Pressure min hPa","Pressure max hPa"};
void open(){screen=-1;row=0;note="";}
void input(int b){int d=b==0||b==4?-1:1;
 if(resetSoil){if(b==3)resetSoil=false;else if(b==2){auto c=Advanced::cfg;c.dry=c.wet=0;note=Advanced::store(c)?"SOIL CAL RESET":"STORAGE ERROR";resetSoil=false;}return;}
 if(b==3){if(edit){edit=false;note="CANCELLED";}else if(screen>=0)screen=-1;else screen=-2;return;}
 if(screen<0){if(b<2)row=(row+6+d)%6;if(b==2){screen=row;row=0;note="";}return;}
 if(screen==2&&b==2){Advanced::open(3);Advanced::view=0;return;}
 if(screen==2&&b==4){resetSoil=true;return;}
 if(screen==4){if(edit){if(b<2)field=(field+10+d)%10;else if(b>=4){float& v=draft.custom.x[field];v=constrain(v+d*(field==6||field==7?.1f:1.f),field<2?-40.f:0.f,field>=8?1100.f:field>=6?10.f:100.f);if(field>=8&&v>0&&v<300)v=d>0?300:0;}else{save(draft);if(!strcmp(note,"SAVED")||!strcmp(note,"UNCHANGED"))edit=false;}return;}
 if(b<2)row=(row+8+d)%8;
 if(b==2){Config c=cfg;if(row<6){if(row==5&&!c.exists){c.custom=profile();c.exists=1;}c.active=row;save(c);}else if(row==6){draft=c;draft.custom=c.exists?c.custom:profile();draft.exists=1;draft.active=5;field=0;edit=true;}else{save(Config{});}}return;}
 if(screen==3&&row==4&&b>=4){Config c=cfg;if(b==4)c.stable=c.stable>=10?c.stable-5:100;else c.stable=c.stable>=100?5:c.stable+5;c.rapid=c.stable*5;save(c);return;}
 const int pages[]={4,3,3,5,1,3};if(b<2)row=(row+pages[screen]+d)%pages[screen];
}
void value(int y,const char* label,double v,const char* unit){char buf[32];if(isfinite(v))snprintf(buf,sizeof buf,"%s %.4g %s",label,v,unit);else snprintf(buf,sizeof buf,"%s --",label);textAt(2,y,buf);}
const char* health(int i){auto& s=SensorHealth::sensors[i];return s.fresh()?"NORMAL":s.state==SensorHealth::ERROR?"ERROR":s.seen?"STALE":"WARNING";}
void draw(){
 if(screen<0){drawStatusBar("ENV INTELLIGENCE","");drawMenuList(row,6,[](int i){return titles[i];});NavHint::menu();return;}
 const char* headers[]={"PLANT ADVISOR","AIR VPD","SOIL INTELLIGENCE","BAROMETRIC","PLANT PROFILES","ENV HISTORY"};
 char pos[8];snprintf(pos,sizeof pos,"%d",row+1);drawStatusBar(headers[screen],pos);
 double t=Advanced::reading(0),h=Advanced::reading(1),p=Advanced::reading(2),s=Advanced::calibrated()?Advanced::reading(3):NAN,r=rate();auto v=vapor(t,h);auto& x=profile().x;
 if(resetSoil){textAt(2,18,"Reset soil cal only?");drawMenuFooter("3 RESET L/R Back");return;}
 if(screen==0){bool complete=isfinite(v.vpd)&&isfinite(s)&&isfinite(p);bool issues[]={t<x[0],t>x[1],h<x[2]||s<x[4],h>x[3],s>x[5],v.vpd<x[6],v.vpd>x[7],fabs(r)>=cfg.rapid*.01||(x[8]>0&&(p<x[8]||p>x[9]))};int n=0,k=0;for(int i=0;i<8;++i)if(issues[i]){++n;k=i;}
 const char* states[]={"TOO COLD","TOO HOT","TOO DRY","TOO HUMID","SOIL TOO WET","VPD TOO LOW","VPD TOO HIGH","PRESSURE CHANGE"};
 const char* recommendations[]={"Review cold exposure","Review heat / airflow","Check RH / watering","Check air circulation","Check drainage","Check RH and airflow","Review heat and RH","Check device altitude"};
 if(row==0){textAt(2,15,names[cfg.active]);textAt(2,26,!complete?"SENSOR / DATA LIMIT":n>1?"WARNING":n?"NEED ATTENTION":"EXCELLENT");if(isfinite(Wellbeing::total))value(46,"Stage comfort",Wellbeing::total,"/100");textAt(2,37,!complete?"See sensor detail":n>1?"MIXED CONDITIONS":n?states[k]:"OPTIMAL");}
 if(row==1){value(15,"Air",t,"C");value(26,"RH",h,"%RH");value(37,"Soil",s,"% rel");}
 if(row==2){value(15,"Pressure",p,"hPa");value(26,"VPD",v.vpd,"kPa");textAt(2,38,complete?(n?recommendations[k]:"Within profile") :"No full assessment");}
 if(row==3){for(int i=0;i<3;++i){char b[24];snprintf(b,sizeof b,"%s %s",SensorHealth::names[i],health(i));textAt(2,15+11*i,b);}if(!Advanced::calibrated())textAt(2,48,"Soil not calibrated");}
 }else if(screen==1){if(row==0){value(15,"VPD",v.vpd,"kPa");textAt(2,26,!isfinite(v.vpd)?health(0):v.vpd<x[6]*.5?"VERY LOW":v.vpd<x[6]?"LOW":v.vpd<=x[7]?"MODERATE":v.vpd<=x[7]*1.5?"HIGH":"VERY HIGH");textAt(2,38,"Based on air temp");}
 else if(row==1){value(15,"SVP",v.svp,"kPa");value(26,"AVP",v.avp,"kPa");value(37,"Dew",v.dew,"C");}
 else{value(15,"AH",v.ah,"g/m3");textAt(2,27,"Leaf temp may differ");textAt(2,39,"Not actual leaf VPD");}}
 else if(screen==2){if(row==0){value(15,"Soil",s,"% rel");value(26,"Raw",adc,"ADC");const char* state=!isfinite(s)?(!Advanced::calibrated()?"CALIBRATION NEEDED":health(2)):s<x[4]*.5?"VERY DRY":s<x[4]?"DRY":s<=x[5]?"NORMAL":s<(100+x[5])*.5?"MOIST":"VERY WET";textAt(2,38,state);}
 else if(row==1){auto& a=Soil::recent;double delta=NAN;if(a.count>=6&&isfinite(s)){double m=0;for(unsigned i=0;i<6;++i)m+=(i<3?1:-1)*a.get(i).filtered;if(Advanced::calibrated())delta=soilPercent(m/3+Advanced::cfg.dry,Advanced::cfg.dry,Advanced::cfg.wet);}textAt(2,15,!isfinite(delta)?"COLLECTING DATA":fabs(delta)>15?"SUDDEN CHANGE":delta>2?"INCREASING":delta< -2?"DECREASING":"STABLE");textAt(2,28,Soil::changed?"ADC OUTLIER":health(2));textAt(2,40,"Relative index, no VWC");}
 else{textAt(2,15,"Use dry and wet media");textAt(2,28,"3 OPEN CAL WIZARD");textAt(2,40,*note?note:"5 RESET SOIL CAL");}}
 else if(screen==3){if(row==0){value(15,"Now",p,"hPa");value(26,"Rate",r,"hPa/h");textAt(2,38,trend(r));}
 else if(row==1){value(15,"Previous",count>1?point(1).p:NAN,"hPa");value(26,"Delta",count>1?point(0).p-point(1).p:NAN,"hPa");value(37,"3h",change(180),"hPa");}
 else if(row==2){value(15,"24h",change(1440),"hPa");textAt(2,27,"Not a forecast");textAt(2,39,"Altitude affects P");}
 else if(row==3){if(count<2)textAt(2,25,"COLLECTING DATA");else{float lo=point(0).p,hi=lo;for(unsigned i=1;i<count;++i){lo=min(lo,point(i).p);hi=max(hi,point(i).p);}auto y=[&](unsigned i){return 46-int(28*(point(i).p-lo)/max(.01f,hi-lo));};for(unsigned j=1;j<124&&j<count;++j){unsigned a=(j-1)*(count-1)/min(123u,count-1),b=j*(count-1)/min(123u,count-1);oled.drawLine(125-int((j-1)*123/min(123u,count-1)),y(a),125-int(j*123/min(123u,count-1)),y(b),SSD1306_WHITE);}value(47,"Span",(point(0).at-point(count-1).at)/3600000.0,"h");}}
 else{value(15,"Stable",cfg.stable*.01,"hPa/h");value(26,"Rapid",cfg.rapid*.01,"hPa/h");textAt(2,38,note);}}
 else if(screen==4){if(edit){textAt(2,15,fields[field]);value(27,"Set",draft.custom.x[field],"");textAt(2,40,note);}
 else {textAt(2,15,row<6?names[row]:row==6?"EDIT CUSTOM":"RESET / DELETE CUSTOM");textAt(2,26,names[cfg.active]);textAt(2,38,*note?note:"Reference; fit species");}}
 else{auto a=Advanced::stats(row==0?0:row==1?1:2);auto u=row==0?"C":row==1?"%RH":"hPa";textAt(2,15,row==0?"Temperature":row==1?"Humidity":"Pressure");value(25,"Min",a.lo,u);value(35,"Max",a.hi,u);value(45,"Avg",a.average,u);}
 drawMenuFooter(screen==4&&edit?"1/2 FLD L/R +/- 3 SAVE":"1/2 PAGE 3 OK L/R Back");
}
}
