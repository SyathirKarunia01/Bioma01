#include "lab_math.h"
#include <limits>
#ifdef LAB_MATH_TEST_MAIN
#include <cstdio>
#endif
namespace {
constexpr double maxFinite=std::numeric_limits<double>::max();
constexpr double inf=std::numeric_limits<double>::infinity();
constexpr double nanValue=std::numeric_limits<double>::quiet_NaN();
constexpr bool finite(double x){return x>=-maxFinite && x<=maxFinite;}
constexpr double mag(double x){return x<0?-x:x;}
constexpr bool close(double a,double b,double absTol,double relTol){
    if(!finite(a)||!finite(b)||!finite(absTol)||!finite(relTol)||
       absTol<0||relTol<0||relTol>1)return false;
    if(a==b)return true;
    const double hi=mag(a)>mag(b)?mag(a):mag(b);
    const double lo=mag(a)>mag(b)?mag(b):mag(a);
    const double rel=relTol*hi;
    const double limit=absTol>rel?absTol:rel;
    // Opposite signs require hi+lo; compare without forming that sum.
    return (a<0)!=(b<0) ? hi<=limit && lo<=limit-hi : hi-lo<=limit;
}
static_assert(!close(inf,inf,0,0)&&!close(nanValue,0,0,0),"Reject nonfinite operands");
static_assert(!close(1,1,-1,0)&&!close(1,1,0,inf)&&!close(1,1,0,2),"Reject invalid tolerances");
static_assert(!close(maxFinite,-maxFinite,maxFinite,1)&&close(maxFinite,maxFinite/2,0,.5),"Extreme magnitudes");
static_assert(!close(1e-25,0,0,1e-10)&&close(-1e-25,1e-25,2e-25,0),"Tiny nonzero results");
static_assert(Precision::bounded(0)&&Precision::bounded(1)&&Precision::bounded(-1)&&
    Precision::bounded(1e-24)&&Precision::bounded(-1e-24)&&Precision::bounded(1e24)&&Precision::bounded(-1e24)&&
    !Precision::bounded(9.99e-25)&&!Precision::bounded(-9.99e-25)&&!Precision::bounded(1.001e24)&&!Precision::bounded(-1.001e24)&&
    !Precision::bounded(1e-25)&&!Precision::bounded(inf)&&!Precision::bounded(-inf)&&!Precision::bounded(nanValue),"Numeric contract");

// Expected values are independent constants, in SI (temperature in Celsius).
#define LAB_GOLDEN(X) \
 X(inverseLC(1000,1e-3),25.3302959105844e-6,1e-18) \
 X(inverseLC(1000,1e-6),.0253302959105844,1e-15) \
 X(xl(1000,.001),6.283185307179586,1e-13) \
 X(xc(1000,1e-6),159.1549430918953,1e-11) \
 X(quality(false,2,10),5,0) \
 X(quality(true,2,10),.2,0) \
 X(bandwidth(1000,10),100,0) \
 X(bandwidth(1000,Lab::quality(false,2,10)),200,0) \
 X(gain(false,20000,10000),-2,0) \
 X(gain(true,20000,10000),3,0) \
 X(gain(true,0,10000),1,0) \
 X(sumTerm(-2,20000),-.0001,1e-17) \
 X(sumTerm(0,20000),0,0) \
 X(differential(1,2,2,3),2.5,0) \
 X(differential(1,2,2,2),2,0) \
 X(differential(1,1,2,3),.25,0) \
 X(cond(10,.02)*0,0,0) \
 X(cond(10,.02)*.25,.5,0) \
 X(cond(10,.02)*.5,1,0) \
 X(cond(10,.02),2,0) \
 X(switching(48,5,100e-9,20e3),.24,1e-14) \
 X(switching(48,5,0,20e3),0,0) \
 X(driver(20e-9,10,10000),.002,1e-16) \
 X(driver(0,10,10000),0,0) \
 X(gateR(10,4,2),3,0) \
 X(required(.2,100,.5),.004,1e-16) \
 X(required(.2,50,.5),.008,1e-16) \
 X(ripple(.2,100,.004),.5,1e-14) \
 X(ripple(0,100,.004),0,0) \
 X(thermal(-10,2,8),6,0) \
 X(thermal(-273.15,0,8),-273.15,0) \
 X(sink(25,10,100,2.5),5,0) \
 X(sink(25,10,100,8),-.5,0)
#define STATIC_CASE(expr,want,tol) static_assert(close(Lab::expr,want,tol,2e-13),#expr);
LAB_GOLDEN(STATIC_CASE)
#undef STATIC_CASE
constexpr bool rejected(double x){return x!=x;}
static_assert(rejected(Lab::inverseLC(0,1)) && rejected(Lab::xl(1,-1)) &&
    rejected(Lab::xc(1,0)) && rejected(Lab::bandwidth(1,0)) &&
    rejected(Lab::quality(true,0,1)), "LC domains");
static_assert(rejected(Lab::gain(false,1,0)) && rejected(Lab::sumTerm(0,0)) &&
    rejected(Lab::differential(1,2,2,-1)), "Amplifier domains");
static_assert(rejected(Lab::cond(-1,1)) && rejected(Lab::switching(1,1,-1,1)) &&
    rejected(Lab::driver(-1,1,1)) && rejected(Lab::gateR(4,4,1)), "MOSFET domains");
static_assert(rejected(Lab::required(0,0,1)) && rejected(Lab::ripple(1,1,0)) &&
    rejected(Lab::thermal(-274,1,1)) && rejected(Lab::sink(25,0,100,2)), "Filter and thermal domains");
static_assert(rejected(Lab::cond(maxFinite,1)) && rejected(Lab::driver(1e-200,1e-200,1)), "Overflow and underflow");
static_assert(close(Lab::driver(1e200,1e200,1e-300),1e100,0,2e-13) &&
    close(Lab::ripple(1e300,1e200,1e200),1e-100,0,2e-13), "Representable results despite intermediate overflow");
#ifdef LAB_MATH_TEST_MAIN
int failures=0, cases=0;
void check(const char* name,double actual,double expected,double tolerance){
    const bool ok=rejected(expected)?rejected(actual):close(actual,expected,tolerance,2e-13);
    ++cases; failures+=!ok;
    std::printf("[%s] %s expected=%.17g actual=%.17g absTol=%.3g relTol=2e-13\n",
                ok?"PASS":"FAIL",name,expected,actual,tolerance);
}
#endif
}
#ifdef LAB_MATH_TEST_MAIN
int main(){
#define RUN_CASE(expr,want,tol) check(#expr,Lab::expr,want,tol);
    LAB_GOLDEN(RUN_CASE)
    RUN_CASE(resonance(.001,1e-6),5032.921210448704,1e-9)
    RUN_CASE(resonance(.01,1e-6),1591.5494309189535,1e-9)
    RUN_CASE(average(10,0,false),3.1830988618379067,1e-12)
    RUN_CASE(average(10,0,true),6.3661977236758134,1e-12)
    RUN_CASE(average(10,5,false),1.089977810442294,1e-11)
    RUN_CASE(average(10,5,true),2.179955620884588,1e-11)
    RUN_CASE(average(10,10,true),0,0)
    RUN_CASE(average(10,10,false),0,0)
    RUN_CASE(average(10,12,false),0,0)
    RUN_CASE(average(10,12,true),0,0)
    RUN_CASE(average(0,0,false),nanValue,0)
    RUN_CASE(average(10,-1,false),nanValue,0)
    RUN_CASE(average(nanValue,0,false),nanValue,0)
    RUN_CASE(average(10,inf,true),nanValue,0)
    RUN_CASE(average(10,-inf,true),nanValue,0)
    RUN_CASE(average(maxFinite,0,true),1.1444469943028111e308,0)
    RUN_CASE(resonance(-1,1),nanValue,0)
    RUN_CASE(resonance(inf,1),nanValue,0)
    RUN_CASE(resonance(1e-200,1e-200),1.5915494309189534e199,0)
#undef RUN_CASE
    std::printf("%d/%d passed\n",cases-failures,cases);
    return failures?1:0;
}
#endif
