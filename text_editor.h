#pragma once
// Fixed-size editor; the caller owns the only input router and OLED buffer.
struct TextEditor {
  char text[17]{};
  int len=0,pos=0,group=0,selected=0,limit=16;
  const char* chars() const {
    if(group==3)return "<>-X!SC";
    if(group==1)return "0123456789";
    return group==2?" .,-_": "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  }
  void start(){*this={};}
  int button(int i,bool held){
    int n=strlen(chars());
    if(i==3&&held)return -1;
    if(held)return 0;
    if(i<2)selected=(selected+n+(i?1:-1))%n;
    if(i>=4){group=(group+(i==4?3:1))%4;selected=0;}
    char c=i==2?chars()[selected]:0;
    if(i==3||(group==3&&c=='-')){if(pos){memmove(text+pos-1,text+pos,len-pos+1);--pos;--len;}}
    else if(group==3&&c){switch(c){case '<':if(pos)--pos;break;case '>':if(pos<len)++pos;break;case 'X':if(pos<len){memmove(text+pos,text+pos+1,len-pos);--len;}break;case '!':memset(text,0,sizeof text);len=pos=0;break;case 'S':return 1;case 'C':return -1;}}
    else if(c&&len<limit){memmove(text+pos+1,text+pos,len-pos+1);text[pos++]=c;++len;}
    return 0;
  }
};
