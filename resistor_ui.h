#pragma once
namespace ResistorUI {
enum Color {Black,Brown,Red,Orange,Yellow,Green,Blue,Violet,Grey,White,Gold,Silver,None,Unset=255};
constexpr const char* colors[]={"Black","Brown","Red","Orange","Yellow","Green","Blue","Violet","Grey","White","Gold","Silver","No band"};
constexpr double factors[]={1,10,100,1000,10000,100000,1e6,1e7,1e8,1e9,0.1,0.01};
constexpr double tolerance[]={0,1,2,0,0,0.5,0.25,0.1,0.05,0,5,10,20};
// IEC-style sixth-band temperature coefficient, ppm/K (same increment as ppm/C).
constexpr int tcr[]={250,100,50,15,25,20,10,5,1,0,0,0,0};
struct Record { uint8_t version,count,b[6]; };
static_assert(sizeof(Record)==8,"Resistor record layout");
constexpr Record blank(uint8_t n){return {1,n,{Unset,Unset,Unset,Unset,Unset,Unset}};}
constexpr int digits(int n){return n==4?2:3;}
constexpr bool allowed(int n,int p,int c){
  return c>=0&&c<=None&&(p<digits(n)?c<=White&&(p!=0||c!=Black):
    p==digits(n)?c<=Silver:p==digits(n)+1?tolerance[c]>0&&(c!=None||n==4):tcr[c]>0);
}
constexpr bool all(const Record& r,int p){return p==r.count||(allowed(r.count,p,r.b[p])&&all(r,p+1));}
constexpr bool valid(const Record& r){return r.version==1&&r.count>=4&&r.count<=6&&all(r,0);}
constexpr double ohms(const Record& r){return (r.count==4?r.b[0]*10+r.b[1]:r.b[0]*100+r.b[1]*10+r.b[2])*factors[r.b[digits(r.count)]];}
constexpr double tol(const Record& r){return tolerance[r.b[digits(r.count)+1]];}
constexpr double bound(const Record& r,int direction){return ohms(r)*(1+direction*tol(r)/100);}
constexpr Record example4={1,4,{Brown,Black,Red,Gold,Unset,Unset}};
constexpr Record example5={1,5,{Yellow,Violet,Black,Silver,Brown,Unset}};
constexpr Record example6={1,6,{White,White,White,White,Blue,Red}};
static_assert(valid(example4)&&ohms(example4)==1000&&bound(example4,-1)==950&&bound(example4,1)==1050,"4-band range");
static_assert(valid(example5)&&ohms(example5)==4.7&&tol(example5)==1,"5-band silver multiplier");
static_assert(valid(example6)&&ohms(example6)==999e9&&tol(example6)==0.25&&tcr[example6.b[5]]==50,"6-band GOhm and TCR");
static_assert(!valid(blank(4))&&!allowed(4,0,Black)&&!allowed(5,4,None)&&allowed(4,3,None)&&!allowed(6,5,Gold),"Invalid roles");

constexpr char key[]="resistor-v1";
Record draft=blank(4),last=blank(4);
enum Screen {Home,Colors,Result,Detail,Bands,Edit,Guide,Confirm};
Screen screen=Home;
int item=0,band=0,guide=0,inspect=0;
bool editing=false, saveFailed=false, resetFailed=false;
void enter(){
  screen=Home;item=0;last=blank(4);resetFailed=false;
  nvs_handle_t h;
  if(nvs_open(FactoryReset::calculator,NVS_READONLY,&h)!=ESP_OK)return;
  Record r{};size_t size=sizeof r;
  if(nvs_get_blob(h,key,&r,&size)==ESP_OK&&size==sizeof r&&valid(r))last=r;
  nvs_close(h);
}
bool erase(){
  nvs_handle_t h;
  auto e=nvs_open(FactoryReset::calculator,NVS_READWRITE,&h);
  if(e!=ESP_OK)return false;
  e=nvs_erase_key(h,key);
  if(e==ESP_OK)e=nvs_commit(h);
  if(e==ESP_OK||e==ESP_ERR_NVS_NOT_FOUND){size_t n=0;e=nvs_get_blob(h,key,nullptr,&n);}
  nvs_close(h);return e==ESP_ERR_NVS_NOT_FOUND;
}
void finish(){
  if(!valid(draft))return;
  saveFailed=false;
  if(memcmp(&last,&draft,sizeof draft)){
    saveFailed=!StorageHealth::write(FactoryReset::calculator,key,&draft,sizeof draft);
    if(!saveFailed){
      nvs_handle_t h;
      saveFailed=true;
      if(nvs_open(FactoryReset::calculator,NVS_READONLY,&h)==ESP_OK){
        Record r{};size_t n=sizeof r;
        saveFailed=nvs_get_blob(h,key,&r,&n)!=ESP_OK||n!=sizeof r||memcmp(&r,&draft,n);
        nvs_close(h);
      }
      if(!saveFailed)last=draft;
    }
  }
  item=0;screen=Result;
}
int options(int index){
  int n=0;
  for(int c=0;c<=None;++c)if(allowed(draft.count,band,c)){if(n==index)return c;++n;}
  return index<0?n:Unset;
}
void selectBand(int p){band=p;screen=Colors;item=0;for(int j=0;j<options(-1);++j)if(options(j)==draft.b[p])item=j;}
void start(int n){draft=blank(n);editing=false;selectBand(0);}
int move(int i,int count){return (i+count)%count;}
bool input(int button){
  int delta=button==0?-1:1;
  switch(screen){
    case Home:{
      if(button==3)return true;
      if(button<2)item=move(item+delta,valid(last)?6:5);
      if(button==2){if(item<3)start(item+4);else if(item==3){screen=Guide;guide=0;}
        else if(item==4){screen=Confirm;item=0;resetFailed=false;}
        else if(valid(last)){draft=last;screen=Result;item=0;saveFailed=false;}}
      break;}
    case Guide:if(button==3){screen=Home;item=3;}else if(button<3)guide^=1;break;
    case Confirm:
      if(button<2)item^=1;
      if(button==3||(button==2&&!item)){screen=Home;item=4;}
      else if(button==2){if(erase()){last=draft=blank(4);screen=Home;item=0;}else resetFailed=true;}
      break;
    case Colors:
      if(button<2)item=move(item+delta,options(-1));
      if(button==3){if(editing){screen=Edit;item=band;}else if(band)selectBand(band-1);else{screen=Home;item=draft.count-4;}}
      if(button==2){draft.b[band]=options(item);if(editing||band+1==draft.count)finish();else selectBand(band+1);}
      break;
    case Result:
      if(button<2)item=move(item+delta,4);
      if(button==3){screen=Home;item=0;}
      if(button==2){if(item==0)screen=Detail;else if(item==1){inspect=0;screen=Bands;}else if(item==2){screen=Edit;item=0;}else start(draft.count);}
      break;
    case Detail:if(button==3){screen=Result;item=0;}break;
    case Bands:
      if(button<2)inspect=(inspect+draft.count+delta)%draft.count;
      if(button==3){screen=Result;item=1;}break;
    case Edit:
      if(button<2)item=move(item+delta,draft.count);
      if(button==2){editing=true;selectBand(item);}
      if(button==3){screen=Result;item=2;}break;
  }
  return false;
}
const char* role(int p){return p<digits(draft.count)?"DIGIT":p==digits(draft.count)?"MULTIPLIER":p==digits(draft.count)+1?"TOLERANCE":"TCR (ppm/C)";}
void format(char* out,size_t n,double r){
  double divisor=r>=1e9?1e9:r>=1e6?1e6:r>=1e3?1e3:1;
  snprintf(out,n,"%.8g %sOhm",r/divisor,divisor==1e9?"G":divisor==1e6?"M":divisor==1e3?"k":"");
}
// Monochrome screen: 12 unique pair-of-lines patterns, plus an empty slot.
void stripe(int x,int color){
  if(color==None)return;
  oled.drawRect(x,22,13,13,1);
  oled.drawFastVLine(x+2+(color/4)*2,24,4,1);
  oled.drawFastVLine(x+2+(color%4)*2,29,4,1);
}
void draw(){
  char line[32],value[24];
  const char* footer="1/2 SEL 3 OK L/R Back";
  switch(screen){
    case Home:{
      drawStatusBar("RESISTOR CALC","");
      const char* labels[]={"4 BAND","5 BAND","6 BAND","ORIENTATION","RESET","LAST RESULT"};
      drawMenuList(item,valid(last)?6:5,[&](int j){return labels[j];});break;}
    case Colors:
      snprintf(line,sizeof line,"BAND %d/%d",band+1,draft.count);
      drawStatusBar(line,"");
      textAt(49,0,role(band),11);
      // Keep four choices visible; the header identifies the role.
      drawMenuList(item,options(-1),[](int j){return colors[options(j)];});
      break;
    case Result:{
      drawStatusBar("RESISTOR RESULT","");
      format(value,sizeof value,ohms(draft));centered(11,value);
      const char* labels[]={"DETAIL","BANDS","EDIT","REPEAT"};
      for(int j=0;j<4;++j)drawMenuRow(23+(j/2)*11,labels[j],item==j,1+(j%2)*63,61);
      if(saveFailed)centered(45,"NVS: NOT SAVED");
      else{snprintf(line,sizeof line,"Type: %d BAND",draft.count);centered(45,line);}break;}
    case Detail:{
      drawStatusBar("RESISTOR DETAIL","");
      format(value,sizeof value,ohms(draft));centered(11,value);
      if(draft.count==6)snprintf(line,sizeof line,"+/-%g%% %d ppm/C",tol(draft),tcr[draft.b[5]]);
      else snprintf(line,sizeof line,"Tolerance +/-%g%%",tol(draft));
      centered(21,line);
      for(int j=0;j<2;++j){format(value,sizeof value,bound(draft,j?1:-1));snprintf(line,sizeof line,"%s %s",j?"Max":"Min",value);centered(31+j*10,line);}
      footer="L/R Back";break;}
    case Bands:{
      snprintf(line,sizeof line,"BAND %d/%d",inspect+1,draft.count);drawStatusBar(line,"");
      oled.drawFastHLine(0,28,128,1);oled.drawRoundRect(5,19,118,19,3,1);oled.fillRect(6,20,116,17,0);
      for(int j=0;j<draft.count;++j){int x=10+j*19;stripe(x,draft.b[j]);
        char number[]={char('1'+j),0};textAt(x+4,11,number);
        if(j==inspect)oled.drawFastHLine(x,39,13,1);}
      snprintf(line,sizeof line,"BAND %d: %s",inspect+1,colors[draft.b[inspect]]);centered(44,line);
      footer="1/2 BAND L/R Back";break;}
    case Edit:
      drawStatusBar("EDIT BAND","");
      drawMenuList(item,draft.count,[&](int j){static char label[23];snprintf(label,sizeof label,"BAND %d: %s",j+1,colors[draft.b[j]]);return label;});break;
    case Guide:
      drawStatusBar("ORIENTATION","");
      if(!guide){centered(12,"Start at the band");centered(22,"closest to an end.");centered(32,"Tolerance often has");centered(42,"a wider gap before.");}
      else{centered(12,"Gold/silver cannot");centered(22,"be the first digit.");centered(32,"Far-end band: tol.");centered(42,"6-band: TCR is last.");}
      footer="1/2 PAGE L/R Back";break;
    case Confirm:
      drawStatusBar("RESET RESISTOR","");drawDialogPanel();centered(13,resetFailed?"NVS: DELETE FAILED":"Clear last result?");
      drawMenuRow(25,"CANCEL",item==0);drawMenuRow(36,"RESET",item==1);break;
  }
  drawMenuFooter(footer);
}
}
