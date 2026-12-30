#pragma once
namespace ProMath {
constexpr double pi=3.141592653589793;
constexpr double divider(double v,double a,double b,double load=0){return v/(1+a/b+(load>0?a/load:0));}
constexpr double rc(double f,double x){return 1/(2*pi*f*x);}
struct Wave {double hz,period,high,low,duty;};
constexpr Wave wave(double h,double l){return {1/(h+l),h+l,h,l,100*h/(h+l)};}
constexpr Wave astable(double a,double b,double c){return {1.44/((a+2*b)*c),.693*(a+2*b)*c,.693*(a+b)*c,.693*b*c,100*(a+b)/(a+2*b)};}
constexpr double mono(double r,double c){return 1.1*r*c;}
struct Bias {double ib,ic,vce;int state;};
// Magnitudes; mirrored supply and junction polarities for PNP.
constexpr Bias analyze(double v,double rb,double r,double be,double gain){
 const double ib=v>be?(v-be)/rb:0, limit=v>.2?(v-.2)/r:0;
 return ib==0?Bias{0,0,v,0}:ib*gain>=limit?Bias{ib,limit,v-limit*r,2}:Bias{ib,ib*gain,v-ib*gain*r,1};
}
constexpr double base(double ic,double beta){return ic/beta;}
constexpr double diss(double vin,double out,double i){return (vin-out)*i;}
constexpr double junction(double ambient,double p,double theta){return ambient+p*theta;}
constexpr double sink(double maxT,double ambient,double p,double jc,double cs){return (maxT-ambient)/p-jc-cs;}
constexpr bool dropoutMet(double vin,double out,double dropout){return vin-out>=dropout;}
constexpr double efficiency(double vin,double out){return 100*out/vin;}
constexpr int levels(int bits){return 1<<bits;}
constexpr bool near(double a,double b){return a-b<1e-8&&b-a<1e-8;}
static_assert(near(divider(12,1000,1000),6)&&near(divider(12,1000,1000,1000),4),"divider");
static_assert(near(rc(1/(2*pi*.001),1000),1e-6),"RC inverse");
static_assert(near(astable(1000,1000,.000001).hz,480)&&near(astable(1000,1000,.000001).period,.002079)&&near(astable(1000,1000,.000001).duty,200.0/3)&&near(mono(1000,.000001),.0011),"555");
static_assert(analyze(.5,1000,1000,.7,100).state==0&&analyze(5,1000000,1000,.7,100).state==1&&analyze(5,1000,1000,.7,100).state==2&&near(base(.01,10),.001),"BJT");
static_assert(near(diss(12,5,.1),.7)&&near(junction(25,.7,50),60)&&near(sink(100,25,5,2,1),12),"linear thermal");
static_assert(!dropoutMet(6,5,2)&&dropoutMet(7,5,2)&&near(efficiency(10,5),50),"dropout and efficiency");
static_assert(near(wave(.001,.003).hz,250)&&near(wave(.001,.003).duty,25)&&levels(12)==4096,"PWM");
}
