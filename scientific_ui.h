#pragma once
#include "scientific.h"
namespace SciUI {
struct Key {const char* label;const char* token;};
constexpr Key keys[][16]={
 {{"7","7"},{"8","8"},{"9","9"},{"/","/"},{"4","4"},{"5","5"},{"6","6"},{"*","*"},{"1","1"},{"2","2"},{"3","3"},{"-","-"},{"0","0"},{".","."},{"%","%"},{"+","+"}},
 {{"(","("},{")",")"},{"^","^"},{"x^2","^2"},{"sin","sin("},{"cos","cos("},{"tan","tan("},{"pi","pi"},{"asin","asin("},{"acos","acos("},{"atan","atan("},{"e","e"},{"sqrt","sqrt("},{"cbrt","cbrt("},{"abs","abs("},{"1/x","inv("}},
 {{"sinh","sinh("},{"cosh","cosh("},{"tanh","tanh("},{"!","!"},{"log10","log("},{"ln","ln("},{"10^x","expd("},{"e^x","exp("},{"E","E"},{"DEG/R",nullptr},{"<CUR",nullptr},{"CUR>",nullptr},{"BSP",nullptr},{"DEL",nullptr},{"CLEAR",nullptr},{"CALC",nullptr}}
};
char text[97]; int tab,key;size_t cur;bool rad,result,detail;double value;const char* error;
void start(){text[0]=0;tab=key=0;cur=0;rad=result=detail=false;error=nullptr;}
void run(){Scientific::Parser p{text,rad};value=p.run();error=p.err;result=true;detail=false;}
bool input(int i){
 if(result){if(i==3||i==2)result=false;else if(i==4)detail=!detail;else if(i==5)start();return false;}
 if(i==3)return true;
 if(i<2)key=(key+(i?1:15))%16;else if(i==4)tab=(tab+1)%3;else if(i==5)run();else if(i==2){
  auto s=keys[tab][key].token;size_t len=strlen(text);
  if(s){size_t n=strlen(s);if(len+n>=sizeof text){error="EXPRESSION TOO LONG";result=true;return false;}memmove(text+cur+n,text+cur,len-cur+1);memcpy(text+cur,s,n);cur+=n;}
  else if(key==9)rad=!rad;else if(key==10&&cur)--cur;else if(key==11&&cur<len)++cur;else if(key==12&&cur){memmove(text+cur-1,text+cur,len-cur+1);--cur;}else if(key==13&&cur<len)memmove(text+cur,text+cur+1,len-cur);else if(key==14){cur=0;text[0]=0;}else if(key==15)run();
 }return false;
}
void draw(){char h[10],s[22];snprintf(h,sizeof h,"%s %d/3",rad?"RAD":"DEG",tab+1);drawStatusBar("SCIENTIFIC",h);
 size_t left=cur>18?cur-18:0;snprintf(s,sizeof s,"%.21s",text+left);textAt(0,11,s);
 if(result){if(error)textAt(0,30,error);else{snprintf(s,sizeof s,detail?"%.14g":"%.8g",value);textAt(0,30,s);}drawMenuFooter("4 EDIT 5 DET 6 RESET");return;}
 oled.drawPixel((cur-left)*6,19,1);for(int j=0;j<16;++j){int x=j%4*32,y=21+j/4*8;if(j==key){oled.fillRect(x,y,32,8,1);oled.setTextColor(0);}textAt(x,y,keys[tab][j].label);oled.setTextColor(1);}drawMenuFooter("3 KEY 4< 5 TAB 6 CALC");
}
}
