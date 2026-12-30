#pragma once
namespace TicTacToe {
constexpr char title[]="TIC-TAC-TOE";
constexpr int lines[8][3]={{0,1,2},{3,4,5},{6,7,8},{0,3,6},{1,4,7},{2,5,8},{0,4,8},{2,4,6}};
struct Match {
  char cells[9]{};
  char turn='X', result=0;
  int cursor=0;
  constexpr char outcome() const {
    for(const auto& line:lines)
      if(cells[line[0]]&&cells[line[0]]==cells[line[1]]&&cells[line[0]]==cells[line[2]])return cells[line[0]];
    for(char cell:cells)if(!cell)return 0;
    return '=';
  }
  constexpr bool place(){
    if(result||cursor<0||cursor>=9||cells[cursor])return false;
    cells[cursor]=turn;
    result=outcome();
    if(!result)turn=turn=='X'?'O':'X';
    return true;
  }
  constexpr void move(int dx,int dy){
    int x=cursor%3+dx,y=cursor/3+dy;
    if(x>=0&&x<3&&y>=0&&y<3)cursor=y*3+x;
  }
};
constexpr bool testWins(){
  for(const auto& line:lines)for(char symbol:{'X','O'}){
    Match m{};for(int i:line)m.cells[i]=symbol;
    if(m.outcome()!=symbol)return false;
  }
  return true;
}
constexpr bool testPlay(){
  Match m{};
  m.cursor=-1;if(m.place())return false;
  m.cursor=9;if(m.place())return false;
  m.cursor=0;
  m.move(-1,0);m.move(0,-1);
  if(m.cursor!=0||!m.place()||m.turn!='O'||m.place()||m.turn!='O')return false;
  m.move(1,0);m.move(0,1);
  if(m.cursor!=4||!m.place()||m.cells[4]!='O'||m.turn!='X')return false;
  m=Match{};
  for(int i:{0,1,2,4,3,5,7,6,8}){m.cursor=i;if(!m.place())return false;}
  return m.result=='='&&!m.place()&&Match{}.turn=='X'&&!Match{}.result;
}
static_assert(testWins(),"Tic-Tac-Toe winning lines");
static_assert(testPlay(),"Tic-Tac-Toe moves and draw");
Match match{};
int mode=GameModes::Humans, level=0;
constexpr int order[]={4,0,2,6,8,1,3,5,7};
constexpr int score(Match m,char side,int depth){
  if(m.result)return m.result=='='?0:m.result==side?10+depth:-10-depth;
  if(!depth)return 0;
  int best=m.turn==side?-100:100;
  for(int i:order)if(!m.cells[i]){Match next=m;next.cursor=i;next.place();int val=score(next,side,depth-1);if(m.turn==side?val>best:val<best)best=val;}
  return best;
}
constexpr int pick(Match m,int level){
  int best=-100,at=-1;
  if(m.result)return at;
  for(int i:order)if(!m.cells[i]){Match next=m;next.cursor=i;next.place();int val=score(next,m.turn,level?3:1);if(val>best){best=val;at=i;}}
  return at;
}
constexpr bool testAI(){Match m{};for(int i:{0,3,1,4}){m.cursor=i;m.place();}if(pick(m,0)!=2||pick(m,1)!=2)return false;m.cursor=2;m.place();return pick(m,1)==-1;}
static_assert(testAI(),"Tic-tac-toe legal winning move");
bool autoTurn(){return mode==GameModes::HumanAI&&match.turn=='O';}
int moves(){int n=0;for(char c:match.cells)n+=c!=0;return n;}

void drawBoard(){
  for(int i=0;i<9;++i){
    const int x=2+14*(i%3),y=11+14*(i/3);
    oled.drawRect(x,y,15,15,SSD1306_WHITE);
    if(i==match.cursor)oled.drawRect(x+2,y+2,11,11,SSD1306_WHITE);
    const int a=x+5,b=y+5;
    if(match.cells[i]=='X'){
      oled.drawLine(a,b,a+4,b+4,SSD1306_WHITE);
      oled.drawLine(a+4,b,a,b+4,SSD1306_WHITE);
    }else if(match.cells[i]=='O')oled.drawCircle(a+2,b+2,2,SSD1306_WHITE);
  }
  char status[16];
  snprintf(status,sizeof status,Layout::translate("Turn: %c"),match.turn);
  textAt(50,15,status,13);
  if(autoTurn()) {textAt(50,28,"AI");snprintf(status,sizeof status,"%s %d",Layout::tr("Langkah","Moves"),moves());textAt(50,41,status);}
  else {textAt(50,29,Layout::tr("^v<> Geser","^v<> Move"));textAt(50,41,Layout::tr("OK Isi","OK Place"));}
  drawMenuFooter(Layout::tr("Tahan OK:Jeda","Hold OK:Pause"));
}
void drawResult(int choice){
  drawStatusBar(title,"");
  char status[16];
  if(match.result=='=')centered(12,Layout::tr("SERI","DRAW"));
  else {snprintf(status,sizeof status,Layout::translate("%c WINS"),match.result);centered(12,status);}
  drawMenuRow(26,Layout::tr("MAIN LAGI","PLAY AGAIN"),choice==0);
  drawMenuRow(37,Layout::tr("KELUAR","EXIT GAME"),choice==1);
  NavHint::menu();
}
}
