#pragma once
#include <stddef.h>
#include <stdint.h>
namespace StorageMonitor {
enum Level : uint8_t { Normal, Warning, High, Critical, NearFull, Full };
constexpr unsigned threshold(Level l) {
 return l==Full?100:l==NearFull?95:l==Critical?90:l==High?80:l==Warning?70:0;
}
constexpr Level rising(unsigned p) {
 return p>=100?Full:p>=95?NearFull:p>=90?Critical:p>=80?High:p>=70?Warning:Normal;
}
constexpr Level classify(unsigned p, Level old, bool blocked=false) {
 return blocked?Full:rising(p)>=old?rising(p):p+2>=threshold(old)?old:classify(p,Level(old-1));
}
constexpr size_t headroom=64*1024;
constexpr size_t startBudget=8192;
constexpr bool fits(size_t free,size_t remaining,size_t bytes) {
 return free>=headroom && bytes<=free-headroom && bytes<=remaining;
}
static_assert(rising(69)==Normal && rising(70)==Warning && rising(80)==High &&
 rising(90)==Critical && rising(95)==NearFull && rising(100)==Full,"storage thresholds");
static_assert(classify(68,Warning)==Warning && classify(67,Warning)==Normal &&
 classify(15,Normal,true)==Full && !fits(headroom-1,100,1) &&
 !fits(headroom+100,10,11) && fits(headroom+100,10,10),"storage guard boundaries");
struct State {
 size_t ramTotal,ramFree,ramMin,ramLargest,stack;
 size_t psTotal,psFree,psLargest;
 size_t chip,partition,nvsPartition,total,used;
 unsigned percent;
 Level level;
 bool fs,psFailed;
};
struct Event { uint32_t at; const char* text; };
extern State state;
extern Event events[8];
extern unsigned eventCount,eventHead;
const char* label(Level level);
void tick(uint32_t now);
void psramFailure(bool failed);
}
