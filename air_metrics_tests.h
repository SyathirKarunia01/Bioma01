#pragma once
#include "environment.h"
#include <initializer_list>
inline bool airMetricsTests(){
 const double inputs[]={-40,0,25,30,100},expected[]={-40,32,77,86,212};
 double f;
 for(unsigned i=0;i<5;++i)if(!tryFahrenheit(inputs[i],f)||std::abs(f-expected[i])>1e-10)return false;
 const double nan=airNaN(),inf=std::numeric_limits<double>::infinity();
 for(double bad:{nan,inf,-inf,std::numeric_limits<double>::max(),-std::numeric_limits<double>::max()})
   if(tryFahrenheit(bad,f)||!std::isnan(f))return false;
 if(!std::isnan(nan))return false;
 const double tiny=std::numeric_limits<double>::denorm_min();
 if(!tryFahrenheit(tiny,f)||f!=32)return false;
 AirMetrics m;
 const auto cleared=[&](){return std::isnan(m.dew)&&std::isnan(m.absolute);};
 struct Case{double t,rh,dew,ah;};
 const Case cases[]={{25,50,13.85158360,11.48388955},{25,100,25,22.96777910},{0,50,-9.20201978,2.42443785},{40,50,27.59814129,25.49142847}, {-20,50,-27.77451217,.53913970}};
 for(const auto& c:cases)
   if(tryDeriveAir(true,c.t,c.rh,m)!=AirStatus::Success||!(std::abs(m.dew-c.dew)<1e-7)||!(std::abs(m.absolute-c.ah)<1e-7))return false;
 if(tryDeriveAir(true,25,0,m)!=AirStatus::DryAir||!std::isnan(m.dew)||m.absolute!=0)return false;
 if(tryDeriveAir(true,25,1e-300,m)!=AirStatus::Success||m.absolute<=0||m.dew>=25)return false;
 if(tryDeriveAir(true,-40,tiny,m)!=AirStatus::NumericalError||!cleared())return false;
 if(tryDeriveAir(true,60,tiny,m)!=AirStatus::Success||m.absolute!=tiny||!std::isfinite(m.dew))return false;
 const double max=std::numeric_limits<double>::max();
 if(tryDeriveAir(true,max,50,m)!=AirStatus::OutOfRange||!cleared())return false;
 m=AirMetrics(1,2);
 if(tryDeriveAir(true,25,max,m)!=AirStatus::OutOfRange||!cleared())return false;
 for(double t:{-40.,60.})if(tryDeriveAir(true,t,100,m)!=AirStatus::Success||std::abs(m.dew-t)>1e-10)return false;
 for(double bad:{nan,inf,-inf}){
   m=AirMetrics(1,2);
   if(tryDeriveAir(true,bad,50,m)!=AirStatus::InvalidInput||!cleared())return false;
   m=AirMetrics(1,2);
   if(tryDeriveAir(true,25,bad,m)!=AirStatus::InvalidInput||!cleared())return false;
 }
 for(double bad:{-40.01,60.01})if(tryDeriveAir(true,bad,50,m)!=AirStatus::OutOfRange)return false;
 for(double bad:{-.01,100.01})if(tryDeriveAir(true,25,bad,m)!=AirStatus::OutOfRange)return false;
 m=AirMetrics(1,2);
 return tryDeriveAir(false,25,50,m)==AirStatus::Unavailable&&std::isnan(m.dew)&&std::isnan(m.absolute);
}
