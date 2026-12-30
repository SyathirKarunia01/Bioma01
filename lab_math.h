#pragma once
#include "precision_math.h"
namespace Lab {
constexpr double pi=3.14159265358979323846, tau=2*pi;
// SI inputs except Celsius. Invalid domains and unrepresentable results return NaN.
namespace Detail {
constexpr double invalid=std::numeric_limits<double>::quiet_NaN();
constexpr double max=std::numeric_limits<double>::max();
constexpr bool finite(double x){return x>=-max && x<=max;}
constexpr bool pos(double x){return x>0 && x<=max;}
constexpr bool nonneg(double x){return x>=0 && x<=max;}
constexpr bool temp(double x){return x>=-273.15 && x<=max;}
// Keep products and quotients normalized until the final rounding to binary64.
struct Scale {
 double m=1; int e=0;
 constexpr void norm(){while(m>=2){m*=.5;++e;}while(m<1){m*=2;--e;}}
 constexpr void factor(double x,bool divide=false){
   Scale a{x,0};a.norm();
   if(divide){m/=a.m;e-=a.e;}else{m*=a.m;e+=a.e;}
   norm();
 }
 constexpr double value() const {
   if(e>1023 || e< -1075)return invalid;
   double r=m;int n=e;
   while(n>0){r*=2;--n;}
   // Delay entry into the subnormal range until the final multiply.
   while(n< -1022){r*=.5;++n;}
   double power=1;
   while(n<0){power*=.5;++n;}
   r*=power;
   return finite(r)&&r!=0?r:invalid;
 }
};
// Nonnegative numerator factors, strictly positive denominator factors.
constexpr double ratio(double a,double b=1,double c=1,double d=1,double x=1,double y=1,double z=1){
 if(!nonneg(a)||!nonneg(b)||!nonneg(c)||!nonneg(d)||!pos(x)||!pos(y)||!pos(z))return invalid;
 if(a==0||b==0||c==0||d==0)return 0;
 Scale s{};s.factor(a);s.factor(b);s.factor(c);s.factor(d);
 s.factor(x,true);s.factor(y,true);s.factor(z,true);return s.value();
}
constexpr double checked(double x){return finite(x)?x:invalid;}
}
// Hz, H, F; reactances and R in ohms; Q dimensionless.
inline double resonance(double l,double c){
 if(!Detail::pos(l)||!Detail::pos(c))return Detail::invalid;
 return Detail::ratio(1,1,1,1,tau,std::sqrt(l),std::sqrt(c));
}
constexpr double inverseLC(double f,double known){
 if(!Detail::pos(f)||!Detail::pos(known))return Detail::invalid;
 Detail::Scale s{};s.factor(tau,true);s.factor(tau,true);s.factor(f,true);s.factor(f,true);s.factor(known,true);return s.value();
}
constexpr double xl(double f,double l){return Detail::pos(l)?Detail::ratio(tau,f,l):Detail::invalid;}
constexpr double xc(double f,double c){return Detail::ratio(1,1,1,1,tau,f,c);}
constexpr double bandwidth(double f,double q){return Detail::pos(f)?Detail::ratio(f,1,1,1,q):Detail::invalid;}
// Signed V / ohms = amperes.
constexpr double sumTerm(double v,double r){return v<0?-Detail::ratio(-v,1,1,1,r):Detail::ratio(v,1,1,1,r);}
constexpr double quality(bool parallel,double r,double x){return Detail::pos(r)&&Detail::pos(x)?(parallel?Detail::ratio(r,1,1,1,x):Detail::ratio(x,1,1,1,r)):Detail::invalid;}
// Rf=0 is a valid ideal follower (or zero inverting gain).
constexpr double gain(bool non,double rf,double ri){const double k=Detail::ratio(rf,1,1,1,ri);return non?Detail::checked(1+k):-k;}
// k=Rf/Rin, m=R4/R3; inputs and output in volts.
constexpr double differential(double v1,double v2,double k,double m){
 if(!Detail::finite(v1)||!Detail::finite(v2)||!Detail::pos(k)||!Detail::pos(m))return Detail::invalid;
 const double w=m/(1+m);
 return Detail::checked((1+k)*(v2*w)-k*v1);
}
// A, ohms, V, seconds (total rise+fall), Hz, coulombs -> W.
constexpr double cond(double i,double r){return Detail::pos(r)?Detail::ratio(i,i,r):Detail::invalid;}
constexpr double switching(double v,double i,double edges,double f){return Detail::ratio(v,i,edges,f,2);}
constexpr double driver(double q,double v,double f){return Detail::ratio(q,v,f);}
constexpr double gateR(double v,double p,double i){return Detail::pos(v)&&Detail::nonneg(p)&&v>p?Detail::ratio(v-p,1,1,1,i):Detail::invalid;}
// A, ripple Hz, F or Vpp -> Vpp or F respectively.
constexpr double ripple(double i,double f,double c){return Detail::ratio(i,1,1,1,f,c);}
constexpr double required(double i,double f,double v){return Detail::ratio(i,1,1,1,f,v);}
// Integral of the clipped sine. Evaluate in normalized units to avoid 2*pk overflow.
inline double average(double pk,double drop,bool full){
 if(!Detail::pos(pk)||!Detail::nonneg(drop))return Detail::invalid;
 if(drop>=pk)return 0;
 const double gap=(pk-drop)/pk;
 const double angle=gap<.5?2*std::asin(std::sqrt(gap*.5)):std::acos(drop/pk);
 // sin(a)-a*cos(a) loses precision near the conduction cutoff.
 const double a2=angle*angle;
 const double area=angle<.01?angle*a2*(1./3-a2*(1./30-a2/840)):
                             std::sin(angle)-angle*(drop/pk);
 return Detail::ratio(pk,area,1,1,full?pi/2:pi);
}
// Celsius, W, C/W. A nonpositive sink result is a valid infeasibility bound.
constexpr double thermal(double a,double p,double r){
 return Detail::temp(a)?Detail::checked(a+Detail::ratio(p,r)):Detail::invalid;
}
constexpr double sink(double a,double p,double limit,double fixed){
 return Detail::temp(a)&&Detail::temp(limit)&&Detail::nonneg(fixed)?Detail::checked(sumTerm(limit-a,p)-fixed):Detail::invalid;
}
static_assert(Precision::near(xl(1000,.001),tau)&&Precision::near(xc(1000,1e-6),1000/tau),"Reactance");
static_assert(Precision::near(inverseLC(1000,1e-6),.0253302959105844)&&bandwidth(1000,10)==100,"LC inverse and bandwidth");
static_assert(-10*(sumTerm(1,10)+sumTerm(2,20))==-2,"Summing amplifier");
static_assert(quality(false,2,10)==5&&quality(true,10,2)==5,"RLC topologies");
static_assert(gain(false,20,10)==-2&&gain(true,20,10)==3&&differential(1,2,2,2)==2,"Amplifiers");
static_assert(Precision::near(cond(2,.1)+switching(10,2,1e-6,10000),.5)&&Precision::near(driver(20e-9,10,10000),.002)&&gateR(10,4,2)==3,"MOSFET");
static_assert(ripple(1,100,.01)==1&&required(1,100,1)==.01,"Rectifier filter");
static_assert(thermal(25,5,10)==75&&sink(25,5,75,4)==6,"Thermal path");
}
