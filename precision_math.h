#pragma once
#include <cmath>
#include <limits>
#include <cerrno>
#include <cstdlib>
namespace Precision {
static_assert(sizeof(double)==8 && std::numeric_limits<double>::digits==53,"Binary64 required");
constexpr bool bounded(double v){return v==0||(v>=1e-24&&v<=1e24)||(v<=-1e-24&&v>=-1e24);}
constexpr double invalid=std::numeric_limits<double>::quiet_NaN();
constexpr bool finite(double v){return v>=-std::numeric_limits<double>::max()&&v<=std::numeric_limits<double>::max();}
constexpr double result(double v){return bounded(v)?v:invalid;}
// Operands are application values; nonzero magnitudes are 1e-24..1e24.
// Threshold arithmetic is therefore itself safely representable in binary64.
constexpr double magnitude(double v){return v<0?-v:v;}
constexpr double product(double a,double b){
 if(!bounded(a)||!bounded(b))return invalid;
 if(a==0||b==0)return 0;
 const double m=magnitude(b),x=magnitude(a);
 return x>1e24/m||x<1e-24/m?invalid:result(a*b);
}
constexpr double quotient(double a,double b){
 if(!bounded(a)||!bounded(b)||b==0)return invalid;
 if(a==0)return 0;
 const double m=magnitude(b),x=magnitude(a);
 return x>1e24*m||x<1e-24*m?invalid:result(a/b);
}
// Bounded application operands cannot overflow a binary64 sum/difference.
constexpr double sum(double a,double b){return bounded(a)&&bounded(b)?result(a+b):invalid;}
constexpr double difference(double a,double b){return bounded(b)?sum(a,-b):invalid;}
// Evaluate a*b/c without imposing the display range on the intermediate.
// Nonzero products lie in [1e-48,1e48], quotients in [1e-72,1e72].
constexpr double ratioProduct(double a,double b,double c){
 return bounded(a)&&bounded(b)&&bounded(c)&&c!=0?result((a*b)/c):invalid;
}
inline double root(double x){return bounded(x)&&x>=0?result(std::sqrt(x)):invalid;}
inline bool scale(double& v,double s){if(s<=0)return false;const double w=product(v,s);if(!bounded(w))return false;v=w;return true;}
constexpr double combine(double sum,bool reciprocal){return !finite(sum)||sum<0||(reciprocal&&sum<1/std::numeric_limits<double>::max()*2)?invalid:reciprocal?1/sum:sum;}
constexpr double term(double x,bool reciprocal){return combine(x,reciprocal);}
constexpr double wireK(bool al,double t,double l){return bounded(l)&&l>0&&t>=-50&&t<=200?result((al?.0282:.01724)*(1+(al?.00403:.00393)*(t-20))*2*l):invalid;}
inline double awg(int g){if(g< -3||g>40)return invalid;double d=.127*pow(92.,(36-g)/39.);return .78539816339744831*d*d;}
// Positive current and efficiency guarantee a nonzero binary64 denominator:
// their smallest accepted product is 1e-48. Zero Ah yields zero hours.
constexpr bool chargingInputs(double ah,double i,double eff){return bounded(ah)&&ah>=0&&bounded(i)&&i>0&&bounded(eff)&&eff>0&&eff<=1;}
constexpr double cc(double ah,double i,double eff){return chargingInputs(ah,i,eff)?result(ah/(i*eff)):invalid;}
inline double cv(double ah,double i,double end,double eff){if(!chargingInputs(ah,i,eff)||!bounded(end)||end<=0||end>i)return invalid;double k=(i-end)/i;return ah==0?0:result((ah/(i*eff))*(k==0?1:(k<.5?-std::log1p(-k):std::log(i/end))/k));}
constexpr bool gate(int g,bool a,bool b){return g==0?a&&b:g==1?a||b:g==2?!a:g==3?!(a&&b):g==4?!(a||b):g==5?a!=b:a==b;}
constexpr double seriesVoltage(double input,double total,double individual){return bounded(input)&&input>=0&&bounded(total)&&total>0&&bounded(individual)&&individual>0&&total/individual<=1+1e-15?result(input*(total/individual)):invalid;}
constexpr double energy(double w,double seconds){return bounded(w)&&w>=0&&bounded(seconds)&&seconds>=0?ratioProduct(w,seconds,3600000):invalid;}
constexpr bool near(double a,double b){
 if(!finite(a)||!finite(b))return false;
 if((a<0)!=(b<0)&&(magnitude(a)>=1e-9||magnitude(b)>=1e-9))return false;
 return magnitude(a-b)<1e-9;
}
// Bounding constant currents give lower and upper durations for the taper.
// Allow a few ulps of roundoff, scaled to the compared pair, not the far bound.
constexpr bool orderedEstimate(double lo,double t,double hi){
 return bounded(lo)&&bounded(t)&&bounded(hi)&&lo>=0&&t>=0&&hi>=lo&&
   (t>=lo||lo-t<=lo*8*std::numeric_limits<double>::epsilon())&&
   (t<=hi||t-hi<=t*8*std::numeric_limits<double>::epsilon());
}
constexpr bool truth(){const int masks[]={8,14,3,7,1,6,9};for(int g=0;g<7;++g)for(int j=0;j<4;++j)if(gate(g,j&2,j&1)!=bool(masks[g]&(1<<j)))return false;return true;}
static_assert(truth(),"Truth tables");
static_assert(near(combine(term(10,true)+term(20,true),true),20./3)&&combine(10+20,false)==30,"Capacitors");
static_assert(near(wireK(false,20,10),.3448)&&near(wireK(true,20,10),.564),"Wire loop");
static_assert(near(cc(1,.5,.8),2.5)&&energy(1000,3600)==1,"Charging and energy");
static_assert(!bounded(1e100)&&!bounded(1e-100),"Range guards");
}

static_assert(Precision::cc(0,1,1)==0 && !Precision::finite(Precision::cc(0,0,1)) && !Precision::finite(Precision::combine(0,true)) && !Precision::finite(Precision::energy(-1,1)),"Calculator domain boundaries");

static_assert(Precision::product(2,3)==6 && Precision::quotient(6,3)==2 && !Precision::finite(Precision::quotient(0,0)) && !Precision::finite(Precision::product(1e24,2)) && !Precision::finite(Precision::product(1e-24,.5)),"Checked arithmetic boundaries");

static_assert(Precision::ratioProduct(1e24,2,4)==5e23 && Precision::difference(2,3)==-1 && !Precision::bounded(Precision::sum(1e24,1e24)),"Intermediate and sum bounds");
