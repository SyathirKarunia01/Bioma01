#include "boot_policy.h"
namespace {
using namespace BootHealth;
constexpr bool scenarios(){
 Trace blank{};
 auto a=transition(blank,false,false,false,1);
 if(valid(blank)||!valid(a)||a.failures||a.boots!=1||a.restarts)return false;
 auto b=transition(a,true,true,false,4);
 auto c=transition(b,true,true,false,4);
 auto d=transition(c,true,true,false,4);
 if(b.failures!=1||c.failures!=2||!valid(b)||!valid(c)||c.phase!=Starting||d.failures!=3||d.phase!=Recovering||!valid(d))return false;
 if(transition(a,true,false,true,3).failures||transition(a,false,true,false,4).failures)return false;
 d.phase=Retry;d.status[Recovery]=Warning;d.seal=checksum(d);
 auto e=transition(d,true,false,true,3);
 if(e.phase!=Starting||e.failures!=3||transition(e,true,true,false,4).phase!=Recovering)return false;
 e.status[Base]=e.status[Bus]=Pass;
 e.status[Buttons]=e.status[Display]=e.status[Preferences]=e.status[Storage]=e.status[Menu]=Warning;
 e.status[Recovery]=Untested;e.phase=Ready;e.stage=Running;e.status[Running]=Pass;e.failures=0;e.seal=checksum(e);
 if(!valid(e)||transition(e,true,true,false,4).failures)return false;
 auto corrupt=e;corrupt.seal^=1;if(valid(corrupt))return false;
 corrupt=e;corrupt.format++;corrupt.seal=checksum(corrupt);if(valid(corrupt))return false;
 corrupt=e;corrupt.tag=0;corrupt.seal=checksum(corrupt);if(valid(corrupt))return false;
 corrupt=e;corrupt.stage=StageCount;corrupt.seal=checksum(corrupt);if(valid(corrupt))return false;
 corrupt=e;corrupt.status[ADC]=99;corrupt.seal=checksum(corrupt);if(valid(corrupt))return false;
 if(inc(maximum)!=maximum||transition(d,true,false,false,1).phase!=Recovering)return false;
 Checkpoint x{0xffffffffu,e,0}, y{0,e,0};
 x.crc=journalCRC(x);y.crc=journalCRC(y);
 if(newest(x,y)!=1)return false;
 y.crc^=1;if(newest(x,y)!=0||newest({},y)!=-1)return false;
 if(!valid(transition(a,true,false,false,0xffffffffu)))return false;
 auto gate=a;gate.stage=Menu;
 gate.status[Preferences]=gate.status[Storage]=Warning;
 gate.status[Base]=Pass;gate.status[Buttons]=gate.status[Display]=gate.status[Menu]=Warning;gate.status[Bus]=Pass;
 gate.seal=checksum(gate);
 if(!canReady(gate))return false;
 gate.status[Menu]=Fail;gate.seal=checksum(gate);
 return !canReady(gate);
}
static_assert(scenarios(),"Recovery transition and retained validation vectors");
}

// Volatile input prevents replacing the runtime validation with a constant.
bool bootPolicyRuntimeTests(){
 volatile uint32_t reason=4;
 auto a=BootHealth::transition({},false,false,false,reason);
 for(unsigned i=0;i<3;++i)a=BootHealth::transition(a,true,true,false,reason);
 BootHealth::Checkpoint good{1,a,0};good.crc=BootHealth::journalCRC(good);
 auto bad=good;bad.trace.status[BootHealth::Recovery]=255;
 return scenarios()&&a.phase==BootHealth::Recovering&&BootHealth::newest(good,bad)==0;
}

namespace {
constexpr bool journalAndStageRegression(){
 using namespace BootHealth;
 auto t=transition({},false,false,false,1);
 if(canFinish(t,Pass))return false;
 t.status[Base]=Active;t.seal=checksum(t);
 if(!canFinish(t,Pass)||canFinish(t,Active)||canFinish(t,255))return false;
 auto r=t;r.stage=Recovery;r.status[Base]=Fail;r.phase=Retry;
 r.status[Recovery]=Warning;r.seal=checksum(r);
 if(!retryAuthorized(r,r,true)||retryAuthorized(r,r,false)||retryAuthorized(r,{},true))return false;
 auto attempt=transition(r,true,false,true,3);
 if(retryAuthorized(r,attempt,true)||transition(r,true,false,false,3).phase!=Recovering)return false;
 Checkpoint legacy{5,r,0};legacy.trace.format=1;
 legacy.trace.stage=StageCount;legacy.trace.seal=checksum(legacy.trace);
 legacy.crc=~crcWord(crcWord(0xffffffffu,legacy.sequence),legacy.trace.seal);
 return !migrateCheckpoint(legacy)&&legacy.trace.format==1&&!validCheckpoint(legacy);
}
static_assert(journalAndStageRegression(),"Retry authorization, stage completion and atomic legacy conversion");
}

namespace {
constexpr bool retryBudgetAndMigration(){
 using namespace BootHealth;
 auto first=transition({},false,false,false,1);
 auto limit=first;limit.boots=limit.restarts=limit.failures=maximum;
 limit.seal=checksum(limit);
 if(!valid(limit)||transition(limit,true,true,false,4).failures!=maximum)return false;
 limit.restarts--;limit.seal=checksum(limit);if(valid(limit))return false;
 auto token=first;token.phase=Retry;token.stage=Recovery;
 token.status[Recovery]=Warning;token.seal=checksum(token);
 auto other=token;other.reset=3;other.seal=checksum(other);
 if(retryAuthorized(token,other,true))return false;
 const auto interrupted=transition(transition(token,true,false,true,3),true,false,false,3);
 if(interrupted.phase!=Recovering||!retrySpent(interrupted)||!valid(interrupted))return false;
 if(!retrySpent(transition(token,true,true,false,4)))return false;
 Checkpoint legacy{7,first,0};legacy.trace.format=1;
 legacy.trace.seal=checksum(legacy.trace);
 legacy.crc=~crcWord(crcWord(0xffffffffu,legacy.sequence),legacy.trace.seal);
 auto corrupt=legacy;corrupt.crc^=1;
 return !migrateCheckpoint(corrupt)&&corrupt.trace.format==1&&
        migrateCheckpoint(legacy)&&validCheckpoint(legacy)&&legacy.sequence==7&&sameTrace(legacy.trace,first);
}
static_assert(retryBudgetAndMigration(),"Retry budget, saturation and legacy integrity");
}
