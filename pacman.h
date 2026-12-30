#pragma once
namespace Pac {
constexpr int W=16,H=10,N=W*H;
constexpr char maze[H][W+1]={
"################",
"#o....#.......o#",
"#.##..#..###...#",
"#..............#",
"#..##.####.##..#",
"#..............#",
"#.###..##..###.#",
"#......##......#",
"#o............o#",
"################"};
constexpr int neighbor(int p,int d){return d==0?p-W:d==1?p+W:d==2?p-1:p+1;}
constexpr bool path(int p){return p>=0&&p<N&&maze[p/W][p%W]!='#';}
constexpr int spawn=8*W+7;
constexpr int home[]={3*W+3,3*W+12,5*W+8};
constexpr bool connected(){bool seen[N]={};int q[N]={spawn},n=1;seen[spawn]=true;for(int i=0;i<n;i++)for(int d=0;d<4;d++){int k=neighbor(q[i],d);if(path(k)&&!seen[k]){seen[k]=true;q[n++]=k;}}for(int i=0;i<N;i++)if(path(i)!=seen[i])return false;return true;}
static_assert(connected()&&path(home[0])&&path(home[1])&&path(home[2]),"Pac-Man maze disconnected");
const char* const modes[]={"EASY","NORMAL","HARD","EXPERT"};
int difficulty=1;
struct State{uint8_t dots[N];int player,ghost[3],dir,turn,left;uint32_t beat,power,phase,grace,clear;bool mouth;};
State s{};
void positions(){s.player=spawn;s.dir=s.turn=-1;s.beat=s.phase=s.power=0;s.grace=1000;for(int i=0;i<3;i++)s.ghost[i]=home[i];}
void reset(){s={};positions();for(int i=0;i<N;i++)if(path(i)&&i!=spawn){s.dots[i]=maze[i/W][i%W]=='o'?2:1;++s.left;}}
void distances(int target,uint8_t (&dist)[N]){memset(dist,255,N);uint8_t q[N];int n=1;q[0]=target;dist[target]=0;for(int i=0;i<n;i++)for(int d=0;d<4;d++){int k=neighbor(q[i],d);if(path(k)&&dist[k]==255){dist[k]=dist[q[i]]+1;q[n++]=k;}}}
int moveGhost(int i){bool flee=s.power,scatter=s.phase%9500<2300;int goal=scatter&&!flee?home[i]:s.player;
 if(!scatter&&!flee&&difficulty>=1&&i==1&&s.dir>=0){for(int j=0;j<2;j++){int a=neighbor(goal,s.dir);if(!path(a))break;goal=a;}}
 if(!scatter&&!flee&&difficulty>=2&&i==2&&abs(s.ghost[i]%W-s.player%W)+abs(s.ghost[i]/W-s.player/W)<4)goal=home[i];
 uint8_t dist[N];distances(goal,dist);int from=s.ghost[i],best=from,value=flee?-1:256;for(int j=0;j<4;j++){int k=neighbor(from,(j+i)%4);if(path(k)&&(flee?dist[k]>value:dist[k]<value)){best=k;value=dist[k];}}return best;}
void render(uint32_t score,uint32_t level,int lives){for(int p=0;p<N;p++){int x=p%W*6,y=p/W*6+2;if(!path(p)){GameGfx::bevel(x,y,6,6,4);}else if(s.dots[p]==1)oled.drawPixel(x+2,y+2,1);else if(s.dots[p]==2){oled.drawCircle(x+2,y+2,1,1);if((s.phase/200)%2)oled.drawPixel(x+2,y+2,1);}}
 int x=s.player%W*6,y=s.player/W*6+2;oled.fillCircle(x+2,y+2,2,1);if(s.mouth&&s.dir>=0){int dx=(s.dir==3)-(s.dir==2),dy=(s.dir==1)-(s.dir==0);oled.drawLine(x+2,y+2,x+2+2*dx,y+2+2*dy,0);}
 for(int i=0;i<3;i++){x=s.ghost[i]%W*6;y=s.ghost[i]/W*6+2;oled.fillRect(x,y+1,5,4,1);oled.drawFastHLine(x+1,y,3,1);oled.drawPixel(x+1,y+2,0);oled.drawPixel(x+3,y+2,0);if(s.power)oled.drawFastHLine(x,y+3,5,0);else {oled.drawPixel(x+2,y+4,0);oled.drawPixel(x+(i*2),y+4,0);}}
 oled.drawFastVLine(96,2,60,1);oled.setCursor(98,3);oled.print("SCORE");oled.setCursor(98,13);oled.print(score%100000u);oled.setCursor(98,26);oled.print("L");oled.print(level);oled.setCursor(98,38);oled.print("HP");oled.print(lives);if(s.power){oled.setCursor(98,52);oled.print("POWER");}}
}
