#pragma once
namespace Soil {
using Layout::tr;
using Weather::line;using Weather::value;
const char* level(){const char* id[]={"Sangat kering","Kering","Cukup lembap","Lembap","Sangat basah"};const char* en[]={"Very dry","Dry","Moderate","Moist","Very wet"};return condition<0?"--":tr(id[condition],en[condition]);}
void draw(){
 const char* id[]={"Pantau tanah","ADC mentah","ADC tersaring","Estimasi tanah","Kondisi tanah","Tegangan ADC","Arah ADC","Filter tanah","Ambang tanah","Riwayat tanah","Diagnosis tanah"};
 const char* en[]={"Live moisture","Raw ADC","Filtered ADC","Moisture estimate","Soil condition","ADC voltage","ADC polarity","Filter settings","Soil thresholds","Moisture history","Soil diagnostics"};
 drawStatusBar(tr(id[screen],en[screen]),"");
 auto polarity=[](MoisturePolarity p){return p==ADC_LOWER_WHEN_WET?tr("ADC rendah: basah","Low ADC: wetter"):tr("ADC tinggi: basah","High ADC: wetter");};
 if(confirm){
  line(12,tr("Simpan perubahan?","Save changes?"));
  if(screen==6)line(25,polarity(pending.polarity));
  drawMenuFooter(tr("3 Ya 4 Tidak","3 Yes 4 No"));return;
 }
 const char* filters[]={tr("Tanpa filter","Filter off"),"EMA","SMA"};
 auto filterLine=[&](int y){if(!cfg.mode)line(y,filters[0]);else if(cfg.mode==1)value(y,"EMA",alpha[cfg.alpha]);else value(y,"SMA",windows[cfg.window]);};
 const bool have=isfinite(index);
 if(screen==0){char b[32];if(have)snprintf(b,sizeof b,"ADC %d  ~%.2f V",Weather::soilADC,voltage);else strcpy(b,"ADC --  V --");line(10,b);value(19,tr("Estimasi","Estimate"),index,"%");line(28,level());filterLine(37);Weather::readingState(46,2);}
 if(screen==1){value(12,"ADC",have?float(Weather::soilADC):NAN);line(25,tr("Angka analog mentah","Raw analog reading"));Weather::readingState(38,2);}
 if(screen==2){value(12,"ADC",filtered);filterLine(25);Weather::readingState(38,2);}
 if(screen==3){value(12,tr("Estimasi","Estimate"),index,"%");line(25,tr("Relatif, bukan VWC","Relative, not VWC"));Weather::readingState(38,2);}
 if(screen==4){line(12,level());if(sOK)line(24,alert<0?tr("Peringatan: kering","Dry alert"):alert>0?tr("Peringatan: basah","Wet alert"):tr("Tanpa peringatan","No alert"));else Weather::readingState(24,2);line(37,tr("Bukan panduan siram","Not watering advice"));}
 if(screen==5){value(11,"ADC",have?float(Weather::soilADC):NAN);value(22,"~",have?voltage:NAN," V");Weather::readingState(38,2);}
 if(screen==6){line(12,polarity(cfg.polarity));line(25,tr("3 Balik arah","3 Reverse polarity"));line(38,tr("Tanpa kalibrasi","No calibration"));}
 if(screen==7){const char* labels[]={tr("Jenis filter","Filter type"),"EMA alpha",tr("Jumlah sampel SMA","SMA samples"),tr("Interval riwayat","History interval")};line(12,labels[setting]);if(!setting)line(26,filters[cfg.mode]);else value(26,"=",setting==1?alpha[cfg.alpha]:setting==2?windows[cfg.window]:intervals[cfg.interval],setting==3?" s":"");}
 if(screen==8){line(12,setting<4?tr("Batas kategori 1-4","Category limit 1-4"):setting==4?tr("Peringatan kering","Dry alert"):setting==5?tr("Peringatan basah","Wet alert"):tr("Jarak lepas alarm","Alert hysteresis"));value(26,"%",setting<4?cfg.edge[setting]:setting==4?cfg.low:setting==5?cfg.high:cfg.hys);if(setting<4)value(37,tr("Batas #","Limit #"),setting+1);}
 if(screen==9){const unsigned hours[]={1,3,6,12,24};unsigned span=hours[range]*3600000UL,now=millis();const auto &h=range==0&&recent.count&&now-recent.get(recent.count-1).time>=span?recent:daily.count?daily:recent;
 value(11,series==0?"ADC":series==1?tr("Filter","Filtered"):tr("Indeks","Index"),hours[range]," h");bool any=false;
 for(unsigned i=0;i<h.count;++i){const auto&r=h.get(i);unsigned age=now-r.time;if(age>span)break;if(series==2&&r.percent==255)continue;unsigned v=series==0?r.raw:series==1?r.filtered:r.percent;oled.drawPixel(125-uint64_t(age)*123/span,46-20*v/(series==2?100:4095),1);any=true;}if(!any)line(30,tr("Belum ada data","No data yet"));}
 if(screen==10){Weather::readingState(11,2);line(22,polarity(cfg.polarity));value(33,tr("Lonjakan","Spikes"),spikes);value(44,tr("Batas ADC","ADC limit"),cfg.jump);}
 drawMenuFooter(confirm?"":screen==6?tr("1/2 Hal. 3 Balik","1/2 Page 3 Flip"):screen==9?tr("3 Data L/R Waktu","3 Data L/R Range"):screen==7||screen==8||screen==10?tr("3 Opsi L/R Ubah","3 Option L/R Edit"):tr("1/2 Hal. L/R Back","1/2 Page L/R Back"));
}
}
