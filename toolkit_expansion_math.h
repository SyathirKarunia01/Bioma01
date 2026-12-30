#pragma once
namespace ToolkitMath {
constexpr double ten(int n){return n==0?1:n>0?10*ten(n-1):ten(n+1)/10;}
constexpr bool digit(char c){return c>='0'&&c<='9';}
constexpr double marked(const char* s,int n){
  if(n<3||n>4)return -1;
  int v=0;for(int j=0;j<n;++j){if(!digit(s[j]))return -1;if(j<n-1)v=v*10+s[j]-'0';}
  return v*ten(s[n-1]-'0');
}
constexpr int e96[]={100,102,105,107,110,113,115,118,121,124,127,130,133,137,140,143,147,150,154,158,162,165,169,174,178,182,187,191,196,200,205,210,215,221,226,232,237,243,249,255,261,267,274,280,287,294,301,309,316,324,332,340,348,357,365,374,383,392,402,412,422,432,442,453,464,475,487,499,511,523,536,549,562,576,590,604,619,634,649,665,681,698,715,732,750,768,787,806,825,845,866,887,909,931,953,976};
static_assert(sizeof(e96)/sizeof(*e96)==96,"E96 table length");
struct Code{double value;const char* format;};
constexpr Code smd(const char* s,int n){
  // R may be the decimal marker; NN R is the EIA-96 x0.01 alias.
  if(n==3&&digit(s[0])&&digit(s[1])&&!digit(s[2])){
    int idx=(s[0]-'0')*10+s[1]-'0';char c=s[2];
    int exp=c>='A'&&c<='F'?c-'A':c=='Z'?-3:c=='Y'||c=='R'?-2:c=='X'||c=='S'?-1:c=='H'?1:99;
    if(idx>=1&&idx<=96&&exp!=99)return {e96[idx-1]*ten(exp),"EIA-96"};
    return {-1,""};
  }
  if(n==1&&s[0]=='0')return {0,"Jumper"};
  double v=0,scale=1;bool point=false,any=false;
  for(int j=0;j<n;++j){if(s[j]=='R'&&!point)point=true;else if(digit(s[j])){any=true;v=v*10+s[j]-'0';if(point)scale*=10;}else return {-1,""};}
  if(point&&any&&n>=2&&n<=4&&s[n-1]!='R')return {v/scale,"R decimal"};
  return {marked(s,n),n==3?"3 digits":"4 digits"};
}
constexpr double inductance(const char* s,int n){return n==3&&s[0]!='0'?marked(s,n):-1;}
constexpr double microhenry(double value,int unit){return value*ten(unit*3-3);}
struct Zener{double r,iz,pr,pz;};
constexpr Zener zener(double vin,double vz,double iz,double load){
  if(vin<=vz||vz<=0||iz<=0||load<0)return {};
  double d=vin-vz,i=iz+load,r=d/i;
  // Fixed entered voltages; allow 10% low R and complete loss of load.
  return {r,iz,d*i/0.9,vz*i/0.9};
}
constexpr double rating(double power){for(double w:ElectronicsMath::watts)if(w>=2*power)return w;return 0;}
struct Battery{double wh,p,hours;};
constexpr Battery battery(double mah,double vb,double ma,double vl,double eff,double usable){
  if(mah<=0||vb<=0||ma<=0||vl<=0||eff<=0||eff>100||usable<=0||usable>100)return {};
  double wh=mah*vb/1000,p=ma*vl/1000;
  return {wh,p,wh*(usable/100)*(eff/100)/p};
}
static_assert(smd("103",3).value==10000&&smd("472",3).value==4700&&smd("220",3).value==22&&smd("4992",4).value==49900&&smd("1001",4).value==1000&&smd("4700",4).value==470,"SMD digits");
static_assert(smd("4R7",3).value==4.7&&smd("R22",3).value==.22&&smd("2R2",3).value==2.2&&smd("01C",3).value==10000&&smd("96A",3).value==976&&smd("97C",3).value<0,"SMD letters");
static_assert(inductance("100",3)==10&&inductance("101",3)==100&&inductance("220",3)==22&&inductance("221",3)==220&&microhenry(1000,0)==1&&microhenry(1,2)==1000&&microhenry(1,3)==1e6,"Inductor");
static_assert(ElectronicsMath::led(5,1,.02,1).r==200&&ElectronicsMath::led(5,.3,.01,1).r==470&&ElectronicsMath::led(5,.3,.01,1).p>0&&zener(10,5,.01,.01).r==250&&zener(10,5,.01,.01).pz>.11&&zener(5,5,.01,0).r==0,"Diodes");
static_assert(battery(1000,5,100,5,100,100).hours==10&&battery(1000,10,100,5,80,50).hours==8&&battery(1000,5,0,5,100,100).hours==0,"Battery");
}
