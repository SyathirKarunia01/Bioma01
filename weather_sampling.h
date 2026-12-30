#pragma once
// Only setup/loop own Wire, including all OLED writes. Never reset the shared bus.
namespace WeatherSampling {
using namespace SensorHealth;
int tx(uint8_t addr,uint8_t reg,int value=-1,int third=-1){
 if(!i2cLinesReleased())return -1;
 Wire.beginTransmission(addr);
 bool queued=Wire.write(reg)==1;
 if(value>=0)queued=(Wire.write(uint8_t(value))==1)&&queued;
 if(third>=0)queued=(Wire.write(uint8_t(third))==1)&&queued;
 const int e=Wire.endTransmission();
 return e?e:queued?0:DriverFailure;
}
int rx(uint8_t addr,uint8_t *data,uint8_t n,bool repeatedStart=false){
 if(!repeatedStart&&!i2cLinesReleased())return -1;
 if(Wire.requestFrom(addr,n)!=n){while(Wire.available())Wire.read();return ShortRead;}
 for(unsigned i=0;i<n;++i)data[i]=Wire.read();return 0;
}
int reg(uint8_t addr,uint8_t index,uint8_t *data,uint8_t n){
 if(!i2cLinesReleased())return -1;
 Wire.beginTransmission(addr);
 if(Wire.write(index)!=1){Wire.endTransmission();return DriverFailure;}
 const int e=Wire.endTransmission(false);
 return e?e:rx(addr,data,n,true);
}
uint32_t aNext=0,bNext=500,aStart=0,aPoll=0;
uint8_t phase=0;
// Recovery exclusively owns sampling while the normal loop is stopped.
bool diagnostic=false;
int diagnosticResult[2]={-1,-1};
void beginDiagnostic(unsigned i,uint32_t now){
 diagnostic=true;diagnosticResult[i]=-1;
 if(i==0){phase=0;aNext=now;}
 else{bmpAddr=0;bNext=now;}
}
void endDiagnostic(){diagnostic=false;phase=0;}
bool due(uint32_t now,uint32_t next){return int32_t(now-next)>=0;}
void finish(unsigned i,uint32_t now,int code){
 if(diagnostic){diagnosticResult[i]=code;return;}
 // Keep last values in RAM, but never advertise them as current after failure.
 if(code){
   if(i==0){aOK=false;}
   else bOK=false;
 }
 record(i,now,code);
 const uint32_t gap=Intelligence::schedule(i,code!=0);
 now=millis();
 (i==0?aNext:bNext)=now+gap;
}
void aht(uint32_t now){
 if(!phase&&!due(now,aNext))return;
 if(phase&&!due(now,aPoll))return;
 uint8_t d[7]{};int e=0;
 if(phase==2){
   bus[0]=e=rx(AHT,d,7);
   if(!e&&(d[0]&0x80)&&now-aStart<250){aPoll=now+20;return;}
   if(!e){
     if(d[0]&0x80)e=Busy;else if(!(d[0]&8))e=NotReady;
     else {
       uint8_t crc=0xFF;
       for(unsigned j=0;j<6;++j){crc^=d[j];for(unsigned bit=0;bit<8;++bit)crc=(crc&0x80)?(crc<<1)^0x31:crc<<1;}
       float h=((uint32_t(d[1])<<12)|(uint32_t(d[2])<<4)|(d[3]>>4))*(100.f/1048576);
       float t=((uint32_t(d[3]&15)<<16)|(uint32_t(d[4])<<8)|d[5])*(200.f/1048576)-50;
       if(crc!=d[6]||!Weather::valid(0,t)||!Weather::valid(1,h))e=BadData;
       else if(!Weather::valid(0,Weather::correctedValue(Weather::cfg.cal[0],t))||
               !Weather::valid(1,Weather::correctedValue(Weather::cfg.cal[1],h)))e=BadData;
       else if(!diagnostic){Weather::track(0,t);Weather::track(1,h);Weather::accept(0,air);Weather::accept(1,rh);aOK=true;}
     }
   }
 }else{
   bus[0]=e=rx(AHT,d,1);
   if(e==ShortRead){const int probe=probeI2C(AHT);if(probe)e=bus[0]=probe;}
   if(!e){
     if(d[0]&0x80)e=Busy;
     else if(!(d[0]&8)){
       if(phase==1)e=NotReady;
       else if(!(bus[0]=e=tx(AHT,0xBE,8,0))){phase=1;aPoll=now+100;return;}
     }else if(!(bus[0]=e=tx(AHT,0xAC,0x33,0))){phase=2;aStart=millis();aPoll=aStart+85;return;}
   }
 }
 phase=0;finish(0,now,e);
}
// Bosch BMP280 datasheet: burst read, factory coefficients and floating-point compensation.
uint16_t u16(const uint8_t *p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
bool bmpSettling=false;
uint16_t T1,P1;int16_t T2,T3,P[8];
int initBMP(uint8_t addr){
 uint8_t d[24];int e=reg(addr,0xD0,d,1);if(e)return e;if(d[0]!=0x58)return WrongChip;
 if((e=reg(addr,0xF3,d,1)))return e;if(d[0]&1)return NotReady;
 if((e=reg(addr,0x88,d,24)))return e;
 T1=u16(d);T2=int16_t(u16(d+2));T3=int16_t(u16(d+4));P1=u16(d+6);
 for(int j=0;j<8;++j)P[j]=int16_t(u16(d+8+j*2));
 if(!P1||P1==65535||!T1||T1==65535)return BadData;
 // 500 ms standby, filter x16, temperature x2 and pressure x16.
 if((e=tx(addr,0xF4,0x00)))return e;
 if((e=reg(addr,0xF3,d,1)))return e;if(d[0]&8)return Busy;
 if((e=tx(addr,0xF5,0x90)))return e;
 return tx(addr,0xF4,0x57);
}
void barometer(uint32_t now){
 if(!due(now,bNext))return;
 int e=0;
 uint8_t addr=bmpAddr;
 if(!addr || (!bmpSettling&&sensors[1].failures>=3)){
   // Failure backoff bounds bus traffic; keep trying both addresses so a
   // power-cycled or replaced sensor gets its own coefficients and setup.
   int candidateFault=2;
   for(uint8_t candidate:{0x76,0x77}){
     e=initBMP(candidate);
     if(e!=2)candidateFault=e;
     if(!e){bmpAddr=candidate;bmpSettling=true;bus[1]=0;bNext=millis()+120;return;}
   }
   bmpAddr=0;bus[1]=candidateFault;finish(1,now,candidateFault);return;
 }
 bmpSettling=false;
 uint8_t d[6];bus[1]=e=reg(addr,0xF4,d,1);
 if(!e&&d[0]!=0x57)e=NotReady; // Detect a sensor that rebooted between samples.
 if(!e)bus[1]=e=reg(addr,0xF7,d,6);
 if(!e){
   int32_t rp=(uint32_t(d[0])<<12)|(uint32_t(d[1])<<4)|(d[2]>>4);
   int32_t rt=(uint32_t(d[3])<<12)|(uint32_t(d[4])<<4)|(d[5]>>4);
   double x=rt/16384.0-T1/1024.0,y=rt/131072.0-T1/8192.0;
   double fine=x*T2+y*y*T3;
   float t=fine/5120.0;
   x=fine/2-64000;y=x*x*P[4]/32768+x*P[3]*2;y=y/4+P[2]*65536.0;
   x=(P[1]*x*x/524288+P[0]*x)/524288;x=(1+x/32768)*P1;
   double p=x>0?(1048576-rp-y/4096)*6250/x:NAN;
   p+=(P[7]*p*p/2147483648.0+P[6]*p/32768+P[5])/16;
   float hpa=p/100;
   if(rp==0x80000||rt==0x80000||!Weather::valid(0,t)||!Weather::valid(2,hpa)||!Weather::valid(2,Weather::correctedValue(Weather::cfg.cal[2],hpa)))e=BadData;
   else if(!diagnostic){bt=t;Weather::track(2,hpa);Weather::accept(2,pressure);bOK=true;
     Weather::height=Weather::filters[3].add(44330.f*(1-powf(pressure/Weather::cfg.ref,1.f/5.255f)));}
 }
 finish(1,now,e);
}
}
