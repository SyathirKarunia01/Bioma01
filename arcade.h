#pragma once
#include <climits>
#include "pacman.h"
#include "arcade_extra.h"
#include "arcade_motion.h"
#include "tic_tac_toe.h"
namespace Arcade {
constexpr int pac=4,chess=5,tic=9,back=10,total=11;
constexpr int gamePage=Chess::gamePage;
constexpr const char* names[]={"SNAKE","PONG","FLAPPY BIRD","BREAKOUT","PAC-MAN","CHESS","PINBALL","RHYTHM GAME","GRAPHICS",TicTacToe::title,"BACK"};
struct Record{uint32_t best,plays,wins,level,seconds;};
struct Save{uint32_t version;Record records[4];uint32_t checksum;};
Save data{1,{},0};
struct PacSave{uint32_t version,best,mode,check;};
uint32_t pacBest=0;
bool pacModeSaved=true;
constexpr uint32_t pacCheck(const PacSave& s){return (s.best*16777619u)^((s.mode+1)*2166136261u)^s.version;}
// Version 1 is the original ESP32 little-endian sequence of 32-bit words.
static_assert(sizeof(PacSave)==16 && sizeof(Record)==20 && sizeof(Save)==88 &&
              offsetof(Save,checksum)==84 && __BYTE_ORDER__==__ORDER_LITTLE_ENDIAN__, "Arcade NVS v1 layout");
constexpr char storageNamespace[]="bioma-arcade";
template<class T> bool readBlob(Preferences& p,const char* key,T& out){
 T candidate{};
 if(p.getBytesLength(key)!=sizeof candidate||p.getBytes(key,&candidate,sizeof candidate)!=sizeof candidate)return false;
 out=candidate;
 return true;
}
template<class T> bool writeBlob(const char* key,const T& wanted){
 Preferences p;if(!p.begin(storageNamespace,false))return false;
 T read{};
 bool ok=readBlob(p,key,read)&&!memcmp(&wanted,&read,sizeof read);
 if(!ok)ok=p.putBytes(key,&wanted,sizeof wanted)==sizeof wanted&&
            readBlob(p,key,read)&&!memcmp(&wanted,&read,sizeof read);
 p.end();return ok;
}
void loadPac(){
 Preferences p;PacSave s{};
 if(!p.begin(storageNamespace,true))return;
 if(readBlob(p,"pac",s)&&s.version==1&&s.mode<4&&s.check==pacCheck(s)){
   pacBest=s.best;Pac::difficulty=s.mode;
 }
 p.end();
}
bool storePac(){
 if(!ArcadeExtra::validMode(Pac::difficulty))return false;
 PacSave s{1,pacBest,uint32_t(Pac::difficulty),0};s.check=pacCheck(s);return writeBlob("pac",s);
}
constexpr uint32_t checksumWord(uint32_t h,uint32_t v){
 for(int i=0;i<4;++i){h=(h^(v&255u))*16777619u;v>>=8;}
 return h;
}
constexpr uint32_t checksum(const Save& s){
 uint32_t h=checksumWord(2166136261u,s.version);
 for(const auto& r:s.records){
   h=checksumWord(h,r.best);h=checksumWord(h,r.plays);h=checksumWord(h,r.wins);
   h=checksumWord(h,r.level);h=checksumWord(h,r.seconds);
 }
 return h;
}
constexpr bool validStats(const Save& s){
 if(s.version!=1||s.checksum!=checksum(s))return false;
 for(const auto& r:s.records)if(r.wins>r.plays)return false;
 return true;
}
constexpr bool statsChecks(){
 Save s{1,{},0};s.checksum=checksum(s);
 if(!validStats(s)||s.checksum!=0xb8f9e304u)return false;
 ++s.records[0].best;
 if(validStats(s))return false;
 ++s.records[1].wins;s.checksum=checksum(s);
 return !validStats(s);
}
static_assert(statsChecks(),"Arcade V1 checksum and record validation");
void load(){
 Preferences p;Save s{};
 if(!p.begin(storageNamespace,true))return;
 const bool valid=readBlob(p,"stats",s)&&validStats(s);
 p.end();if(valid)data=s;
}
bool store(){data.checksum=checksum(data);return writeBlob("stats",data);}
enum Screen{List,TicMode,TicLevel,Detail,Play,Pause,Result,ChessGame,PacHigh,PacDifficulty,PacHelp,PacClear,ExtraStats,ExtraMode,ExtraHelp,Graphics};
Screen screen=List;int selected=0,choice=0;
struct GameState{uint32_t score,level,elapsed;int lives,other;float x,y,vx,vy,p,q,pv,qv;int gap; uint8_t impact; uint32_t burstAt; int burstX,burstY; bool bursting; uint32_t rally; bool passed;uint8_t snake[210];int length,dx,dy,nx,ny,food;uint32_t bricks;bool two,won,saved;};
GameState g{};uint32_t last=0,carry=0,rhythmEpoch=0,pauseAt=0;
uint8_t blocked=0;

void fenceInput(){
  Buttons::fence(millis());
  blocked=0;
  for(auto i:Buttons::physical)if(Buttons::state[i].raw||Buttons::state[i].down)blocked|=1u<<i;
}
void sound(unsigned ms){Buzzer::notify(millis(),ms,true);}
bool extra(){return selected==6||selected==7;}
inline bool extraModeSaved=true;
void open(){pacModeSaved=extraModeSaved=true;ArcadeExtra::load();load();loadPac();screen=List;selected=choice=0;fenceInput();}
void cleanup(){Chess::cancelSearch();carry=0;blocked=0;TicTacToe::match={};Buzzer::stopGamePulse();g={};ArcadeExtra::s={};Pac::s={};screen=List;}
void food(){int k=random(210);for(int j=0;j<210;++j){int candidate=(k+j)%210;bool used=false;for(int i=0;i<g.length;++i)used|=g.snake[i]==candidate;if(!used){g.food=candidate;return;}}}
void ball(){g.x=63;g.y=34;g.vx=2;g.vy=-1.5;}
void start(bool two=false){carry=0;choice=0;g={};rhythmEpoch=millis();if(selected==tic){TicTacToe::match={};last=millis();screen=Play;return;}g.two=two;g.level=1;g.lives=3;if(extra()){ArcadeExtra::s={};ArcadeExtra::serve();last=millis();screen=Play;return;}g.p=g.q=selected==1?36:64;g.gap=36;ball();g.bricks=0xffffff;g.length=3;g.snake[0]=70;g.snake[1]=69;g.snake[2]=68;g.dx=g.nx=1;food();if(selected==2){g.x=24;g.y=36;g.vy=0;g.p=127;g.gap=36;g.passed=false;g.lives=1;}if(selected==pac)Pac::reset();carry=0;last=millis();screen=Play;}
void finish(bool won){if(screen!=Play)return;g.won=won;last=millis();screen=Result;choice=0;fenceInput();if(extra()){int i=selected-ArcadeExtra::pinball;g.saved=ArcadeExtra::save(i,g.score,ArcadeExtra::modes[i]);sound(won?120:85);return;}if(selected==pac){pacBest=max(pacBest,g.score);g.saved=storePac();sound(140);return;}if(selected<0||selected>=pac)return;auto &r=data.records[selected];r.best=max(r.best,g.score);if(r.plays<UINT32_MAX)++r.plays;if(won&&r.wins<UINT32_MAX)++r.wins;r.level=max(r.level,g.level);r.seconds=max(r.seconds,g.elapsed/1000);g.saved=store();sound(won?120:85);}
void snake(){g.dx=g.nx;g.dy=g.ny;int x=g.snake[0]%21+g.dx,y=g.snake[0]/21+g.dy,k=y*21+x;bool eat=k==g.food;if(x<0||x>=21||y<0||y>=10){finish(false);return;}for(int i=0;i<g.length-!eat;++i)if(g.snake[i]==k){finish(false);return;}if(eat)++g.length;for(int i=g.length-1;i>0;--i)g.snake[i]=g.snake[i-1];g.snake[0]=k;if(eat){++g.score;g.level=1+g.score/5;if(g.length==210){finish(true);return;}food();sound(30);}}
bool down(Buttons::Action i){return !(blocked&(1u<<i))&&Buttons::state[i].down;}
constexpr float pongWallY(float y){return y<11?22-y:y>61?122-y:y;}
static_assert(pongWallY(9)==13&&pongWallY(63)==59&&pongWallY(61)==61,"Pong wall reflection");
void pong(){
 using ArcadeMotion::approach;
 g.pv=approach(g.pv,2.8f*(down(Buttons::Down)-down(Buttons::Up)),.55f);
 const float goal=g.vx>0?g.y+g.vy*constrain((119-g.x)/g.vx,0.f,8.f):36.f;
 float aiSpeed=1.15f+.23f*min(g.level,uint32_t(5));
 g.qv=approach(g.qv,g.two?2.8f*(down(Buttons::Right)-down(Buttons::Left)):constrain((goal-g.q)*.35f,-aiSpeed,aiSpeed),.55f);
 g.p=constrain(g.p+g.pv,17.f,54.f);g.q=constrain(g.q+g.qv,17.f,54.f);
 const float ox=g.x,oy=g.y,rawY=g.y+g.vy;g.x+=g.vx;g.y=rawY;
 if(g.impact)--g.impact;
 if(g.bursting&&uint32_t(g.elapsed-g.burstAt)>=240)g.bursting=false;
 if(g.y<11||g.y>61){g.y=pongWallY(g.y);g.vy=-g.vy;g.impact=3;g.burstAt=g.elapsed;g.burstX=g.x;g.burstY=g.y;g.bursting=true;}
 bool left=g.vx<0;const float plane=left?8:119;
 if(left?(ox>=plane&&g.x<=plane):(ox<=plane&&g.x>=plane)){
   const auto contact=ArcadeMotion::intersectVertical(ox,oy,g.x,rawY,plane);
   const float hit=pongWallY(contact.y),center=left?g.p:g.q;
   if(contact.hit&&fabsf(hit-center)<=10){
     ++g.rally;g.level=1+min(uint32_t(4),g.rally/4);
     g.x=2*plane-g.x;g.vx=(left?1:-1)*min(5.f,2.f+.17f*g.rally);
     g.vy=constrain((hit-center)*.29f+(left?g.pv:g.qv)*.35f,-4.f,4.f);g.impact=4;g.burstAt=g.elapsed;g.burstX=g.x;g.burstY=g.y;g.bursting=true;sound(24);
   }
 }
 if(g.x<0||g.x>127){bool point=g.x>127;if(point)++g.score;else ++g.other;
   if(g.score==7||g.other==7){finish(point);return;}
   g.rally=0;g.level=1;ball();if(!point)g.vx=-2;sound(52);
 }
}
int flappyHalf(){return 11-int(min(uint32_t(3),(g.level-1)/2));}
void flappy(){
 g.vy=min(4.4f,g.vy+.28f);g.y+=g.vy;g.p-=1.45f+min(1.8f,g.score*.055f);
 const int half=flappyHalf();
 if(g.y-3<10||g.y+3>63||(g.p<27&&g.p+13>20&&(g.y-3<g.gap-half||g.y+3>g.gap+half))){finish(false);return;}
 if(!g.passed&&g.p+13<=20){g.passed=true;++g.score;g.level=1+g.score/5;sound(22);}
 if(g.p<-13){g.p=random(108,128);g.gap=constrain(g.gap+int(random(-12,13)),24,50);g.passed=false;}
}
void breakout(){
 const float motion=3.f*(down(Buttons::Right)-down(Buttons::Left));
 // Four substeps keep travel below one pixel per axis at normal ball speeds.
 for(int sub=0;sub<4;++sub){
   g.p=constrain(g.p+motion*.25f,10.f,117.f);
   const float ox=g.x,oy=g.y;
   g.x+=g.vx*.25f;g.y+=g.vy*.25f;
   if(g.x<2||g.x>125){g.x=constrain(g.x,2.f,125.f);g.vx=g.x==2?fabsf(g.vx):-fabsf(g.vx);}
   if(g.y<12){g.y=12;g.vy=fabsf(g.vy);}
   for(int k=0;k<24;++k){
     if(!(g.bricks&(1u<<k)))continue;
     // Drawn brick bounds expanded by the rendered ball's two-pixel radius.
     const float l=(k%8)*16-2,r=l+18,t=10+(k/8)*6,b=t+8;
     if(g.x<l||g.x>r||g.y<t||g.y>b)continue;
     if((ox<l&&g.vx>0)||(ox>r&&g.vx<0)){g.x=ox;g.vx=-g.vx;}
     else{g.y=oy;g.vy=-g.vy;}
     g.bricks&=~(1u<<k);g.score+=10;sound(20);
     if(!g.bricks){if(g.level==5)finish(true);else{++g.level;g.bricks=0xffffff;ball();g.vx+=g.level*.25f;}return;}
     break;
   }
   if(oy<=57&&g.y>=57&&g.vy>0&&fabsf(g.x-g.p)<=12){
     const float hit=g.x-g.p;g.y=57;g.vy=-min(4.f,1.5f+g.level*.35f);g.vx=hit*.24f;
   }
   if(g.y>=66){if(--g.lives<=0)finish(false);else{ball();sound(65);}return;}
 }
}
void pacStep(){
 auto &s=Pac::s;const uint32_t dt=100; s.phase+=dt;
 s.power=s.power>dt?s.power-dt:0;s.grace=s.grace>dt?s.grace-dt:0;
 if(s.turn>=0&&Pac::path(Pac::neighbor(s.player,s.turn)))s.dir=s.turn;
 if(s.dir>=0&&Pac::path(Pac::neighbor(s.player,s.dir))){s.player=Pac::neighbor(s.player,s.dir);s.mouth=!s.mouth;}
 int item=s.dots[s.player];if(item){s.dots[s.player]=0;--s.left;g.score+=item==2?50:10;if(item==2){s.power=6500-500*Pac::difficulty;sound(100);}else sound(15);}
 ++s.beat;int cadence=max(2,5-Pac::difficulty-int(min(g.level-1,uint32_t(2))));
 for(int i=0;i<3;i++){
   bool hit=s.ghost[i]==s.player;
   if(!hit&&(s.beat+i)%uint32_t(cadence+(s.power?2:0))==0){s.ghost[i]=Pac::moveGhost(i);hit=s.ghost[i]==s.player;}
   if(hit&&s.power){s.ghost[i]=Pac::home[i];if(s.ghost[i]==s.player){for(int j=0;j<3;j++)if(Pac::home[j]!=s.player){s.ghost[i]=Pac::home[j];break;}}g.score+=200;sound(120);}
   else if(hit&&!s.grace){sound(85);if(!--g.lives){finish(false);return;}Pac::positions();break;}
 }
 if(!s.left){pacBest=max(pacBest,g.score);g.saved=storePac();screen=PacClear;fenceInput();sound(150);}
}
void rhythmMark(int rating){
 using namespace ArcadeExtra;
 if(!mark(s,modes[1],rating,g.elapsed)||!rating)return;
 g.score+=rating*50+s.combo*2;
 sound(rating==2?40:20);
}
void extraStep(uint32_t dt){
 using namespace ArcadeExtra;
 const int mode=modes[selected-pinball];
 if(selected==rhythm){
   while(s.note<count(mode)&&g.elapsed>uint32_t(beat(mode,s.note)+lateWindow(mode))+Buttons::debounce)rhythmMark(0);
   if(s.note==count(mode))finish(true);
   return;
 }
 s.carry+=min(dt,uint32_t(64));
 while(s.carry>=8){
   s.carry-=8;
   moveFlipper(false,down(Buttons::Left),.008f);
   moveFlipper(true,down(Buttons::Right),.008f);
   if(!s.live)continue;
   if(!isfinite(s.x)||!isfinite(s.y)||!isfinite(s.vx)||!isfinite(s.vy)){serve();return;}
   s.vx=constrain(s.vx,-220.f,220.f);
   s.vy=constrain(s.vy,-260.f,260.f);
   const float ox=s.x,oy=s.y;
   s.vy=constrain(s.vy+(250+mode*55)*.008f,-260.f,260.f);
   s.x+=s.vx*.008f;s.y+=s.vy*.008f;
   if(!isfinite(s.x)||!isfinite(s.y)||!isfinite(s.vx)||!isfinite(s.vy)){serve();return;}
   if(s.x<7||s.x>120){
     const float plane=s.x<7?7.f:120.f;
     const auto hit=ArcadeMotion::intersectVertical(ox,oy,s.x,s.y,plane);
     const float e=.90f+mode*.025f;
     if(hit.hit){
       const float remaining=.008f*float(1-hit.t);
       s.vx=-s.vx*e;
       s.x=plane+s.vx*remaining;
       s.y=hit.y+s.vy*remaining;
     }else{
       s.x=plane;
       if(plane==7?s.vx<0:s.vx>0)s.vx=-s.vx*e;
     }
   }
   if(s.y<13){s.y=13;s.vy=fabsf(s.vy);}
   for(int i=0;i<3;++i){float x=s.x-bx[i],y=s.y-by[i],d=x*x+y*y;if(d>=49)continue;
     if(d<.01f){x=0;y=-1;d=1;}
     float len=sqrtf(d);x/=len;y/=len;s.x=bx[i]+x*7;s.y=by[i]+y*7;
     float v=s.vx*x+s.vy*y;if(v<0){s.vx=constrain(s.vx-2.1f*v*x,-220.f,220.f);s.vy=constrain(s.vy-2.1f*v*y,-260.f,260.f);
       if(!s.bumper[i]||uint32_t(g.elapsed-s.bumper[i])<0x80000000u){s.bumper[i]=(g.elapsed+140)?g.elapsed+140:1;
         // Preserve the five-hit bonus cadence at the integer limit.
         s.hits=s.hits==INT_MAX?INT_MAX-4:s.hits+1;
         const unsigned points=(s.hits%5==0)?60:10;g.score=min(UINT32_MAX-points,g.score)+points;sound(25);}}
   }
   const bool leftHit=flip(false);
   const bool rightHit=flip(true);
   if(leftHit||rightHit)sound(24);
   if(s.y>58){if(--g.lives==0)finish(false);else{serve();sound(70);}return;}
 }
}
void pauseGame(){
 pauseAt=millis();if(selected==ArcadeExtra::rhythm)g.elapsed=pauseAt-rhythmEpoch;
 Buzzer::stopGamePulse();
 screen=Pause;choice=0;
}
void resumeGame(){
 last=millis();if(selected==ArcadeExtra::rhythm)rhythmEpoch+=last-pauseAt;
 screen=Play;
}
void extraInput(Buttons::Action i){
 using namespace ArcadeExtra;
 if(selected==pinball){if(i==Buttons::Ok&&!s.live){s.live=true;s.carry=0;s.vx=-105.f;s.vy=-195.f;last=millis();sound(18);}return;}
 if(i==Buttons::Ok){pauseGame();return;}
 int l=i==Buttons::Left?0:i==Buttons::Up?1:i==Buttons::Down?2:i==Buttons::Right?3:-1;
 int mode=modes[1];if(l<0||s.note>=count(mode))return;
 const uint32_t at=Buttons::state[i].started-rhythmEpoch;
 if(at<1400||at>uint32_t(beat(mode,count(mode)-1)+500))return;
 g.elapsed=millis()-rhythmEpoch;
 while(s.note<count(mode)&&int(at)-beat(mode,s.note)>lateWindow(mode))rhythmMark(0);
 if(s.note==count(mode)){finish(true);return;}
 const int delta=int(at)-beat(mode,s.note);
 const int rating=judge(mode,delta);
 if(rating&&lane(mode,s.note)==l){rhythmMark(rating);if(s.note==count(mode))finish(true);}
}
void drawExtra(){
 using namespace ArcadeExtra;
 int mode=modes[selected-pinball];
 char stat[24];snprintf(stat,sizeof stat,"%lu / %d",(unsigned long)g.score,selected==pinball?g.lives:s.combo);drawStatusBar(names[selected],stat);
 if(selected==pinball){
   oled.drawFastVLine(5,12,42,1);oled.drawFastVLine(122,12,42,1);
   for(int i=0;i<3;++i){if(g.elapsed<s.bumper[i])oled.fillCircle(bx[i],by[i],5,1);else oled.drawCircle(bx[i],by[i],5,1);}
   for(int i=0;i<2;++i){auto f=flipper(i);oled.drawLine(f.x,f.y,f.ex,f.ey,1);}
   if(isfinite(s.x)&&isfinite(s.y)&&s.x>=2&&s.x<=125&&s.y>=12&&s.y<=61)GameGfx::orb(s.x,s.y,2);
   if(!s.live){oled.setCursor(32,32);oled.print(Layout::tr("OK Lempar","OK Launch"));}return;
 }
 if(g.elapsed<1400){oled.setCursor(43,28);oled.print(Layout::tr("SIAP ","READY "));oled.print(g.elapsed<700?2:1);}
 for(int i=0;i<4;++i){oled.drawRect(2+i*32,43,29,10,1);oled.setCursor(13+i*32,44);oled.write("<^v>"[i]);}
 for(int n=s.note;n<count(mode);++n){int ahead=beat(mode,n)-int(g.elapsed);if(ahead>1000-mode*140)break;int y=46-ahead*33/(1000-mode*140);if(y>=12&&y<=51)oled.fillRect(5+32*lane(mode,n),y-1,6,3,1);}
 if(s.flash>g.elapsed){oled.setCursor(82,12);oled.print(s.judgment==2?Layout::tr("TEPAT","PERFECT"):s.judgment==1?Layout::tr("BAGUS","GOOD"):Layout::tr("LEWAT","MISS"));}
}
void tick(){if(screen==ChessGame){Chess::tick();return;}uint32_t now=millis();if(screen!=Play)return;if(extra()){uint32_t dt=now-last;last=now;g.elapsed=selected==ArcadeExtra::rhythm?now-rhythmEpoch:g.elapsed+dt;extraStep(dt);return;}if(selected==tic){using namespace TicTacToe;if(autoTurn()&&now-last>=450){int at=pick(match,level);last=now;if(at>=0){match.cursor=at;if(match.place()){sound(18);if(match.result){screen=Result;choice=0;fenceInput();}}}}return;}uint32_t step=selected==0?max(65,225-int(g.level)*15):selected==pac?100:28;if(selected<0||selected>pac)return;
 const uint32_t dt=now-last;last=now;g.elapsed+=dt;
 carry=min(carry+min(dt,step*4),step*4);
 using Update=void(*)();static constexpr Update updates[]={snake,pong,flappy,breakout,pacStep};
 for(int n=0;n<4&&screen==Play&&carry>=step;++n){carry-=step;updates[selected]();}}
constexpr bool validAction(int i){
 switch(i){case Buttons::Up:case Buttons::Down:case Buttons::Left:case Buttons::Right:
 case Buttons::Ok:case Buttons::Back:return true;default:return false;}
}
static_assert(validAction(Buttons::Ok)&&validAction(Buttons::Back)&&validAction(Buttons::Up)&&
 validAction(Buttons::Down)&&validAction(Buttons::Left)&&validAction(Buttons::Right)&&
 !validAction(-1)&&!validAction(6),"Arcade logical input routing");
void input(int i,bool held){if(!validAction(i)||selected<0||selected>=total)return;if(screen==ChessGame){Chess::input(i,held);if(menu){Chess::cancelSearch();menu=false;cleanup();}return;}if(held)return;
 const bool vertical=i==Buttons::Up||i==Buttons::Down;
 if(screen==TicMode||screen==TicLevel){if(i==Buttons::Back){if(screen==TicLevel){screen=TicMode;choice=0;}else cleanup();return;}int n=screen==TicMode?GameModes::Count:2;if(vertical)choice=(choice+n+(i==Buttons::Down?1:-1))%n;if(i==Buttons::Ok){if(screen==TicLevel){TicTacToe::level=choice;start();}else{TicTacToe::mode=choice;if(choice==GameModes::HumanAI){screen=TicLevel;choice=TicTacToe::level;}else start();}}return;}
 if(screen==Graphics){if(vertical)choice=(choice+4+(i==Buttons::Down?1:-1))%4;if(i==Buttons::Ok){GameGfx::quality=GameGfx::effective=choice;}if(i==Buttons::Ok||i==Buttons::Back)screen=List;return;}if(screen==Play){if(selected==tic){
 if(TicTacToe::autoTurn())return;
 if(i==Buttons::Ok){if(TicTacToe::match.place()){last=millis();sound(18);if(TicTacToe::match.result){screen=Result;choice=0;}}}
 else TicTacToe::match.move((i==Buttons::Right)-(i==Buttons::Left),(i==Buttons::Down)-(i==Buttons::Up));
 return;}
 if(i==Buttons::Back)return;if(extra()){extraInput(static_cast<Buttons::Action>(i));return;}if(selected==pac&&i!=Buttons::Ok)Pac::s.turn=i==Buttons::Up?0:i==Buttons::Down?1:i==Buttons::Left?2:3;if(selected==0){int dx=(i==Buttons::Right)-(i==Buttons::Left),dy=(i==Buttons::Down)-(i==Buttons::Up);if((dx||dy)&&!(dx==-g.dx&&dy==-g.dy)){g.nx=dx;g.ny=dy;}}if(selected==2&&i==Buttons::Ok){g.vy=-2.9f;sound(18);}return;}sound(18);if(screen==List){if(vertical)selected=(selected+total+(i==Buttons::Down?1:-1))%total;if(i==Buttons::Back||(i==Buttons::Ok&&selected==back))menu=true;else if(i==Buttons::Ok){if(selected==8){screen=Graphics;choice=GameGfx::quality;}else if(selected==tic){screen=TicMode;choice=0;}else if(selected==chess){screen=ChessGame;Chess::open();}else{screen=Detail;choice=0;}}return;}if(extra()){
 auto &mode=ArcadeExtra::modes[selected-ArcadeExtra::pinball];
 if(screen==ExtraStats||screen==ExtraHelp){if(i==Buttons::Ok||i==Buttons::Back){screen=Detail;choice=0;}return;}
 if(screen==ExtraMode){if(vertical)choice=(choice+4+(i==Buttons::Down?1:-1))%4;if(i==Buttons::Ok){extraModeSaved=ArcadeExtra::save(selected-ArcadeExtra::pinball,0,choice);}if(i==Buttons::Ok||i==Buttons::Back){screen=Detail;choice=2;}return;}
 if(screen==Detail){if(i==Buttons::Back){cleanup();return;}if(vertical)choice=(choice+5+(i==Buttons::Down?1:-1))%5;if(i==Buttons::Ok){if(choice==0)start();else if(choice==1)screen=ExtraStats;else if(choice==2){screen=ExtraMode;choice=mode;}else if(choice==3)screen=ExtraHelp;else cleanup();}return;}
 }if(selected==pac){
 if(screen==PacClear){if(i==Buttons::Ok){if(g.level<999)++g.level;Pac::reset();carry=0;last=millis();screen=Play;}else if(i==Buttons::Back||i==Buttons::Left||i==Buttons::Right){cleanup();}return;}
 if(screen==PacHigh||screen==PacHelp){if(i==Buttons::Ok||i==Buttons::Back){choice=0;screen=Detail;}return;}
 if(screen==PacDifficulty){if(vertical)choice=(choice+4+(i==Buttons::Down?1:-1))%4;if(i==Buttons::Ok){const int previous=Pac::difficulty;Pac::difficulty=choice;pacModeSaved=storePac();if(!pacModeSaved)Pac::difficulty=previous;}if(i==Buttons::Ok||i==Buttons::Back){choice=2;screen=Detail;}return;}
 if(screen==Detail){if(i==Buttons::Back){cleanup();return;}if(vertical)choice=(choice+5+(i==Buttons::Down?1:-1))%5;if(i==Buttons::Ok){switch(choice){case 0:start();break;case 1:screen=PacHigh;break;case 2:screen=PacDifficulty;choice=Pac::difficulty;break;case 3:screen=PacHelp;break;default:cleanup();}}return;}

 }if(i==Buttons::Back){if(screen==Pause){resumeGame();}else cleanup();return;}int count=screen==Detail?(selected==1?GameModes::Count:2):screen==Pause?3:2;if(vertical)choice=(choice+count+(i==Buttons::Down?1:-1))%count;if(i!=Buttons::Ok)return;if(screen==Detail){if(selected==1){start(choice==GameModes::Humans);}else if(choice==count-1)cleanup();else start(choice==1);}else if(screen==Pause){if(choice==0){resumeGame();}else if(choice==1)start(g.two);else cleanup();}else if(choice==0)start(g.two);else cleanup();}
// Shared debounced hardware samples; never dispatch raw GPIO as gameplay input.
int routedKey=-1;
bool routedLong=false;
void routeButtons(){
  routedKey=-1;routedLong=false;
  for(auto i:Buttons::physical){
    const auto &b=Buttons::state[i];
    const uint8_t bit=1u<<i;
    if(blocked&bit){if(!b.raw&&!b.down&&millis()-b.changed>=Buttons::debounce)blocked&=~bit;continue;}
    const auto before=screen;
    const auto chessBefore=Chess::screen;
    if(i==Buttons::Ok){
      if(b.held){
        routedKey=i;routedLong=true;
        Buttons::logDispatch(i,Buttons::Back,true,"GAME");
        if(screen==Play){pauseGame();}
        else if(screen==ChessGame&&(Chess::screen==Chess::Board||Chess::screen==Chess::Promotion||Chess::screen==Chess::Confirm))input(Buttons::Ok,true);
        else input(Buttons::Back,false);
        fenceInput();
        Buzzer::stopGamePulse();
        break;
      }
      if(b.released&&!b.sent){routedKey=i;Buttons::logDispatch(i,i,false,"GAME");input(i,false);}
    }else if(b.pressed){routedKey=i;Buttons::logDispatch(i,i,false,"GAME");input(i,false);}
    if(menu||screen!=before||(screen==ChessGame&&Chess::screen!=chessBefore)){
      fenceInput();
      if(screen==Pause||screen==List||menu||(screen==ChessGame&&Chess::screen==Chess::Pause))Buzzer::stopGamePulse();
      break;
    }
    if(routedKey>=0&&(screen!=Play||i==Buttons::Ok))break;
  }
}
void drawScene(){if(screen==Graphics){drawStatusBar("GRAPHICS","SESSION");drawMenuList(choice,4,[](int i){static const char* q[]={"LOW","NORMAL","HIGH","ULTRA"};return q[i];});return;}if(screen==ChessGame){Chess::draw();return;}if(screen==List){char pos[8];snprintf(pos,sizeof pos,"%d/%d",selected+1,total);drawStatusBar("GAME CENTER",pos);drawMenuList(selected,total,[](int i){return names[i];});return;}if(extra()){
 if(screen==Play){drawExtra();return;}
 if(screen==Result){
   using namespace ArcadeExtra;
   drawStatusBar(names[selected],g.saved?Layout::tr("SELESAI","FINISHED"):Layout::tr("GGL SIMPAN","SAVE ERR"));
   oled.setCursor(0,11);oled.printf("%s %lu",Layout::tr("Skor","Score"),(unsigned long)g.score);
   oled.setCursor(0,20);oled.printf("%s %lu",Layout::tr("Rekor","Best"),(unsigned long)records[selected-pinball].best);
   oled.setCursor(0,29);
   if(selected==rhythm){int accuracy=s.note?(100*s.perfect+50*s.good)/s.note:0;oled.printf(Layout::tr("T%d B%d L%d %d%% R%d","P%d G%d M%d %d%% C%d"),s.perfect,s.good,s.miss,accuracy,s.maxCombo);}
   else oled.printf("%s %d",Layout::tr("Benturan","Hits"),s.hits);
   drawMenuRow(38,Layout::tr("ULANGI","RESTART"),choice==0);
   drawMenuRow(47,Layout::tr("KELUAR","EXIT"),choice==1);return;
 }
 if(screen==Detail){drawStatusBar(names[selected],!extraModeSaved?Layout::tr("GGL SIMPAN","SAVE ERR"):selected==ArcadeExtra::pinball?Layout::tr("SIMULASI","SIMULATION"):Layout::tr("ARKADE","ARCADE"));drawMenuList(choice,5,[](int i){return i==0?Layout::tr("MULAI","START GAME"):i==1?Layout::tr("REKOR","HIGH SCORE"):i==2?Layout::tr("KESULITAN","DIFFICULTY"):i==3?Layout::tr("CARA MAIN","HOW TO PLAY"):Layout::tr("KEMBALI","BACK");});return;}
 if(screen==ExtraMode){drawStatusBar(Layout::tr("KESULITAN","DIFFICULTY"),"");drawMenuList(choice,4,[](int i){return i==0?Layout::tr("MUDAH","EASY"):i==1?Layout::tr("NORMAL","NORMAL"):i==2?Layout::tr("SULIT","HARD"):Layout::tr("AHLI","EXPERT");});return;}
 if(screen==ExtraStats||screen==ExtraHelp){drawStatusBar(names[selected],"");oled.setCursor(0,15);if(screen==ExtraStats){oled.print(Layout::tr("REKOR: ","BEST: "));oled.println(ArcadeExtra::records[selected-6].best);}else if(selected==6){oled.println(Layout::tr("OK Lempar bola","OK Launch ball"));oled.println(Layout::tr("Tahan kiri/kanan","Hold Left/Right"));oled.println(Layout::tr("5 benturan: bonus","5 bumper hits: bonus"));}else{oled.println(Layout::tr("Jalur: kiri ^ v kanan","Lanes: Left ^ v Right"));oled.println(Layout::tr("Tekan di garis","Tap at target line"));oled.println(Layout::tr("OK: Jeda","OK: Pause"));}return;}
 }if(selected==pac){
 if(screen==Play){Pac::render(g.score,g.level,g.lives);return;}
 if(screen==Detail){drawStatusBar("PAC-MAN",pacModeSaved?"ARCADE":"SAVE ERR");drawMenuList(choice,5,[](int i){static const char* items[]={"START GAME","HIGH SCORE","DIFFICULTY","HOW TO PLAY","BACK"};return items[i];});return;}
 if(screen==PacDifficulty){drawStatusBar("DIFFICULTY","");drawMenuList(choice,4,[](int i){return Pac::modes[i];});return;}
 if(screen==PacHigh||screen==PacHelp||screen==PacClear){drawStatusBar("PAC-MAN",screen==PacClear?(g.saved?"CLEAR":"SAVE ERR"):"");oled.setCursor(0,15);if(screen==PacHigh){oled.print("HIGH SCORE: ");oled.println(pacBest);}else if(screen==PacHelp){oled.println(Layout::tr("^v<> Arah","^v<> Move"));oled.println("Eat dots; avoid ghosts");oled.println("Big dots: eat ghosts");}else{oled.println("LEVEL COMPLETE!");oled.println(Layout::tr("OK Lanjut","OK Next"));}return;}
 }if(screen!=Play){char status[22];if(screen==Detail&&selected<pac)snprintf(status,sizeof status,"%s %lu",Layout::tr("REKOR","BEST"),(unsigned long)data.records[selected].best);else if(screen==Pause)snprintf(status,sizeof status,"%s",Layout::tr("JEDA","PAUSED"));else snprintf(status,sizeof status,"%s %s",g.won?Layout::tr("MENANG","WIN"):Layout::tr("SELESAI","OVER"),g.saved?"":Layout::tr("GGL SIMPAN","SAVE ERR"));drawStatusBar(names[selected],status);int n=screen==Detail?(selected==1?GameModes::Count:2):screen==Pause?3:2;drawMenuList(choice,n,[&](int i)->const char*{if(screen==Detail)return i==n-1?"BACK":i==1?"TWO PLAYERS":selected==1?"PLAY VS AI":"PLAY";if(screen==Pause)return i==0?Layout::tr("LANJUTKAN","RESUME"):i==1?Layout::tr("MULAI ULANG","RESTART"):Layout::tr("KELUAR","EXIT GAME");return i==0?Layout::tr("MAIN LAGI","PLAY AGAIN"):Layout::tr("KELUAR","EXIT GAME");});return;}
 char stat[22];snprintf(stat,sizeof stat,"S%lu L%lu %d",(unsigned long)g.score,(unsigned long)g.level,selected==1?g.other:g.lives);drawStatusBar(names[selected],stat);
 if(selected==0){
  if(GameGfx::effective>=2)for(int y=12;y<64;y+=10)for(int x=0;x<128;x+=12)oled.drawPixel(x,y,1);
  for(int i=g.length-1;i>=0;--i){int x=1+g.snake[i]%21*6,y=13+g.snake[i]/21*5;oled.drawRect(x,y,5,4,1);if(i==0){oled.fillRect(x+1,y+1,3,2,1);oled.drawPixel(x+2+g.dx,y+1+(g.dy>0),0);}else if(i%2==0)oled.drawPixel(x+2,y+1,1);}
  int x=3+g.food%21*6,y=15+g.food/21*5;oled.drawCircle(x,y,1+(g.elapsed/180)%2,1);
 }else if(selected==1){
  for(int y=12;y<64;y+=5)oled.drawFastVLine(63,y,2,1);
  GameGfx::bevel(3,g.p-8,5,17);GameGfx::bevel(120,g.q-8,5,17);
  for(int i=1;i<=GameGfx::effective;++i){int x=g.x-g.vx*i,y=g.y-g.vy*i;if(x>8&&x<120&&y>11&&y<64)oled.drawPixel(x,y,1);}
  GameGfx::orb(g.x,g.y,2);if(g.impact){oled.drawCircle(g.x,g.y,7-g.impact,1);}
  if(g.bursting)GameGfx::burst(g.burstX,g.burstY,uint32_t(g.elapsed-g.burstAt));
 }else if(selected==2){
  if(GameGfx::effective>=2)for(int i=0;i<3;++i){int x=(130+i*42-int(g.elapsed/85%130))%130;oled.drawFastHLine(x,17+i*9,9,1);oled.drawFastHLine(x+3,16+i*9,4,1);}
  int half=flappyHalf();GameGfx::bevel(g.p,10,13,g.gap-half-10);GameGfx::bevel(g.p,g.gap+half,13,64-g.gap-half);
  oled.drawFastHLine(g.p-1,g.gap-half-1,15,1);oled.drawFastHLine(g.p-1,g.gap+half,15,1);
  int y=int(g.y);static constexpr uint8_t bird[2][7]={{0x38,0x74,0xfd,0xfe,0x78,0x30,0},{0x18,0x34,0x7d,0xfe,0xf8,0x60,0}};GameGfx::sprite(20,y-3,bird[g.elapsed/84%2],7,sizeof bird[0]);oled.drawPixel(25,y-2,0);
 }else{
  for(int i=0;i<24;++i)if(g.bricks&(1u<<i))GameGfx::bevel(i%8*16,12+i/8*6,15,5,3+2*(i/8));
  GameGfx::bevel(g.p-10,59,21,5);GameGfx::orb(g.x,g.y,2);
 }
}
void draw(){if(selected<0||selected>=total||screen<List||screen>Graphics)return;
 if(selected==1&&screen==Detail){drawStatusBar("PONG",Layout::tr("MODE","MODE"));drawMenuList(choice,GameModes::Count,GameModes::label);NavHint::menu();return;}
 if(screen==TicMode||screen==TicLevel){drawStatusBar(screen==TicMode?Layout::tr("PILIH MODE","SELECT MODE"):Layout::tr("LEVEL AI","AI LEVEL"),"");drawMenuList(choice,screen==TicMode?GameModes::Count:2,[&](int i){return screen==TicMode?GameModes::label(i):i?Layout::tr("SULIT","HARD"):Layout::tr("MUDAH","EASY");});NavHint::menu();return;}
 if(selected==tic&&screen==Play){TicTacToe::drawBoard();return;}
 if(selected==tic&&screen==Pause){
   drawStatusBar(TicTacToe::title,"");
   centered(11,Layout::tr("JEDA","PAUSED"));
   drawMenuRow(22,Layout::tr("LANJUTKAN","RESUME"),choice==0);
   drawMenuRow(33,Layout::tr("ULANGI","RESTART"),choice==1);
   drawMenuRow(44,Layout::tr("KELUAR","EXIT GAME"),choice==2);
   NavHint::pause();return;
 }
 if(selected==tic&&screen==Result){TicTacToe::drawResult(choice);return;}
 drawScene();
 if(screen==Play&&extra()){drawMenuFooter(selected==ArcadeExtra::rhythm?Layout::tr("OK:Jeda","OK:Pause"):Layout::tr("Tahan OK:Jeda","Hold OK:Pause"));}
 else if(screen==Pause)NavHint::pause();
 else if(screen==PacClear)drawMenuFooter(Layout::tr("OK Lanjut; <> Keluar","OK Next; <> Exit"));
 else if(screen==ExtraHelp||screen==ExtraStats||screen==PacHigh||screen==PacHelp)drawMenuFooter(NavHint::back());
 else if(screen!=ChessGame&&screen!=Play)NavHint::menu();
}
}
