#pragma once
namespace Weather {
using Layout::tr;
void line(int y,const char* s){textAt(2,y,s);}
void value(int y,const char* label,double v,const char* unit=""){
  char b[64];if(isfinite(v))snprintf(b,sizeof b,"%s %.2f%s",label,v,unit);else snprintf(b,sizeof b,"%s: --",label);line(y,b);
}
void instrument(int y,double v,const char* unit,int decimals=2){
  char b[24];if(isfinite(v))snprintf(b,sizeof b,"%.*f%s",decimals,v,unit);else strcpy(b,"N/A");
  drawInstrument(y,b);
}
const char* names[]={"Suhu udara","Kelembapan udara","Tekanan udara","Suhu chip BMP280","Perkiraan tinggi","Titik embun","Uap air per m3","Indeks tanah"};
const char* enNames[]={"Air temperature","Relative humidity","Air pressure","BMP280 chip temp","Estimated altitude","Dew point","Absolute humidity","Soil index"};
void graph(){
  const unsigned hrs[]={1,3,6,12,24};unsigned span=hrs[period]*3600000UL,now=millis();
  char b[32];snprintf(b,sizeof b,"%s %uh",Layout::english?enNames[channel]:names[channel],hrs[period]);line(10,b);
  const auto &h=cfg.interval==4?recent:daily;
  const auto &source=period==0&&recent.count&&now-recent.get(recent.count-1).time>=span?recent:h;
  const auto &data=period==0&&recent.count<1441?recent:source;
  float minv[124],maxv[124],lo=INFINITY,hi=-INFINITY;
  for(int x=0;x<124;++x){minv[x]=INFINITY;maxv[x]=-INFINITY;}
  unsigned oldest=0;
  for(unsigned i=0;i<data.count;++i){const auto &s=data.get(i);unsigned age=now-s.time;if(age>span)break;float v=s.v[channel];if(!isfinite(v))continue;oldest=age;unsigned x=123-uint64_t(age)*123/span;minv[x]=min(minv[x],v);maxv[x]=max(maxv[x],v);lo=min(lo,v);hi=max(hi,v);}
  if(!isfinite(lo)){line(30,tr("Belum ada data","No data yet"));return;}
  for(int x=0;x<124;++x)if(isfinite(minv[x])){int y=hi==lo?0:20*(hi-maxv[x])/(hi-lo);int bottom=hi==lo?0:20*(hi-minv[x])/(hi-lo);oled.drawFastVLine(2+x,20+y,1+bottom-y,1);}
  snprintf(b,sizeof b,"%.1f..%.1f %lum",lo,hi,(unsigned long)(oldest/60000));line(44,b);
}
void healthLine(int y,unsigned i){
  using namespace SensorHealth;
  const auto &s=sensors[i];char b[30];
  snprintf(b,sizeof b,"%s %s%s",names[i],s.status(millis()),s.seen&&!s.fresh()&&s.failures!=1?" *":"");line(y,b);
}
void readingState(int y,unsigned i){
  const auto &s=SensorHealth::sensors[i];char b[30];
  snprintf(b,sizeof b,"%s%s",s.status(millis()),s.seen&&!s.fresh()&&strcmp(s.status(millis()),"LAST")?" / LAST":"");line(y,b);
}
void drawWeatherDashboard(){
  const char* id[]={"Ringkasan lingkungan","Suhu udara","Kelembapan udara","Tekanan udara","Perkiraan ketinggian","Titik embun","Kelembapan absolut","Rincian BMP280","Rincian AHT20","Kelembapan tanah","Kalibrasi sensor","Setelan ketinggian","Filter pembacaan","Riwayat pengukuran","Pemeriksaan sensor","Pengaturan sensor"};
  const char* en[]={"Environment overview","Temperature","Relative Humidity","Barometric Pressure","Estimated altitude","Dew point","Absolute humidity","BMP280 details","AHT20 details","Soil moisture","Sensor calibration","Altitude settings","Signal Processing","Data history","Sensor diagnostics","Sensor settings"};
  drawStatusBar(view==14?"SENSOR DIAGNOSTICS":tr(id[view],en[view]),"");
  const auto metrics=liveAirMetrics();
  const char* temp=cfg.temp?" F":" C";
  auto t=[](double x){return cfg.temp?fahrenheit(x):x;};
  const char* pu[]={" hPa"," Pa"," mbar"};float scale=cfg.press==1?100:1;
  const char* filter[]={tr("Tanpa filter","Filter off"),"EMA",tr("Rata-rata bergerak","Moving average")};
  if(section){
    if(view==13){graph();drawMenuFooter(tr("1/2 Data L/R Waktu","1/2 Data L/R Range"));return;}
    if(confirm){if(view==10&&option==6)line(13,tr("Reset semua kalibrasi?","Reset all calibrations?"));else value(13,view==11?"P0":"Preview",preview,view==11?" hPa":"");line(29,tr("Simpan perubahan?","Save changes?"));drawMenuFooter(tr("3 Ya 4 Tidak","3 Yes 4 No"));return;}
    if(section==2){const char* fields[]={"X1 Sensor","Y1 Referensi","X2 Sensor","Y2 Referensi"};line(11,view==11?(field?tr("Tekanan lokal hPa","Local pressure hPa"):tr("Tinggi diketahui m","Known altitude m")):option<3?"Offset":fields[field]);value(21,entered[field]?"=":"?",form[field]);const float steps[]={.01,.1,1,10,100};value(31,tr("Langkah","Step"),steps[precision]);line(43,notice);drawMenuFooter(tr("1 Skala 2 Isian 3 OK","1 Step 2 Field 3 OK"));return;}
    if(view==10){const char* labels[]={"Koreksi suhu","Koreksi RH","Koreksi tekanan","Dua titik suhu","Dua titik RH","Dua titik tekanan","Reset kalibrasi"};line(12,labels[option]);if(option<3)value(23,"Offset",cfg.cal[option].offset,option==0?" C":option==1?" %RH":" hPa"); }
    if(view==11){line(12,tr("Isi tinggi dan tekanan","Enter height & pressure"));line(23,tr("dari lokasi yang sama.","from the same location."));}
    if(view==12){line(12,option==0?filter[cfg.mode]:option==1?"EMA alpha":tr("Jumlah sampel","Sample count"));if(option)value(25,"=",option==1?alphas[cfg.alpha]:windows[cfg.window]);}
    if(view==15){const char* labels[]={tr("Satuan suhu","Temperature unit"),tr("Satuan tekanan","Pressure unit"),tr("Satuan tinggi","Altitude unit"),tr("Jarak waktu riwayat","History interval"),tr("Tekanan acuan","Reference pressure"),tr("Batas lonjakan sampel","Sample jump limit")};line(12,labels[option]);if(option<3)line(25,option==0?temp:option==1?pu[cfg.press]:cfg.feet?"ft":"m");else value(25,"=",option==3?intervals[cfg.interval]:option==4?cfg.ref:cfg.jump,option==4?" hPa":option==3?" s":"");}
    line(44,notice);drawMenuFooter(view==11?tr("3 Isi L/R Back","3 Edit L/R Back"):tr("1/2 Pilih 3 Ubah","1/2 Pick 3 Change"));return;
  }
  if(detail&&view>0&&view<10){
    if(view==1){value(12,"BMP280",bOK?t(bt):NAN,temp);line(25,tr("Suhu internal chip.","Internal chip temp."));}
    else if(view==4){line(12,tr("Estimasi barometrik.","Barometric estimate."));line(24,tr("Tekanan yang berubah","Pressure changes"));line(36,tr("mengubah hasil tinggi.","affect the estimate."));}
    else if(view==9){line(12,tr("Indeks relatif tanah.","Relative soil index."));line(24,tr("Bukan kadar air (VWC).","Not water content."));line(36,tr("Skala ADC 0-4095","ADC scale 0-4095"));}
    else if(view==5||view==6){line(12,view==5?tr("Suhu awal pengembunan","Condensation starts"):tr("Uap air tiap meter kubik","Water per cubic meter"));value(25,tr("Udara","Air"),freshAir()?t(corrected[0]):NAN,temp);value(36,"RH",freshAir()?corrected[1]:NAN,"%");}
    else if(view==2||view==3){int j=view-1;const char* unit=view==2?"%RH":pu[cfg.press];value(12,tr("Mentah","Raw"),raw[j]*(view==3?scale:1),unit);if(view==3)value(24,"P0",cfg.ref," hPa");else value(24,tr("Embun","Dew"),t(metrics.dew),temp);line(36,filter[cfg.mode]);}
    else line(13,filter[cfg.mode]);
  }else if(view==0&&detail){for(unsigned i=0;i<3;++i)healthLine(12+10*i,i);line(44,"* Last valid reading");}
  else if(view==0){
    instrument(10,aOK?t(air):NAN,temp,1);
    oled.drawFastHLine(2,27,124,1);
    value(29,aOK&&!SensorHealth::sensors[0].fresh()?"RH*":"RH",aOK?rh:NAN,"%");
    value(37,bOK&&!SensorHealth::sensors[1].fresh()?"P*":"P",bOK?pressure*scale:NAN,pu[cfg.press]);
    char soil[22];if(isfinite(soilIndex))snprintf(soil,sizeof soil,"Soil%s ~%.0f%%",SensorHealth::sensors[2].fresh()?"":"*",soilIndex);else strcpy(soil,"Soil --");
    char row[24];snprintf(row,sizeof row,"%s | %s",soil,
      SensorHealth::sensors[0].fresh()&&SensorHealth::sensors[1].fresh()&&SensorHealth::sensors[2].fresh()?"OK":"* LAST");line(45,row);
  }
  else if(view<=3){
    int j=view-1;const char* unit=j==0?temp:j==1?"%RH":pu[cfg.press];
    auto cv=[&](float x){return j==0?t(x):j==2?x*scale:x;};
    instrument(11,(j==2?bOK:aOK)?cv(j==0?air:j==1?rh:pressure):NAN,unit,j==2?2:1);
    if(j==1&&aOK&&isfinite(rh)){
      oled.drawRect(2,29,62,5,1);oled.fillRect(3,30,int(constrain(rh,0.f,100.f)*0.6f),3,1);
      oled.drawTriangle(80,28,77,33,83,33,1);oled.drawFastHLine(78,34,5,1);
    }else value(28,tr("Mentah","Raw"),cv(raw[j]),unit);
    value(36,tr("Koreksi","Adjusted"),cv(corrected[j]),unit);
    readingState(44,j==2?1:0);
  }
  else if(view==4){instrument(11,bOK?height*(cfg.feet?3.28084:1):NAN,cfg.feet?" ft":" m");value(28,"P",bOK?pressure:NAN," hPa");value(36,"P0",cfg.ref," hPa");line(44,cfg.refSet?tr("Acuan pengguna","User reference"):tr("Estimasi: P0 standar","Estimate: default P0"));}
  else if(view<=6){instrument(11,view==5?metrics.dew:metrics.absolute,view==5?" C":" g/m3");value(28,"AHT20",freshAir()?t(air):NAN,temp);value(36,"RH",freshAir()?rh:NAN,"%RH");line(44,liveAirStatus());}
  else if(view==7||view==8){char addr[16];unsigned device=view==7?bmpAddr:0x38;if(device)snprintf(addr,sizeof addr,"I2C 0x%02X",device);else strcpy(addr,"I2C --");line(11,addr);value(22,view==7?tr("Suhu internal","Internal temp"):tr("Suhu udara","Air temp"),view==7?(bOK?t(bt):NAN):(aOK?t(air):NAN),temp);value(33,view==7?"P":"RH",view==7?(bOK?pressure:NAN):(aOK?rh:NAN),view==7?" hPa":"%RH");readingState(44,view==7?1:0);}
  else if(view==9){value(12,"ADC",SensorHealth::sensors[2].seen?float(soilADC):NAN);value(24,tr("Estimasi","Estimate"),soilIndex,"%");readingState(37,2);}
  else if(view==14){
    using namespace SensorHealth;
    if(!detail){for(unsigned i=0;i<3;++i)healthLine(11+10*i,i);line(43,"OK/L/R Detail");}
    else if(detail<=3){unsigned i=detail-1;const auto &s=sensors[i];char b[32];healthLine(11,i);
      snprintf(b,sizeof b,"%s F:%u",fault(s.error),s.failures);line(21,b);
      if(s.seen)snprintf(b,sizeof b,"Age:%lus Retry:%u",(unsigned long)((millis()-s.last)/1000),s.retries);
      else snprintf(b,sizeof b,"No data Retry:%u",s.retries);line(31,b);
      if(i<2)snprintf(b,sizeof b,"I2C:%d %s",bus[i],!digitalRead(SDA_PIN)||!digitalRead(SCL_PIN)?"LINE LOW":"Lines high");
      else snprintf(b,sizeof b,"ADC:%d",adc);line(41,b);
    }else {line(11,"Last transitions");for(unsigned j=0;j<3&&j<count;++j){const auto &e=events[(head+15-j)%16];char b[32];snprintf(b,sizeof b,"%lus %s %d",(unsigned long)(e.at/1000),names[e.sensor],e.code);line(21+9*j,b);}}
  }else line(21,tr("3 Buka menu","3 Open menu"));
  if(view==4&&!detail&&!SensorHealth::sensors[1].fresh()){oled.fillRect(0,44,128,8,0);readingState(44,1);}
  drawMenuFooter(((view<10&&view!=9)||view==14)?tr("1/2 Hal. L/R Rinci","1/2 Page L/R Detail"):tr("1/2 Hal. 3 Buka","1/2 Page 3 Open"));
}
}
#include "smart_soil_views.h"
void drawEnvironmentUI(){if(Soil::opened)Soil::draw();else Weather::drawWeatherDashboard();}
