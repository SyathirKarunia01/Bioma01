#pragma once
#include <cmath>
#include <cstdlib>
#include <cerrno>
namespace TemperatureMath {
constexpr double zero[]={-273.15,-459.67,0};
inline bool parse(const char* s,double& value){
  if(!s)return false;
  const char* p=s;if(*p=='-')++p;
  bool digit=false,dot=false;
  for(;*p;++p){if(*p>='0'&&*p<='9')digit=true;else if(*p=='.'&&!dot)dot=true;else return false;}
  if(!digit)return false;
  errno=0;value=strtod(s,nullptr);return errno!=ERANGE&&std::isfinite(value);
}
inline double convert(double v,int from,int to,bool delta){
  if(from==to)return v;
  if(delta)return from==1?v*(5.0/9):to==1?v*(9.0/5):v;
  if(v==zero[from])return zero[to];
  const double c=from==1?(v-32)*(5.0/9):from==2?v-273.15:v;
  return to==1?c*(9.0/5)+32:to==2?c+273.15:c;
}
}
