#pragma once
namespace HardwareDiag {
inline int view=-1,selection=0,detail=0;
inline int pageCount(){return view==0?3:view==1?6:2;}
inline void normalize(){if(view< -1||view>2)view=-1;if(selection<0||selection>2)selection=0;if(detail<0||detail>=pageCount())detail=0;}
inline bool input(int b){
 using namespace Buttons;
 normalize();if(b<Up||b>Right)return false;
 if(view<0){if(b==Up||b==Down)selection=(selection+(b==Down?1:2))%3;if(b==Ok){view=selection;detail=0;}return b==Back;}
 if(b==Back){stopADC(millis());view=-1;return false;}
 const int pages=pageCount();
 if(b==Up||b==Down)detail=(detail+(b==Down?1:pages-1))%pages;
 if(view==0&&detail==2){int d=b==Left?-1:1;if(b==Ok)audio=!audio;if(b==Left||b==Right)warning=warning==0?(d>0?25:0):warning==25&&d<0?0:constrain(int(warning)+d,25,critical?min(95,int(critical)-1):95);}
 if(view==0&&detail==1){int d=b==Left?-1:1;if(b==Ok){interval=safeInterval(interval);interval=interval==10000?1000:interval+1000;}int low=max(26,int(warning)+1);if(b==Left||b==Right)critical=critical==0?(d>0?low:0):critical==low&&d<0?0:constrain(int(critical)+d,low,98);}
 if(view==1){if(b==Ok){if(adcRun)stopADC(millis());else if(SoilADC::enabled){clearADC();adcRun=true;}}if(b==Left&&detail!=3){adcRun=false;clearADC();}if(detail==3&&b==Right&&!adcRun){clearADC();noise=nextTolerance(noise);}}
 return false;
}
inline const char* runStatus(){
 if(!SoilADC::enabled)return "ADC UNAVAILABLE";
 if(adcTimeout)return "ADC TIMEOUT";
 if(diagnosticBatch.count&&elapsed(millis(),diagnosticAt,500))return "ADC DATA STALE";
 if(diagnosticBatch.invalid)return "ADC INVALID";
 if(diagnosticBatch.rails)return "ADC RAIL / CLIP";
 if(diagnosticBatch.count&&(nearRail(diagnosticBatch.lo)||nearRail(diagnosticBatch.hi)))return "ADC NEAR RAIL";
 if(diagnosticBatch.count&&!diagnosticOK)return "ADC UNSTABLE";
 if(adcRun)return adcTotal?"ADC RUNNING":"WAITING FOR ADC";
 return adcComplete?"ADC COMPLETE":adcTotal?"ADC STOPPED":"ADC READY";
}
inline const char* sensorStatus(unsigned i){const auto& s=SensorHealth::sensors[i];return s.fresh()?"FRESH":s.failures?"READ ERROR":s.seen?"STALE":"NOT TESTED";}
inline void draw(){normalize();using PlantEngine::line;using PlantEngine::val;
 if(view<0){drawStatusBar("S3 HW DIAGNOSTICS","");drawMenuList(selection,3,[](int i){constexpr const char* names[]={"Chip temperature","ADC signal","Hardware dashboard"};return names[i];});NavHint::menu();return;}
 const char* titles[]={"ESP32 CHIP MONITOR","ADC SIGNAL (SOIL)","HARDWARE DASHBOARD"};drawStatusBar(titles[view],"");
 const char* footer="UP/DOWN PAGE BACK";
 if(view==0){if(detail==0){line(13,chipStatus());val(24,"Chip",tempFresh(millis())?current:NAN,"C");val(35,"Min",temp.n?temp.lo:NAN,"C");val(46,"Max",temp.n?temp.hi:NAN,"C");}
 else if(detail==1){val(13,"Average",temp.n?temp.mean:NAN,"C");const char* trends[]={"STABLE","COOLING","HEATING","RAPID HEATING"};line(24,tempFresh(millis())&&trend>=0&&trend<4?trends[trend]:"INSUFFICIENT DATA");val(35,"Interval",interval/1000.,"s");if(critical)val(46,"Critical",critical,"C");else line(46,"Critical: OFF");footer="OK INT L/R CRIT BACK";}
 else{line(13,"Silicon, not ambient");if(warning)val(24,"Warning",warning,"C");else line(24,"Warning: OFF");line(35,audio?"Audio: ON":"Audio: OFF");val(46,"Read failures",tempErrors);footer="OK AUDIO L/R +/- BACK";}}
 if(view==1){footer="OK RUN/STOP L CLEAR";
 const auto& batch=diagnosticBatch;
 if(detail==0){line(13,runStatus());val(24,"Raw",batch.raw<0?NAN:batch.raw);val(35,"Avg16",batch.mean()<0?NAN:batch.mean());val(46,"Age ms",batch.count?double(millis()-diagnosticAt):NAN);}
 if(detail==1){line(13,runStatus());val(24,"Min",batch.count>batch.invalid?batch.lo:NAN);val(35,"Max",batch.count>batch.invalid?batch.hi:NAN);val(46,"Rails /16",batch.count?batch.rails:NAN);}
 if(detail==2){line(13,Advanced::profileError?"PROFILE INVALID":Advanced::calibrated()?"PROFILE VERIFIED":"NO VALID PROFILE");val(24,"Dry",Advanced::calibrated()?Advanced::cfg.dry:NAN);val(35,"Wet",Advanced::calibrated()?Advanced::cfg.wet:NAN);const float x=Advanced::reading(3);if(!isfinite(x)&&Advanced::calibrated())line(46,"SOIL DATA UNAVAILABLE");else val(46,"Relative",x,"%");}
 if(detail==3){val(13,"GPIO",SOIL_PIN);line(24,"12-bit / ADC_11db");val(35,"Diag spread",noise);val(46,"Last OK uptime",diagnosticOK?diagnosticOKAt/1000.f:NAN,"s");footer="OK RUN/STOP R SPREAD";}
 if(detail==4){val(13,"Samples",adcTotal);val(24,"Invalid",adcBad);val(35,"Near rail",adcNear);val(46,"Rail hits",adcRails);}
 if(detail==5){val(13,"Run mean",adcStats.n?adcStats.mean:NAN);val(24,"Median last64",median());val(35,"Run ms",adcTotal||adcTimeout?double(adcDuration):NAN);val(46,"Unstable batches",adcUnstable);}}

 if(view==2){if(detail==0){line(13,chipStatus());line(24,runStatus());line(35,tempFresh(millis())&&thermal==2?"OVERALL: CRITICAL":(tempFresh(millis())&&thermal)||!tempFresh(millis())||adcBad||adcNear||adcUnstable||adcTimeout||SensorHealth::sensors[0].failures||SensorHealth::sensors[1].failures?"OVERALL: CHECK":"OVERALL: INCOMPLETE");line(46,Advanced::calibrated()?"SOIL PROFILE VERIFIED":"NO VALID SOIL PROFILE");}
 else{char msg[26];snprintf(msg,sizeof msg,"AHT: %s",sensorStatus(0));line(13,msg);snprintf(msg,sizeof msg,"BMP: %s",sensorStatus(1));line(24,msg);line(35,"OLED PIXELS: NOT TESTED");line(46,"BUS: NOT FULLY TESTED");}}
 drawMenuFooter(footer);
}
}
