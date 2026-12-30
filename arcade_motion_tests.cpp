#include "arcade_motion.h"
using namespace ArcadeMotion;
static_assert(approach(10,50,5)==15 && approach(50,10,5)==45 && approach(50,50,5)==50);
static_assert(approach(45,50,5)==50 && approach(49,50,5)==50 && approach(10,50,0)==10);
static_assert(!finite(approach(10,50,-1)) && !finite(approach(invalid,0,1)) && !finite(approach(0,invalid,1)));
constexpr float inf=std::numeric_limits<float>::infinity();
static_assert(!finite(approach(inf,0,1)) && approach(-FLT_MAX,FLT_MAX,FLT_MAX)==0);
static_assert(approachTimed(0,20,100,0)==0 && !finite(approachTimed(0,20,100,-1)));
static_assert(approachTimed(0,20,100,100)==5);
static_assert(crossing(0,0,10,20,5)==10 && crossing(10,20,0,0,5)==10);
static_assert(crossing(0,0,10,20,1)==2 && crossing(0,0,10,20,9)==18);
static_assert(intersectVertical(0,0,10,20,0).t==0 && intersectVertical(0,0,10,20,10).t==1);
static_assert(!intersectVertical(0,0,10,20,11).hit && !finite(crossing(0,0,0,20,1)));
static_assert(!intersectVertical(0,0,0,20,0).hit && !intersectVertical(0,0,0,0,0).hit);
static_assert(crossing(-1e-30f,0,1e-30f,20,0)==10 && crossing(-FLT_MAX,-FLT_MAX,FLT_MAX,FLT_MAX,0)==0);
static_assert(!intersectVertical(invalid,0,1,2,0).hit && !intersectVertical(0,0,1,inf,0).hit);

// Numerical regressions: retain the original expectations above.
constexpr float tiny = std::numeric_limits<float>::denorm_min();
static_assert(approach(-FLT_MAX, 1, FLT_MAX) == 0);
static_assert(approach(FLT_MAX, -1, FLT_MAX) == 0);
static_assert(approach(0, 1, tiny) == tiny && approach(0, -1, tiny) == -tiny);
static_assert(!finite(approach(0, 0, invalid)) && !finite(approach(0, 0, -inf)));
static_assert(!finite(approach(0, 1, inf)) && !finite(approach(0, -inf, 0)));
static_assert(!finite(approachTimed(0, 1, inf, 0)) && !finite(approachTimed(0, 1, 0, -inf)));
static_assert(!finite(approachTimed(0, 1, -1, 1)) && !finite(approachTimed(0, 1, 1, invalid)));
static_assert(approachTimed(0, 1, tiny, tiny) == 0);
static_assert(approachTimed(0, -1, FLT_MAX, FLT_MAX) == -1);
static_assert(crossing(-tiny, 0, tiny, 2, 0) == 1);
static_assert(crossing(-FLT_MAX, FLT_MAX, 0, 0, -1) == 1);
static_assert(crossing(0, 0, -FLT_MAX, FLT_MAX, -1) == 1);
static_assert(crossing(-FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX, 0) == FLT_MAX);
static_assert(!intersectVertical(0, 0, 1, 1, -inf).hit);
static_assert(!intersectVertical(0, 0, inf, 1, 0).hit);
static_assert(!intersectVertical(0, 0, 1, 1, invalid).hit);

// Bounds at the public double/float interface and exact endpoint values.
static_assert(approachBy(-FLT_MAX, FLT_MAX, DBL_MAX) == FLT_MAX);
static_assert(approachBy(FLT_MAX, -FLT_MAX, DBL_MAX) == -FLT_MAX);
static_assert(!finite(approachBy(0, 1, std::numeric_limits<double>::infinity())));
static_assert(!finite(approachBy(0, 1, std::numeric_limits<double>::quiet_NaN())));
static_assert(!finite(approachBy(0, 1, -DBL_MAX)));
static_assert(approachBy(1, 2, tiny) == 1 && approachBy(1, 0, tiny) == 1);
static_assert(approachBy(1, 2, 0) == 1 && approachBy(1, 1, DBL_MAX) == 1);
static_assert(crossing(10, -FLT_MAX, 0, FLT_MAX, 10) == -FLT_MAX);
static_assert(crossing(10, -FLT_MAX, 0, FLT_MAX, 0) == FLT_MAX);
static_assert(crossing(0, -FLT_MAX, tiny * 2, -FLT_MAX, tiny) == -FLT_MAX);
static_assert(!intersectVertical(10, 0, 0, 1, -1).hit);
