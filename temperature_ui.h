#pragma once
#include "temperature_math.h"
namespace TempUI {
constexpr const char* units[]={"C","F","K"};
constexpr const char* keys[]={"7","8","9","4","5","6","1","2","3","0",".","-","DEL","AC","OK"};
enum Screen { Form, Edit, History };
Screen screen=Form;
int selected=0,key=0,from=0,to=1,field=0,older=0;
bool delta=false,sensor=false,ready=false;
char values[2][17]{},draft[17]{};
const char* note="";
double sampled=0,result=0;
struct Record{double a,b,out;int from,to;bool delta,sensor;};
Record records[12]{};
int head=0,count=0;
void format(char* out,size_t size,double value){
  if(fabs(value)>=1e8||(value!=0&&fabs(value)<0.005))snprintf(out,size,"%.2e",value);
  else snprintf(out,size,"%.2f",value==0?0:value);
}
int rows(){return 7;}
void calculate(){
  ready=false;
  double a=sampled,b=0;
  using namespace TemperatureMath;
  if((!sensor&&!parse(values[0],a))||(delta&&!parse(values[1],b))){note="INVALID TEMPERATURE";return;}
  if(a<zero[from]||(delta&&b<zero[from])){note="BELOW ABSOLUTE ZERO";return;}
  result=convert(delta?b-a:a,from,to,delta);
  if(!isfinite(result)){note="RESULT OUT OF RANGE";return;}
  ready=true;note="";
  records[head]={a,b,result,from,to,delta,sensor};head=(head+1)%12;if(count<12)++count;
}
void sample(){
  ready=false;
  const auto& s=SensorHealth::sensors[0];
  if(s.seen&&millis()-s.last>=15000){note="AHT20 STALE";return;}
  if(!s.fresh()||!aOK||!isfinite(air)){note="AHT20 UNAVAILABLE";return;}
  sampled=air;sensor=true;from=0;ready=false;note="";
}
bool input(int i){
  if(screen==History){
    if(i==3)screen=Form;
    if(count&&(i==0||i==1))older=constrain(older+(i==0?1:-1),0,count-1);
    return false;
  }
  if(screen==Edit){
    if(i==3)screen=Form;
    else if(i==0||i==1||i==4||i==5)key=(key+15+(i==0?-1:i==1?1:i==4?-5:5))%15;
    else if(i==2){
      size_t n=strlen(draft);
      if(key==14){strcpy(values[field],draft);if(!field)sensor=false;screen=Form;ready=false;note="";}
      else if(key==12&&n)draft[n-1]=0;
      else if(key==13)draft[0]=0;
      else if(key==11){if(draft[0]=='-')memmove(draft,draft+1,n);else if(n<16){memmove(draft+1,draft,n+1);draft[0]='-';}}
      else if(key<11&&n<16&&(key!=10||!strchr(draft,'.'))){draft[n]=keys[key][0];draft[n+1]=0;}
    }
    return false;
  }
  if(i==3)return true;
  if(i<2){selected=(selected+rows()+(i==0?-1:1))%rows();return false;}
  if(i!=2&&i!=4&&i!=5)return false;
  const int step=i==4?2:1;
  if(selected==2||selected==3){
    if(selected==2){if(sensor){note="AHT20 SOURCE IS C";return false;}from=(from+step)%3;}
    else to=(to+step)%3;
    ready=false;note="";return false;
  }
  if(i!=2)return false;
  switch(selected){
    case 0:delta=!delta;sensor=false;ready=false;note="";break;
    case 1:case 4:
      if(selected==4&&!delta){sample();break;}
      field=selected==4;strcpy(draft,values[field]);key=0;screen=Edit;break;
    case 5:calculate();break;
    case 6:older=0;screen=History;break;
  }
  return false;
}
void draw(){
  char line[32],number[18];
  if(screen==Edit){
    drawStatusBar(field?"FINAL VALUE":"INPUT VALUE","");
    textAt(4,11,draft[0]?draft:"_",20);
    for(int k=0;k<15;++k){int x=4+(k%5)*24,y=22+(k/5)*10;
      if(k==key){oled.fillRect(x,y-1,22,9,1);oled.setTextColor(0);}
      textAt(x+2,y,keys[k],3);oled.setTextColor(1);
    }
    drawMenuFooter("1/2 KEY 3 SEL L/R Back");return;
  }
  if(screen==History){
    drawStatusBar("TEMP HISTORY","");
    if(!count)centered(22,"NO CONVERSIONS");
    else{
      const auto& r=records[(head+11-older)%12];
      format(number,sizeof number,r.a);snprintf(line,sizeof line,"%s %s %s",r.delta?"START":r.sensor?"AHT20":"IN",number,units[r.from]);textAt(2,12,line);
      if(r.delta){format(number,sizeof number,r.b);snprintf(line,sizeof line,"END %s %s",number,units[r.from]);textAt(2,22,line);}
      format(number,sizeof number,r.out);snprintf(line,sizeof line,"%s %s %s",r.delta?"DELTA":"OUT",number,units[r.to]);textAt(2,32,line);
      snprintf(line,sizeof line,"%d/%d  SESSION",older+1,count);textAt(2,43,line);
    }
    drawMenuFooter("1 PREV 2 NEXT L/R Back");return;
  }
  drawStatusBar("TEMPERATURE CALC","");
  const int start=constrain(selected-2,0,4);
  for(int r=0;r<3;++r){
    const int index=start+r;
    switch(index){
      case 0:snprintf(line,sizeof line,"MODE: %s",delta?"DIFFERENCE":"ABSOLUTE");break;
      case 1:
        if(sensor)format(number,sizeof number,sampled);
        snprintf(line,sizeof line,"%s:%s",delta?"START":sensor?"AHT20":"INPUT",sensor?number:values[0]);break;
      case 2:snprintf(line,sizeof line,"SOURCE: %s",units[from]);break;
      case 3:snprintf(line,sizeof line,"TARGET: %s",units[to]);break;
      case 4:snprintf(line,sizeof line,delta?"END:%s":"USE AHT20 READING",values[1]);break;
      case 5:snprintf(line,sizeof line,"CONVERT");break;
      default:snprintf(line,sizeof line,"TEMP HISTORY");break;
    }
    drawListRow(r,line,index==selected);
  }
  if(ready){format(number,sizeof number,result);snprintf(line,sizeof line,"%s %s %s",delta?"DELTA":"OUT",number,units[to]);centered(44,line);}
  else if(*note)centered(44,note);
  drawMenuFooter("1 PREV 3 SEL 2 NEXT");
}
}
