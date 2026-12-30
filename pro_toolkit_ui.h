#pragma once
#include <type_traits>
#include "pro_toolkit_math.h"
#include "precision_math.h"
#include "lab_math.h"
#include "engineering_math.h"
namespace ProUI {
using namespace ProMath;
constexpr const char* titles[]={"VOLTAGE DIVIDER","RC FILTER","555 TIMER","TRANSISTOR BIAS","VOLTAGE REGULATOR","PWM CALCULATOR","CAPACITOR NETWORK","WIRE / VOLT DROP","BATTERY CHARGING","LOGIC GATES","POWER & ENERGY","LC RESONANCE","OP-AMP","MOSFET","RECTIFIER","THERMAL & HEATSINK","CIRCUIT SOLVER","TRANSFORMER","IMPEDANCE","DECIBEL","PCB TRACE WIDTH","SOLAR SYSTEM"};
// Unit kinds: resistance, capacitance, frequency, time.
struct Field {const char* name;int kind;bool optional;};
using F=Field;
struct Form {const char* name;int n;F f[16];};
constexpr F vin={"Vin V",0,false},r={"R",1,false},c={"C",2,false},hz={"Freq",3,false},t={"Time",4,false},ra={"RA",1,false},rb={"RB",1,false};
constexpr Form forms[][9]={
 {{"FORWARD",4,{vin,{"R1",1,false},{"R2",1,false},{"Load",1,true}}},{"TARGET RATIO",2,{vin,{"Target V",0,false}}}},
 {{"FIND CUTOFF",2,{r,c}},{"FIND R",2,{hz,c}},{"FIND C",2,{hz,r}}},
 {{"ASTABLE",3,{ra,rb,c}},{"AST: FIND C",3,{ra,rb,hz}},{"MONOSTABLE",2,{r,c}},{"MONO: FIND R",2,{t,c}},{"MONO: FIND C",2,{t,r}}},
 {{"DESIGN",6,{{"VCC abs V",0,false},{"IC mA",0,false},{"hFE",0,false},{"VBE abs V",0,false},{"VCE abs V",0,false},{"Forced beta",0,true}}},{"ANALYSIS",5,{{"VCC abs V",0,false},{"RB",1,false},{"RC",1,false},{"VBE abs V",0,false},{"hFE",0,false}}}},
 {{"LINEAR",9,{vin,{"Vout V",0,false},{"Load mA",0,false},{"Ta C",0,true},{"Dropout V",0,true},{"JA C/W",0,true},{"Tj limit C",0,true},{"JC C/W",0,true},{"CS C/W",0,true}}}},
 {{"FREQ + DUTY",3,{hz,{"Duty %",0,false},{"Bits",0,true}}},{"PERIOD + DUTY",3,{{"Period",4,false},{"Duty %",0,false},{"Bits",0,true}}},{"HIGH + LOW",3,{{"HIGH",4,false},{"LOW",4,false},{"Bits",0,true}}}} ,
 {{"SERIES",5,{{"C",2,false},{"Rating",5,false},{"Tol %",0,true},{"ESR",1,true},{"Input",5,false}}},{"PARALLEL",5,{{"C",2,false},{"Rating",5,false},{"Tol %",0,true},{"ESR",1,true},{"Input",5,false}}}},
 {{"AREA mm2",6,{{"Supply",5,false},{"Current",6,false},{"Length",7,false},{"Area mm2",0,false},{"Temp C",0,true},{"Drop max %",0,false}}},{"AWG",6,{{"Supply",5,false},{"Current",6,false},{"Length",7,false},{"AWG",0,false},{"Temp C",0,true},{"Drop max %",0,false}}}},
 {{"BASIC CC",6,{{"Capacity",8,false},{"SOC start %",0,false},{"SOC goal %",0,false},{"Current",6,false},{"Eff %",0,false},{"Max current",6,true}}},{"CC-CV",8,{{"Capacity",8,false},{"SOC start %",0,false},{"SOC goal %",0,false},{"Current",6,false},{"Eff %",0,false},{"Max current",6,true},{"CV start %",0,false},{"End current",6,true}}}},
 {{"BOOLEAN",0,{}}},
 {{"DC",4,{{"Voltage",5,true},{"Current",6,true},{"R",1,true},{"Duration",9,true}}},{"AC 1 PHASE",4,{{"RMS V",5,false},{"RMS I",6,false},{"PF",0,false},{"Duration",9,true}}},{"ENERGY COST",5,{{"Power W",0,false},{"Session",9,false},{"Tariff/kWh",0,false},{"Daily use",9,true},{"Days",0,true}}}},
 {{"FIND F0",4,{{"L",10,false},{"C",11,false},{"Test-f",3,true},{"R",1,true}}},{"FIND L",4,{{"Target-f",3,false},{"C",11,false},{"Test-f",3,true},{"R",1,true}}},{"FIND C",4,{{"Target-f",3,false},{"L",10,false},{"Test-f",3,true},{"R",1,true}}}},
 {{"INVERTING",6,{{"Vin",5,false},{"Rf",1,false},{"Rin",1,false},{"Rail+",5,false},{"Rail-",5,true},{"Swing-margin",5,true}}},{"NON-INVERTING",6,{{"Vin",5,false},{"Rf",1,false},{"Rg",1,false},{"Rail+",5,false},{"Rail-",5,true},{"Swing-margin",5,true}}},{"FOLLOWER",4,{{"Vin",5,false},{"Rail+",5,false},{"Rail-",5,true},{"Swing-margin",5,true}}},{"INVERTING SUM",10,{{"V1",5,false},{"R1",1,false},{"V2",5,false},{"R2",1,false},{"Rf",1,false},{"Rail+",5,false},{"Rail-",5,true},{"Swing-margin",5,true},{"V3",5,true},{"R3",1,true}}},{"DIFFERENTIAL",9,{{"V1",5,false},{"V2",5,false},{"R1",1,false},{"R2",1,false},{"R3",1,false},{"R4",1,false},{"Rail+",5,false},{"Rail-",5,true},{"Swing-margin",5,true}}},{"DESIGN GAIN",6,{{"Gain",0,false},{"Rin",1,false},{"Vin",5,false},{"Rail+",5,false},{"Rail-",5,true},{"Swing-margin",5,true}}}},
 {{"CONDUCTION",6,{{"ID",6,false},{"Rds-on",1,false},{"Vgs-abs",5,false},{"Rds-test-Vgs",5,true},{"Duty-pct",0,true},{"ID-limit",6,true}}},{"SWITCH / THERMAL",14,{{"Vds-abs",5,false},{"ID",6,false},{"Vgs-abs",5,false},{"Rds-on",1,false},{"Freq",3,false},{"Rise",12,false},{"Fall",12,false},{"Qg-nC",0,true},{"Ta-C",0,true},{"JA-C/W",0,true},{"Vds-limit",5,true},{"ID-limit",6,true},{"Duty-pct",0,true},{"Rds-test-Vgs",5,true}}},{"GATE RESISTOR",3,{{"Drive-abs",5,false},{"Plateau-abs",5,false},{"Peak-I",6,false}}}},
 {{"NO FILTER",4,{{"AC-RMS",5,false},{"AC-freq",3,false},{"Diode-Vf",5,false},{"Diodes",0,true}}},{"FILTERED",7,{{"AC-RMS",5,false},{"AC-freq",3,false},{"Diode-Vf",5,false},{"C",11,false},{"Load-I",6,true},{"Load-R",1,true},{"Diodes",0,true}}},{"FIND C",6,{{"AC-RMS",5,false},{"AC-freq",3,false},{"Diode-Vf",5,false},{"Load-I",6,false},{"Max-ripple",5,false},{"Diodes",0,true}}}},
 {{"JUNCTION TEMP",7,{{"Ambient-C",0,false},{"Power-W",0,false},{"JC-C/W",0,false},{"CS-C/W",0,false},{"SA-C/W",0,false},{"Limit-C",0,true},{"Extra-TIM",0,true}}},{"FIND HEATSINK",6,{{"Ambient-C",0,false},{"Power-W",0,false},{"JC-C/W",0,false},{"CS-C/W",0,false},{"Limit-C",0,false},{"Extra-TIM",0,true}}},{"THERMAL PATH",7,{{"Ambient-C",0,false},{"Power-W",0,false},{"JC-C/W",0,false},{"CS-C/W",0,false},{"SA-C/W",0,false},{"Limit-C",0,true},{"Extra-TIM",0,true}}}},
 {{"NODAL MNA",0,{}},{"MESH / LOOP KVL",0,{}},{"SET GROUND",1,{{"Ground",0,false}}},{"EXAMPLE DIVIDER",0,{}},{"EXAMPLE CURRENT",0,{}},{"ADD BRANCH",4,{{"From node",0,false},{"To node",0,false},{"Type 0R 1V 2I",0,false},{"Value SI",0,false}}},{"EDIT BRANCH",5,{{"Branch #",0,false},{"From node",0,false},{"To node",0,false},{"Type 0R 1V 2I",0,false},{"Value SI",0,false}}},{"DELETE BRANCH",1,{{"Branch #",0,false}}},{"LIST BRANCHES",0,{}}},
 {{"IDEAL RATIO",9,{{"Np turns",0,false},{"Ns turns",0,false},{"Vp",5,true},{"Vs",5,true},{"Ip",6,true},{"Is",6,true},{"Rating",13,true},{"Load Z",1,true},{"Freq",3,true}}},{"FIND TURNS",5,{{"Vp",5,false},{"Vs",5,false},{"Freq",3,true},{"Np turns",0,true},{"Ns turns",0,true}}},{"PRACTICAL",9,{{"Loaded Vs",5,false},{"Ip",6,false},{"Is",6,false},{"Load PF",0,false},{"Rp",1,true},{"Rs",1,true},{"Core loss W",0,true},{"Copper loss W",0,true},{"No-load Vs",5,true}}}},
 {{"R ONLY",5,{{"Freq",3,false},{"R",1,true},{"L",10,true},{"C",2,true},{"RMS",5,true}}},{"L ONLY",5,{{"Freq",3,false},{"R",1,true},{"L",10,true},{"C",2,true},{"RMS",5,true}}},{"C ONLY",5,{{"Freq",3,false},{"R",1,true},{"L",10,true},{"C",2,true},{"RMS",5,true}}},{"SERIES RLC",5,{{"Freq",3,false},{"R",1,true},{"L",10,true},{"C",2,true},{"RMS",5,true}}},{"PARALLEL RLC",5,{{"Freq",3,false},{"R",1,true},{"L",10,true},{"C",2,true},{"RMS",5,true}}}},
 {{"POWER RATIO",2,{{"P1 W",0,false},{"P2 W",0,false}}},{"VOLTAGE RATIO",2,{{"V1",5,false},{"V2",5,false}}},{"POWER TO dBm",1,{{"Power",14,false}}},{"VOLTAGE TO dBV",1,{{"RMS",5,false}}},{"dBm TO POWER",1,{{"dBm",0,false}}},{"dBV TO VOLTAGE",1,{{"dBV",0,false}}},{"CASCADE",4,{{"Stage 1 dB",0,false},{"Stage 2 dB",0,true},{"Stage 3 dB",0,true},{"Stage 4 dB",0,true}}}},
 {{"EXTERNAL",6,{{"Current",6,false},{"Copper",15,false},{"Length",16,false},{"Rise C",0,false},{"Ambient C",0,true},{"Max drop",5,true}}},{"INTERNAL",6,{{"Current",6,false},{"Copper",15,false},{"Length",16,false},{"Rise C",0,false},{"Ambient C",0,true},{"Max drop",5,true}}}},
 {{"DAILY LOADS",6,{{"Load 1 W",0,false},{"Hours/day",0,false},{"Quantity",0,false},{"Load 2 W",0,true},{"Hours/day",0,true},{"Quantity",0,true}}},{"PANEL SIZING",4,{{"Load Wh/day",0,false},{"Peak sun h",0,false},{"Derate %",0,false},{"Array W",0,true}}},{"BATTERY BANK",6,{{"Load Wh/day",0,false},{"Battery",5,false},{"Backup days",0,false},{"DoD %",0,false},{"Battery eff %",0,false},{"Inverter %",0,true}}},{"CONTROLLER",3,{{"Array W",0,false},{"Battery",5,false},{"Margin %",0,true}}},{"COMPLETE SYSTEM",10,{{"Load Wh/day",0,false},{"Peak sun h",0,false},{"Derate %",0,false},{"Array W",0,true},{"Battery",5,false},{"Backup days",0,false},{"DoD %",0,false},{"Battery eff %",0,false},{"Inverter %",0,true},{"Margin %",0,true}}},{"CHECK PV LIMITS",13,{{"Panel Voc",5,false},{"Panel Vmp",5,false},{"Panel Isc",6,false},{"Panel Imp",6,false},{"Series qty",0,false},{"Parallel qty",0,false},{"Max input V",5,false},{"Max input I",6,false},{"Max PV W",0,false},{"Voc %/C",0,true},{"Min temp C",0,true},{"MPPT min",5,true},{"MPPT max",5,true}}}}
};
constexpr int counts[]={2,3,5,2,1,3,2,2,2,1,3,3,6,3,3,3,9,3,5,7,2,6};
constexpr const char* units[][5]={{""},{"ohm","kohm","Mohm"},{"pF","nF","uF","mF"},{"Hz","kHz","MHz"},{"us","ms","s"},{"V","mV"},{"A","mA"},{"m","mm"},{"Ah","mAh"},{"h","min","s"},{"nH","uH","mH","H"},{"pF","nF","uF","mF","F"},{"ns","us","ms","s"},{"VA","kVA"},{"W","mW"},{"um","oz"},{"mm","cm"}};
constexpr double scales[][5]={{1},{1,1e3,1e6},{1e-12,1e-9,1e-6,1e-3},{1,1e3,1e6},{1e-6,1e-3,1},{1,.001},{1,.001},{1,.001},{1,.001},{3600,60,1},{1e-9,1e-6,.001,1},{1e-12,1e-9,1e-6,.001,1},{1e-9,1e-6,.001,1},{1,1000},{1,.001},{1e-6,34.8e-6},{.001,.01}};
constexpr bool validUnit(int kind,size_t index){
 return kind>=0 && size_t(kind)<sizeof units/sizeof *units &&
        size_t(kind)<sizeof scales/sizeof *scales &&
        index<sizeof *units/sizeof **units && index<sizeof *scales/sizeof **scales &&
        units[kind][index] && scales[kind][index]>0;
}
constexpr const char* gates[]={"AND","OR","NOT","NAND","NOR","XOR","XNOR"};
constexpr const char* symbols[]={"A & B","A | B","!A","!(A & B)","!(A | B)","A xor B","!(A xor B)"};
constexpr const char* chemistry[]={"Lithium-ion","NiMH","Lead-acid","Other / unknown"};
int gateIndex,logicBits,component,capCount;
char capData[6][4][16];uint8_t capUnit[6][4];
bool detail;
int app,mode,row,topology,editing,key,page,n;
// Six series capacitors with every optional result need 41 rows.
constexpr size_t toolkitResultRows=41;
char data[16][16],draft[16],results[toolkitResultRows][22]; double raw[toolkitResultRows];const char *labels[toolkitResultRows],*suffix[toolkitResultRows];bool numeric[toolkitResultRows];
uint8_t unit[16];
const char* error;
template<size_t N> bool terminated(const char (&text)[N]){return memchr(text,0,N)!=nullptr;}
constexpr F opSpecs[]={{"CM min",5,true},{"CM max",5,true},{"GBW",3,true},{"Slew V/us",0,true},{"Signal freq",3,true},{"Output pk AC",5,true}};
const Form& form(){return forms[app][mode];}
int fields(){return form().n+(app==12?6:0);}
F field(int j){return j<form().n?form().f[j]:opSpecs[j-form().n];}
int prefix(){return app==11||app==13||app==14||app==1||app==3||app==6||app==7||app==8?2:app==4?0:1;}
int netCount=0,ground=0;
void clear(){if(app==16){netCount=0;ground=0;}memset(data,0,sizeof data);memset(unit,0,sizeof unit);row=page=n=0;detail=false;component=0;capCount=1;memset(capData,0,sizeof capData);memset(capUnit,0,sizeof capUnit);editing=-1;error=nullptr;}
void start(int a){app=a;mode=topology=gateIndex=logicBits=0;clear();}
static_assert(sizeof results/sizeof *results==sizeof raw/sizeof *raw && sizeof raw/sizeof *raw==sizeof labels/sizeof *labels && sizeof labels/sizeof *labels==sizeof suffix/sizeof *suffix && sizeof suffix/sizeof *suffix==sizeof numeric/sizeof *numeric,"Output layout");
constexpr size_t outputCapacity=sizeof results/sizeof *results;
bool saveCap();
static char advancedLabels[outputCapacity][32], advancedUnits[outputCapacity][12];
class PendingOutput {
 friend bool commitAdvancedOutput(const PendingOutput&,bool);
 struct Row { double value; char label[32]; char unit[12]; char text[sizeof results[0]]; bool isNumeric; };
 Row rows[outputCapacity]{};
 const char* failure=nullptr;
 bool fail(const char* reason){
   if(!failure)failure=reason;
   if(!error)error=failure;
   return false;
 }
 size_t used=0;
 bool reserve(){
   if(failure)return fail(failure);
   if(error)return fail(error);
   if(used<outputCapacity)return true;
   return fail("OUTPUT CAPACITY");
 }
 template<size_t N> static bool copyText(char (&dst)[N],const char* src){
   for(size_t i=0;i<N;++i){dst[i]=src[i];if(!dst[i])return true;}
   return false;
 }
public:
 size_t size() const {return used;}
 bool line(const char* s){
   if(!reserve())return false;
   if(!s)return fail("MISSING OUTPUT TEXT");
   auto& r=rows[used];r={};
   if(!copyText(r.text,s))return fail("OUTPUT TEXT RANGE");
   ++used;return true;
 }
 bool num(const char* s,double v,const char* u){
   if(!reserve())return false;
   if(!Precision::bounded(v))return fail("RESULT OUT OF RANGE");
   if(!u)return fail("MISSING OUTPUT UNIT");
   if(!s)return fail("MISSING OUTPUT TEXT");
   auto& r=rows[used];r={};r.value=v;r.isNumeric=true;
   if(!copyText(r.label,s)||!copyText(r.unit,u))return fail("OUTPUT TEXT RANGE");
   s=r.label;u=r.unit;
   const int length=snprintf(r.text,sizeof r.text,"%s %.5g%s%s",s,v,*u?" ":"",u);
   if(length<0||size_t(length)>=sizeof r.text){
     // The normal view can abbreviate the label; detail still uses raw value.
     const int shortLength=snprintf(r.text,sizeof r.text,"%.4s %.5g%s%s",s,v,*u?" ":"",u);
     if(shortLength<0||size_t(shortLength)>=sizeof r.text)return fail("OUTPUT FORMAT RANGE");
   }
   ++used;return true;
 }
 bool ohm(const char* s,double v){
   if(!Precision::bounded(v)||v<0)return fail("RESISTANCE RESULT RANGE");
   return v>=1e6?num(s,v/1e6,"Mohm"):v>=1e3?num(s,v/1e3,"kohm"):num(s,v,"ohm");
 }
 bool cap(double v){
   if(!Precision::bounded(v)||v<=0)return fail("CAP RESULT RANGE");
   if(v>=1)return num("C",v,"F");
   const int k=v>=.001?3:v>=1e-6?2:v>=1e-9?1:0;
   return num("C",v/scales[2][k],units[2][k]);
 }
 bool time(const char* s,double v){
   if(!Precision::bounded(v)||v<0)return fail("TIME RESULT RANGE");
   return v>=1||v==0?num(s,v,"s"):v>=.001?num(s,v*1e3,"ms"):num(s,v*1e6,"us");
 }
};
void resetAdvancedOutput(){
 n=page=0; detail=false;
 memset(results,0,sizeof results); memset(raw,0,sizeof raw); memset(numeric,0,sizeof numeric);
 for(size_t i=0;i<outputCapacity;++i)labels[i]=suffix[i]=nullptr;
}
// Reject before saving the draft; after saveCap succeeds, only fixed-size copies remain.
bool commitAdvancedOutput(const PendingOutput& pending,bool saveUiDraft){
 if(error)return false;
 if(pending.failure){error=pending.failure;return false;}
 if(!pending.used||pending.used>outputCapacity){error="INVALID OUTPUT";return false;}
 for(size_t i=0;i<pending.used;++i){
   const auto& r=pending.rows[i];
   if(!terminated(r.text)||(r.isNumeric&&(!terminated(r.label)||!terminated(r.unit)||!Precision::bounded(r.value)))){
     error="INVALID OUTPUT ROW";return false;
   }
 }
 if(saveUiDraft&&app==6&&!saveCap()){error="CAP SAVE FAILED";return false;}
 resetAdvancedOutput();
 for(size_t i=0;i<pending.used;++i){
   const auto& r=pending.rows[i];
   memcpy(results[i],r.text,sizeof r.text); raw[i]=r.value;
   memcpy(advancedLabels[i],r.label,sizeof r.label);
   memcpy(advancedUnits[i],r.unit,sizeof r.unit);
   labels[i]=r.isNumeric?advancedLabels[i]:nullptr;
   suffix[i]=r.isNumeric?advancedUnits[i]:nullptr; numeric[i]=r.isNumeric;
 }
 n=static_cast<int>(pending.used);
 return true;
}
bool outputSlot(){if(error)return false;if(n>=0&&size_t(n)<outputCapacity)return true;error="OUTPUT CAPACITY";return false;}
void line(const char* s){if(outputSlot()){numeric[n]=false;snprintf(results[n++],sizeof results[0],"%s",s);}}
void num(const char* s,double v,const char* u){
 if(error)return;
 if(!(app>=11&&app<=15?Lab::Detail::finite(v):Precision::bounded(v))){error="RESULT OUT OF RANGE";return;}
 if(outputSlot()){numeric[n]=true;raw[n]=v;labels[n]=s;suffix[n]=u;snprintf(results[n++],sizeof results[0],"%s %.5g %s",s,v,u);}
}
void ohm(const char* s,double v){if((app==6||app==7||app==10)&&!Precision::bounded(v)){if(!error)error="RESULT OUT OF RANGE";return;}if(v>=1e6)num(s,v/1e6,"Mohm");else if(v>=1e3)num(s,v/1e3,"kohm");else num(s,v,"ohm");}
void time(const char* s,double v){if(v>=1)num(s,v,"s");else if(v>=.001)num(s,v*1e3,"ms");else num(s,v*1e6,"us");}
void freq(double v){if(v>=1e6)num("Freq",v/1e6,"MHz");else if(v>=1e3)num("Freq",v/1e3,"kHz");else num("Freq",v,"Hz");}
void cap(double v){if(app==6&&!Precision::bounded(v)){if(!error)error="RESULT OUT OF RANGE";return;}if(v>=1){num("C",v,"F");return;}int k=v>=.001?3:v>=1e-6?2:v>=1e-9?1:0;num("C",v/scales[2][k],units[2][k]);}
void show(Wave w){freq(w.hz);time("Period",w.period);time("HIGH",w.high);time("LOW",w.low);num("Duty",w.duty,"%");}
constexpr size_t capCapacity=sizeof capData/sizeof *capData;
constexpr size_t capFields=sizeof *capData/sizeof **capData;
static_assert(capCapacity==sizeof capUnit/sizeof *capUnit &&
 capFields==sizeof *capUnit/sizeof **capUnit && capFields==4 &&
 sizeof data[0]==sizeof capData[0][0] &&
 sizeof data>=sizeof capData[0] && sizeof unit>=sizeof capUnit[0],"Capacitor bank layout");
bool validCapSelection(){return capCount>0 && size_t(capCount)<=capCapacity && component>=0 && component<capCount;}
constexpr bool validCapValue(size_t index,double value){
 return index<capFields&&Precision::bounded(value)&&value>=0&&(index>=2||value>0)&&(index!=2||value<100);
}
bool parseCapValue(const char (&text)[sizeof data[0]],size_t index,size_t u,double& value){
 if(index>=capFields||!terminated(text))return false;
 const auto& field=forms[6][0].f[index];
 if(!validUnit(field.kind,u)||!TemperatureMath::parse(text,value)||
    value<0||value>1e12||(value!=0&&value<1e-12)||!Precision::scale(value,scales[field.kind][u]))return false;
 return validCapValue(index,value);
}
bool saveCap(){if(!validCapSelection())return false;for(size_t i=0;i<capFields;++i){double value=0;if(!terminated(data[i])||!validUnit(forms[6][0].f[i].kind,unit[i])||(data[i][0]&&!parseCapValue(data[i],i,unit[i],value)))return false;}memcpy(capData[component],data,sizeof capData[0]);memcpy(capUnit[component],unit,sizeof capUnit[0]);return true;}
void loadCap(){if(!validCapSelection())return;memcpy(data,capData[component],sizeof capData[0]);memcpy(unit,capUnit[component],sizeof capUnit[0]);}
#include "advanced_toolkit_calc.inc"
const char* const lcTypes[]={"IDEAL LC","SERIES RLC","PARALLEL RLC"};
const char* const rectTypes[]={"HALF WAVE","FULL WAVE CT","BRIDGE"};
#include "lab_calc.inc"
#include "engineering_calc.inc"
void calculate(){
 const bool transactional=app==6||app==7||app==8||app==10;
 double x[16]{};if(!transactional)page=n=0;error=nullptr;
 if(app<0||size_t(app)>=sizeof counts/sizeof *counts||mode<0||mode>=counts[app]){error="UNSUPPORTED APP/MODE";return;}
 const int used=fields();
 if(used<0||size_t(used)>sizeof x/sizeof *x||size_t(used)>sizeof data/sizeof *data||size_t(used)>sizeof unit/sizeof *unit||used>std::numeric_limits<uint32_t>::digits){error="INVALID FORM SIZE";return;}
 uint32_t provided=0;
 for(int j=0;j<used;++j){auto f=field(j);
  if(!terminated(data[j])){error="UNTERMINATED INPUT";return;}
  if(!*data[j]){if(f.optional)continue;error="REQUIRED FIELD EMPTY";return;}
  provided|=uint32_t(1)<<j;
  if(!validUnit(f.kind,unit[j])){error="INVALID UNIT";return;}
  if(app==6&&size_t(j)<capFields){if(!parseCapValue(data[j],j,unit[j],x[j])){error="CHECK CAP FIELD";return;}continue;}
  bool signedTemp=(app==16&&((mode==5&&j==3)||(mode==6&&j==4)))||(app==21&&mode==5&&(j==9||j==10))||(app==19&&mode>=4)||(app==20&&j==4)||(app==4&&(j==3||j==6))||app==12||(app==13&&mode==1&&j==8)||(app==15&&(j==0||(mode==1?j==4:j==5)));
  bool zero=(app==3&&mode&&j==0)||(app==4&&j>=4)||(app==5&&(mode==2||j==1));
  if(app>=6)zero=true;
  if(!TemperatureMath::parse(data[j],x[j])||fabs(x[j])>1e12||(!(signedTemp||(app==7&&(j==4||(mode&&j==3))))&&(x[j]<0||(!zero&&!x[j])))||(x[j]&&fabs(x[j])<1e-12)){error="CHECK FIELD VALUES";return;}
  if(app>=11&&app<=15){const double v=x[j]*scales[f.kind][unit[j]];if(!Lab::Detail::finite(v)||(x[j]!=0&&v==0)){error="UNIT RANGE ERROR";return;}x[j]=v;}
  else if(!Precision::scale(x[j],scales[f.kind][unit[j]])){error="UNIT RANGE ERROR";return;}
 }
 if(app>=16){engineering(x);if(error)n=0;return;}
 if(app>=11){labCalculateChecked(x,sizeof x/sizeof *x,provided);return;}
 if(app>=6){runAdvanced(x,used,true,&provided);return;}
 double a=x[0],b=x[1],c=x[2],d=x[3];
 switch(app){
 case 0:
  num("Vin",a,"V");
  if(mode){if(b>=a){error="TARGET BELOW VIN";break;}num("Target",b,"V");num("R1/R2",(a-b)/b,"");num("Vout/Vin",100*b/a,"%");break;}
  {double ideal=divider(a,b,c),out=divider(a,b,c,d);ohm("R1",b);ohm("R2",c);num("No load",ideal,"V");if(d){ohm("Load",d);num("Loaded",out,"V");num("Load loss",ideal-out,"V");}num("Drop R1",a-out,"V");num("Drop R2",out,"V");num("Vout/Vin",100*out/a,"%");}break;
 case 1:{double rr=mode==1?rc(a,b):mode==2?b:a,cc=mode==2?rc(a,b):b;
  line(topology?"HIGH-PASS":"LOW-PASS");ohm("R",rr);cap(cc);freq(rc(rr,cc));time("Tau",rr*cc);line("1st order RC: fc at");line("-3 dB vs passband");break;}
 case 2:
  if(mode<2){double cc=mode?1.44/((a+2*b)*c):c;ohm("RA",a);ohm("RB",b);cap(cc);show(astable(a,b,cc));}
  else{double rr=mode==3?a/(1.1*b):mode==4?b:a,cc=mode==4?a/(1.1*b):b;ohm("R",rr);cap(cc);time("Pulse",mono(rr,cc));}
  line("Standard 555 only");break;
 case 3:{
  line(topology?"PNP: VCC/BE/CE neg":"NPN: VCC/BE/CE pos");line("I shown as magnitude");double sign=topology?-1:1;
  if(mode){auto z=analyze(a,b,c,d,x[4]);line(z.state==0?"CUTOFF":z.state==1?"ACTIVE":"SATURATION");num("IB",z.ib*1000,"mA");num("IC",z.ic*1000,"mA");num("VCE",sign*z.vce,"V");line("VCEsat ~ 0.2 V");}
  else{if(a<=d||a<=x[4]||x[4]<.2||(x[5]&&x[5]>c)){error="CHECK V / FORCED BETA";break;}double ib=base(b/1000,x[5]?x[5]:c),rcdrop=a-x[4],rbdrop=a-d;num("IB",ib*1000,"mA");ohm("RB",rbdrop/ib);ohm("RC",rcdrop/(b/1000));num("RB drop",sign*rbdrop,"V");num("RC drop",sign*rcdrop,"V");num("RB power",rbdrop*ib,"W");num("RC power",rcdrop*b/1000,"W");if(x[5]){line("Forced beta drive");line("VCE target not assured");}}
  line("Model; check datasheet");break;}
 case 4:{if(a<=b){error="VIN MUST EXCEED VOUT";break;}double p=diss(a,b,c/1000);num("Vin",a,"V");num("Vout",b,"V");num("Load",c,"mA");num("Drop",a-b,"V");num("Load P",b*c/1000,"W");num("Heat",p,"W");num("Ideal eff",efficiency(a,b),"%");
  if(!*data[4])line("Dropout unknown");else if(!dropoutMet(a,b,x[4]))line("WARN: dropout unmet");else line("Dropout met nominally");
  if(*data[3]&&x[5]>0){double tj=junction(d,p,x[5]);num("Est Tj",tj,"C");if(*data[6])line(tj>=x[6]?"WARN: Tj at/over limit":"Tj below entered limit");else line("Tj limit unknown");}else line("Tj not established");
  if(*data[3]&&*data[6]&&x[7]>0&&*data[8]){double s=sink(x[6],d,p,x[7],x[8]);if(s>0)num("Sink max",s,"C/W");else line("No feasible sink");}else line("Sink data incomplete");line("Linear; not switching");line("Verify specs + margin");break;}
 case 5:{if((mode!=2&&b>100)||(mode==2&&a+b<=0)||(*data[2]&&(c<1||c>24||floor(c)!=c))){error="CHECK TIMES/DUTY/BITS";break;}if(mode==2)show(wave(a,b));else{double p=mode?a:1/a;show({1/p,p,p*b/100,p*(1-b/100),b});}if(*data[2]){char s[22];snprintf(s,sizeof s,"Levels %d",levels(int(c)));line(s);}line("Math only; no output");break;}
 }
 if(error)n=0;
}
const char* keyName(int j){static const char* extra[]={"-","DEL","AC","OK"};return j<11?keyboard[0].keys[j]:extra[j-11];}
bool validMenuMode(){
 return app>=0&&size_t(app)<std::extent<decltype(counts)>::value&&mode>=0&&mode<counts[app];
}
bool input(int i){
 if(!validMenuMode()){error="UNSUPPORTED APP/MODE";return i==3;}
 if(app==6&&!validCapSelection()){error="INVALID CAP SELECTION";return i==3;}
 if(editing>=0){if(editing>=fields()||size_t(editing)>=sizeof data/sizeof *data||key<0||key>=15||!terminated(draft)){editing=-1;error="INVALID EDIT STATE";return false;}if(i==3)editing=-1;else if(i==2){auto s=keyName(key);size_t l=strlen(draft);if(key==14){strcpy(data[editing],draft);editing=-1;}else if(key==13)draft[0]=0;else if(key==12){if(l)draft[l-1]=0;}else if(l<15&&(*s!='-'||!l)&&(*s!='.'||!strchr(draft,'.'))){draft[l]=*s;draft[l+1]=0;}}else key=(key+15+(i==0?-1:i==1?1:i==4?-4:4))%15;return false;}
 if(app==9){if(i==3)return true;if(i==0||i==1){gateIndex=(gateIndex+(i==0?6:1))%7;}if(i==2)logicBits^=2;if(i==4&&gateIndex!=2)logicBits^=1;if(i==5)logicBits=0;return false;}
 if(n&&!error){if(i==4)detail=!detail;else if(i==3)resetAdvancedOutput();else if(i==0&&page)page-=4;else if(i==1&&page+4<n)page+=4;else if(i==5)clear();return false;}
 if(i==3)return true;
 // Leaving an error view must not make the retained result current again.
 if(error&&n)resetAdvancedOutput();
 int calc=prefix()+fields(),f=row-prefix();
 if(i<2){row=(row+calc+2+(i==0?-1:1))%(calc+2);error=nullptr;}
 if(i==4&&f>=0&&f<fields()){int k=field(f).kind;if(k)unit[f]=(unit[f]+1)%(k==11?5:k==2||k==10||k==12?4:(k>=5&&k<=8)||k>=13?2:3);error=nullptr;}
 if(app==6&&row==0&&(i==4||i==5)){if(i==4&&!saveCap()){error="CAP DRAFT INVALID";return false;}if(i==4){if(component+1==capCount&&size_t(capCount)<capCapacity)++capCount;component=(component+1)%capCount;}else if(capCount>1){for(int j=component;j<capCount-1;++j){memcpy(capData[j],capData[j+1],sizeof capData[j]);memcpy(capUnit[j],capUnit[j+1],sizeof capUnit[j]);}--capCount;memset(capData[capCount],0,sizeof capData[0]);memset(capUnit[capCount],0,sizeof capUnit[0]);if(component>=capCount)--component;}loadCap();error=nullptr;return false;}
 if(i==2){error=nullptr;if(row==calc)calculate();else if(row>calc)clear();else if(f<0){if(!row&&prefix()==2)topology=app==6?(saveCap()?(component=(component+1)%capCount,loadCap(),0):(error="CAP DRAFT INVALID",0)):app==8?(topology+1)%4:app==11||app==14?(topology+1)%3:!topology;else{mode=(mode+1)%counts[app];if(app<6)clear();else if(app!=6){memset(data,0,sizeof data);memset(unit,0,sizeof unit);row=0;}}}else{if(!terminated(data[f])){error="UNTERMINATED INPUT";return false;}editing=f;key=0;memcpy(draft,data[f],sizeof draft);}}
 return false;
}
void draw(){
 if(!validMenuMode()){drawStatusBar("CHECK INPUT","MODE");textAt(2,12,"Invalid app/mode");return;}
 if(app==9){drawStatusBar(gates[gateIndex],"LOGIC");char b[22];bool a=logicBits&2,z=logicBits&1; if(gateIndex==2)snprintf(b,sizeof b,"%s: A%d Y%d",symbols[gateIndex],a,Precision::gate(gateIndex,a,z));else snprintf(b,sizeof b,"%s A%d B%d Y%d",symbols[gateIndex],a,z,Precision::gate(gateIndex,a,z));textAt(2,12,b);for(int j=0;j<(gateIndex==2?2:4);++j){if(gateIndex==2)snprintf(b,sizeof b,"%d > %d",j,Precision::gate(gateIndex,j,0));else snprintf(b,sizeof b,"%d%d > %d",j/2,j%2,Precision::gate(gateIndex,j/2,j%2));textAt(2+(j%2)*60,26+(j/2)*11,b);}drawMenuFooter("1/2 GATE 3 A 5 B 4<");return;}

 if(editing>=0){if(editing>=fields()||size_t(editing)>=std::extent<decltype(unit)>::value||!terminated(draft)){textAt(2,12,"Invalid edit state");return;}auto f=field(editing);if(!validUnit(f.kind,unit[editing])){textAt(2,12,"Invalid edit unit");return;}drawStatusBar(f.name,units[f.kind][unit[editing]]);textAt(2,11,*draft?draft:"_");for(int j=0;j<15;++j){int x=j%4*32,y=21+j/4*8;if(j==key){oled.fillRect(x,y,31,8,1);oled.setTextColor(0);}textAt(x+2,y,keyName(j));oled.setTextColor(1);}drawMenuFooter("1/2 KEY 3 OK L/R Back");return;}
 int calc=prefix()+fields();char pos[10];const bool showingResult=n&&!error;snprintf(pos,sizeof pos,"%d/%d",showingResult?page/4+1:row+1,showingResult?(n+3)/4:calc+2);
 drawStatusBar(error?"CHECK INPUT":titles[app],pos);
 if(n&&!error){for(int j=0;j<4&&page+j<n;++j){int k=page+j;if(detail&&numeric[k]){char b[22];if(snprintf(b,sizeof b,"%.10g %s",raw[k],suffix[k])>=int(sizeof b))snprintf(b,sizeof b,"%.8g %s",raw[k],suffix[k]);textAt(2,12+j*10,b);}else textAt(2,12+j*10,results[k]);}drawMenuFooter("1/2 PG 4 EDIT 5 DET");return;}
 if(error){textAt(2,12,error);drawMenuFooter("1/2 EDIT L/R Back");return;}
 char text[22];drawMenuList(row,calc+2,[&](int j)->const char*{if(j==calc)return "CALCULATE";if(j>calc)return "RESET";if(j<prefix()){if(!j&&app==6){snprintf(text,sizeof text,"Cap %d/%d +5 -6",component+1,capCount);return text;}if(!j&&app==7)return topology?"ALUMINUM":"COPPER";if(!j&&app==8)return topology>=0&&size_t(topology)<sizeof chemistry/sizeof *chemistry?chemistry[topology]:"INVALID CHEMISTRY";if(!j&&app==11)return lcTypes[topology];if(!j&&app==14)return rectTypes[topology];if(!j&&app==13)return topology?"P-CHANNEL":"N-CHANNEL";if(!j&&prefix()==2)return app==1?(topology?"HIGH-PASS":"LOW-PASS"):(topology?"PNP (magnitudes)":"NPN (magnitudes)");return form().name;}
  int k=j-prefix();auto f=field(k);if(!validUnit(f.kind,unit[k]))return "Invalid field unit";snprintf(text,sizeof text,"%s %s %.8s",f.name,units[f.kind][unit[k]],*data[k]?data[k]:f.optional?"opt":"_");return text;});drawMenuFooter("3 EDIT L/R Back 5 UNIT");
}
}
