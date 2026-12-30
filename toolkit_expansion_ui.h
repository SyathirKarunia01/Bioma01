#pragma once
#include "toolkit_expansion_math.h"
namespace ToolkitUI {
using namespace ToolkitMath;
constexpr const char* names[]={"SMD RESISTOR","INDUCTOR CODE","DIODE CALCULATOR","BATTERY RUNTIME"};
constexpr const char* inductUnits[]={"nH","uH","mH","H"};
constexpr const char* diodeModes[]={"STANDARD","SCHOTTKY","ZENER"};
int app,row,mode,unit,field,key,offset,lines;
bool letters;
char data[7][17],draft[17],output[16][22];
const char* error;
void start(int a){app=a;row=mode=unit=offset=lines=0;field=-1;error=nullptr;memset(data,0,sizeof data);
 if(a==2)strcpy(data[1],"0.7");
 if(a==3){strcpy(data[4],"100");strcpy(data[5],"100");}}
int fields(){return app<2?1:app==2?(mode==2?4:3):7;}
int prefix(){return app==1?(mode?2:1):app==2?1:0;}
int calcRow(){return prefix()+fields();}
const char* label(int f){
 static const char* batteryLabels[]={"Cap mAh","Batt V","Load mA","Load V","Eff %","Usable %","Used h"};
 static const char* diodeLabels[]={"Supply V","Vf V","If mA","Load mA"};
 static const char* zenerLabels[]={"Input V","Vz V","Iz mA","Load mA"};
 return app==0?"Code":app==1?(mode?"Value":"Code"):app==2?(mode==2?zenerLabels[f]:diodeLabels[f]):batteryLabels[f];
}
void line(const char* s){if(lines<16)snprintf(output[lines++],22,"%s",s);}
void num(const char* s,double v,const char* u){if(lines<16)snprintf(output[lines++],22,"%s %.5g %s",s,v,u);}
void ohms(const char* s,double r){num(s,r>=1e6?r/1e6:r>=1e3?r/1e3:r,r>=1e6?"Mohm":r>=1e3?"kohm":"ohm");}
bool read(int f,double& n,bool optional=false){n=0;if(optional&&!data[f][0])return true;return TemperatureMath::parse(data[f],n)&&isfinite(n)&&n>=0&&n<=1e12;}
void calculate(){
 lines=offset=0;error=nullptr;
 if(app==0){auto x=smd(data[0],strlen(data[0]));if(x.value<0){error="INVALID SMD CODE";return;}line(data[0]);line(x.format);ohms("R",x.value);if(!x.value)line("Zero-ohm link");return;}
 double v[7]{};
 if(app==1){double h;if(mode){if(!read(0,v[0])||v[0]<=0){error="ENTER VALUE > 0";return;}h=microhenry(v[0],unit);}else{h=inductance(data[0],strlen(data[0]));if(h<=0){error="CODE NOT CONFIRMED";return;}}
 line(data[0]);line(mode?"Manual input":"3-digit uH code");if(!mode)line("Check maker marking");
 for(int j=0;j<4;++j)num("L",h/ten(j*3-3),inductUnits[j]);return;}
 for(int j=0;j<fields();++j)if(!read(j,v[j],(app==2&&j==3)||(app==3&&(j==3||j==6)))){error="CHECK INPUT VALUES";return;}
 if(app==2){if(v[0]<=v[1]){error="SUPPLY TOO LOW";return;}if(v[1]<=0||v[2]<=0){error="V AND I MUST BE > 0";return;}
 double d=v[0]-v[1],i=v[2]/1000;
 if(mode==2){auto x=zener(v[0],v[1],i,v[3]/1000);double rr=rating(x.pr),zr=rating(x.pz);
 if(!rr||!zr){error="POWER OUT OF RANGE";return;}
 ohms("Series",x.r);num("Iz nom",x.iz*1000,"mA");num("Iz max",x.pz/v[1]*1000,"mA");num("R max",x.pr,"W");num("Z max",x.pz,"W");num("R rating",rr,"W");num("Z rating",zr,"W");line("Max: no load, R -10%");line("Verify min Iz & Vz");
 }else{auto x=ElectronicsMath::led(v[0],v[1],i,1);if(!x.standard||!x.rating){error="POWER/R OUT OF RANGE";return;}num("Drop",d,"V");ohms("Calc",x.r);ohms("E12",x.standard);num("R max",x.p,"W");num("R rating",x.rating,"W");}
 line("Theory; check specs");line("Check diode V/I/P");return;}
 auto b=battery(v[0],v[1],v[2],v[3]>0?v[3]:v[1],v[4],v[5]);if(!b.hours){error="CHECK V, mA, AND %";return;}
 num("Capacity",v[0],"mAh");num("Battery",v[1],"V");num("Load",v[2],"mA");num("Load V",v[3]>0?v[3]:v[1],"V");num("Energy",b.wh,"Wh");num("Load P",b.p,"W");
 if(b.hours<1e7){unsigned long mins=(unsigned long)(b.hours*60);char s[22];if(!mins)line("Runtime < 1 min");else{snprintf(s,sizeof s,"%lu h %02lu min",mins/60,mins%60);line(s);}}else num("Runtime",b.hours,"h");
 if(data[6][0])num("Usable left",100*fmax(0,1-v[6]/b.hours),"%");
 line("Estimate, not gauge");line("Age, temp, load vary");
}
const char* keys(int k){static const char* alpha[]={"R","A","B","C","D","E","F","H","S","X","Y","Z"};
 int digits=app<2&&!(app==1&&mode)?10:11;
 if(letters){if(k<12)return alpha[k];static const char* c[]={"DEL","AC","123","OK"};return c[k-12];}
 if(k<digits)return keyboard[0].keys[k];static const char* c[]={"DEL","AC","ABC","OK"};return c[k-digits+(app!=0&&k>=digits+2?1:0)];}
int keyCount(){return letters?16:app==0?14:app==1&&!mode?13:14;}
bool input(int i){
 if(field>=0){int n=keyCount();if(i==3){field=-1;error=nullptr;}
 else if(i==2){const char* s=keys(key);size_t len=strlen(draft);if(!strcmp(s,"OK")){strcpy(data[field],draft);field=-1;}
 else if(!strcmp(s,"DEL")){if(len)draft[len-1]=0;}else if(!strcmp(s,"AC"))draft[0]=0;
 else if(!strcmp(s,"ABC")||!strcmp(s,"123")){letters=!letters;key=0;}
 else if(len<(app==0?4:app==1&&!mode?3:16)&&(*s!='.'||!strchr(draft,'.'))){draft[len]=*s;draft[len+1]=0;}}
 else key=(key+n+(i==0?-1:i==1?1:i==4?-4:4))%n;return false;}
 if(lines){if(i==3)lines=0;else if(i==0)offset=max(0,offset-4);else if(i==1&&offset+4<lines)offset+=4;else if(i==5)start(app);return false;}
 if(i==3)return true;
 if(i<2){row=(row+calcRow()+2+(i==0?-1:1))%(calcRow()+2);error=nullptr;}
 if(i==2){error=nullptr;if(row==calcRow())calculate();else if(row>calcRow())start(app);else if(row<prefix()){
 if(row==1)unit=(unit+1)%4;else if(app==1){mode=!mode;data[0][0]=0;}else {mode=(mode+1)%3;strcpy(data[1],mode==0?"0.7":mode==1?"0.3":"");}}
 else{field=row-prefix();strcpy(draft,data[field]);letters=false;key=0;}}
 return false;
}
void draw(){
 if(field>=0){drawStatusBar(label(field),"");textAt(2,11,*draft?draft:"_");for(int j=0;j<keyCount();++j){int x=(j%4)*32,y=21+(j/4)*8;if(j==key){oled.fillRect(x,y,31,8,1);oled.setTextColor(0);}textAt(x+2,y,keys(j));oled.setTextColor(1);}drawMenuFooter("1/2 KEY 3 SEL L/R Back");return;}
 char page[10];snprintf(page,sizeof page,"%d/%d",lines?offset/4+1:row+1,lines?(lines+3)/4:calcRow()+2);
 drawStatusBar(error?"CHECK INPUT":names[app],page);
 if(lines){for(int j=0;j<4&&offset+j<lines;++j)textAt(2,12+10*j,output[offset+j]);drawMenuFooter("1/2 PG L/R Back 6 RESET");return;}
 if(error){textAt(2,12,error);if(app==1&&!mode)textAt(2,24,"Try manual / datasheet");drawMenuFooter("1/2 EDIT L/R Back");return;}
 char s[22];drawMenuList(row,calcRow()+2,[&](int r)->const char*{
 if(r==calcRow())return "CALCULATE";if(r>calcRow())return "RESET";
 if(r<prefix()){if(app==2)return diodeModes[mode];if(!r)return mode?"MODE: MANUAL":"MODE: 3 DIGIT";snprintf(s,sizeof s,"UNIT: %s",inductUnits[unit]);}
 else {int f=r-prefix();const char* fallback=app==3&&f==3?"same":(app==3&&f==6)||(app==2&&f==3)?"optional":"_";snprintf(s,sizeof s,"%s %.10s",label(f),*data[f]?data[f]:fallback);}return s;});NavHint::menu();
}
}
