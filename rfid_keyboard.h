#pragma once
#include <string.h>
#include <stdio.h>
// Fixed-size editor; the caller owns the only input router and OLED buffer.
struct RFIDKeyboard {
  char text[33]{};
  int len=0,pos=0,group=0,selected=0,limit=16,kind=0;
  bool secret=false;
  bool finished=true, saved=false;
  enum class Error { None, Full, Length, Character, Config };
  Error error=Error::None;
  int minimum=0, multiple=1;
private:
  bool configured=false;
  // Lengths are multiples of step measured from zero, not from minimum.
  bool validConfig() const {
    return kind>=0&&kind<=2&&(!secret||kind==2)&&minimum>=0&&
      limit>=minimum&&limit<=capacity()&&multiple>0&&
      ((minimum+0LL+multiple-1)/multiple)*multiple<=limit;
  }
  bool validLength(int n) const {
    return validConfig()&&n>=minimum&&n<=limit&&n%multiple==0;
  }
  bool validBuffer() const {
    return len>=0&&len<=limit&&len<int(sizeof text)&&text[len]==0&&validChars(text,len);
  }
  bool validSelection() const {
    return group>=0&&group<=3&&(!kind||group==0||group==3)&&
      selected>=0&&size_t(selected)<strlen(chars());
  }
  void rejectConfig(){reset();error=Error::Config;}
  bool validChars(const char* value,int n) const {
    if(!value||n<0||n>=int(sizeof text))return false;
    const char* alphabet=allowed();
    for(int j=0;j<n;++j)if(!value[j]||!strchr(alphabet,value[j]))return false;
    return true;
  }
public:
  static void erase(void* data, unsigned size){
    volatile unsigned char* p=static_cast<volatile unsigned char*>(data);
    while(size--) *p++=0;
  }
  void wipe(){
    erase(text,sizeof text);
    len=pos=group=selected=0;saved=false;
  }
  void reset(){
    wipe();configured=false;finished=true;group=selected=kind=minimum=0;
    limit=16;multiple=1;secret=false;error=Error::None;
  }
  bool retry(bool keep=true){
    if(!configured)return false;
    if(error==Error::Config||!validConfig()){rejectConfig();return false;}
    if(!keep||secret||!validLength(len)||!validBuffer())wipe();
    if(pos<0)pos=0;
    if(pos>len)pos=len;
    group=selected=0;
    saved=false;finished=false;error=Error::None;return true;
  }
  const char* result(int& length) const {
    const bool ready=configured&&finished&&saved&&error==Error::None&&validLength(len)&&validBuffer();
    length=ready?len:0;return ready?text:nullptr;
  }
  int capacity() const {return secret?12:kind==2?32:16;}
  const char* chars() const {
    if(group==3)return "<>-X!SC";
    if(kind==2)return "0123456789ABCDEF";
    if(kind==1||group==1)return "0123456789";
    return group==2?" .,-_": "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  }
  bool start(int mode,bool masked,int minLength,int maxLength,int step){
    reset();
    secret=masked;kind=mode;limit=maxLength;minimum=minLength;multiple=step;
    if(!validConfig()){rejectConfig();return false;}
    configured=true;
    finished=false;return true;
  }
  // The one-argument form requires a C string (or a readable limit+1 byte span).
  bool seed(const char* value){return seed(value,sizeof text);}
  bool seed(const char* value,size_t readable){
    if(!configured||finished)return false;
    if(error==Error::Config||!validConfig()){rejectConfig();return false;}
    size_t n=0;
    if(value){
      // Bound even an aliased source to the remaining bytes of text.
      size_t bound=size_t(limit)+1;
      if(readable<bound)bound=readable;
      for(size_t j=0;j<=sizeof text;++j)
        if(value==text+j&&sizeof text-j<bound)bound=sizeof text-j;
      if(bound)n=strnlen(value,bound);
      if(n<bound&&validLength(int(n))){
        if(validChars(value,int(n))){
          memmove(text,value,n);
          erase(text+n,sizeof text-n);
          len=pos=int(n);saved=false;error=Error::None;return true;
        }
        wipe();error=Error::Character;return false;
      }
    }
    wipe();error=Error::Length;return false;
  }

  const char* allowed() const {
    return kind==2?"0123456789ABCDEF":kind==1?"0123456789":"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .,-_";
  }
  int button(int i,bool held){
    // The parent only routes Back here while the editor screen is open.
    // Allow it to exit even after a configuration error or a stale Save.
    if(i==Buttons::Back){reset();return -1;}
    if(!configured||finished)return 0;
    if(held)return 0;
    if(i!=Buttons::Up&&i!=Buttons::Down&&i!=Buttons::Left&&i!=Buttons::Right&&i!=Buttons::Ok)return 0;
    if(error==Error::Config||!validConfig()){rejectConfig();return 0;}
    if(!validBuffer()){
      const bool badLength=len<0||len>limit;
      wipe();
      error=badLength?Error::Length:Error::Character;
      return 0;
    }
    saved=false;error=Error::None;
    if(pos<0)pos=0;
    if(pos>len)pos=len;
    if(!validSelection())group=selected=0;
    const int n=strlen(chars());
    if(i==Buttons::Up||i==Buttons::Down){selected=(selected+n+(i==Buttons::Down?1:-1))%n;return 0;}
    if(i==Buttons::Left||i==Buttons::Right){
      group=kind?(group==3?0:3):(group+(i==Buttons::Left?3:1))%4;
      selected=0;
      return 0;
    }
    const char c=chars()[selected];
    if(group==3){
      switch(c){
        case '<': if(pos>0)--pos;break;
        case '>': if(pos<len)++pos;break;
        case '-': if(pos>0){memmove(text+pos-1,text+pos,len-pos+1);--pos;erase(text+len--,1);}break;
        case 'X': if(pos<len){memmove(text+pos,text+pos+1,len-pos);erase(text+len--,1);}break;
        case '!': wipe();break;
        case 'S':
          if(!validLength(len)){error=Error::Length;return 0;}
          if(!validChars(text,len)){error=Error::Character;return 0;}
          saved=finished=true;return 1;
        case 'C': reset();return -1;
      }
    }else if(len<limit){
      memmove(text+pos+1,text+pos,len-pos+1);
      text[pos++]=c;
      ++len;
    }else error=Error::Full;
    return 0;
  }
  void render(char (&l)[6][22],bool en,const char* notice) const {
    memset(l,0,sizeof l);
    if(error==Error::Config||!validConfig()){
      snprintf(l[4],22,"%s",en?"Invalid setup":"Setelan tidak sah");return;
    }
    if(!configured)return;
    const bool bufferOK=validBuffer();
    const int length=bufferOK?len:0;
    const char* mode=secret?(en?"SECRET":"RAHASIA"):kind==2?"HEX":kind==1?(en?"NUMERIC":"ANGKA"):(en?"TEXT":"TEKS");
    snprintf(l[0],22,"%s %d/%d",mode,length,limit);
    const int cursor=pos<0?0:pos>length?length:pos;
    const int start=cursor>19?cursor-19:0;
    for(int j=0;j<20&&start+j<length;++j)l[1][j]=secret?'*':text[start+j];
    snprintf(l[2],22,"%*s^",cursor-start,"");
    const char* commandsEn[]={"Cursor left","Cursor right","Backspace","Delete","Clear","Save","Cancel"};
    const char* commandsId[]={"Kursor kiri","Kursor kanan","Hapus sebelum","Hapus di kursor","Kosongkan","Simpan","Batal"};
    const char* groupsEn[]={"Letters","Digits","Symbols"};
    const char* groupsId[]={"Huruf","Angka","Simbol"};
    if(validSelection()){
      if(group==3)snprintf(l[3],22,"%s: %s",en?"Edit":"Ubah",(en?commandsEn:commandsId)[selected]);
      else {
        const char c=chars()[selected];
        const char* label=kind==2?"HEX":kind==1?(en?"Digits":"Angka"):(en?groupsEn:groupsId)[group];
        if(c==' ')snprintf(l[3],22,"%s: %s",label,en?"Space":"Spasi");
        else snprintf(l[3],22,"%s: [%c]",label,c);
      }
    }
    const char* hint=!bufferOK?((len<0||len>limit)?(en?"Invalid length":"Panjang tidak sah"):(en?"Invalid character":"Karakter tidak sah")):error==Error::Full?(en?"Buffer full":"Input penuh"):error==Error::Length?(en?"Invalid length":"Panjang tidak sah"):error==Error::Character?(en?"Invalid character":"Karakter tidak sah"):!secret&&notice&&*notice?notice:(en?"Up/Down: select":"Atas/Bawah: pilih");
    snprintf(l[4],22,"%.21s",hint);
    snprintf(l[5],22,"%s",en?"OK Apply; L/R Group":"OK Aksi; L/R Grup");
  }
};
