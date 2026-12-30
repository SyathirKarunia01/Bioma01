#pragma once
// Leave a one-pixel gutter between status text and the 11x7 icon.
constexpr int mutedStatusEdge=115;
void drawMutedStatusIcon(){
  static const uint8_t bitmap[] PROGMEM={
    0x0C,0x00, 0x14,0xA0, 0xE4,0x40, 0xA4,0x40,
    0xE4,0xA0, 0x14,0x00, 0x0C,0x00
  };
  if(Buzzer::isSilent())oled.drawBitmap(116,0,bitmap,11,7,SSD1306_WHITE);
}
namespace Layout {
bool english=false, reading=false;
unsigned top=0, count=0;
// Only text that exceeds its assigned region goes into the full-text view.
constexpr unsigned rows=128;
char full[rows][22];
const char* tr(const char* id,const char* en){return english?en:id;}
const char* translate(const char* text){
  if(english)return text;
  static const char* const pairs[][2]={
    #include "ui_translations.inc"
    {"SETTINGS","PENGATURAN"},{"ABOUT","TENTANG"},{"INPUT TEST","UJI TOMBOL"},
    {"DISPLAY BRIGHTNESS","KECERAHAN LAYAR"},{"CHIP TEMPERATURE","SUHU CHIP"},
    {"MEMORY INFO","INFO MEMORI"},{"SENSOR ERROR","Sensor tidak terbaca. Periksa kabel dan sambungan."},
    {"AHT20 ERROR","AHT20 tidak terbaca. Periksa kabel sensor."},
    {"BMP280 ERROR","BMP280 tidak terbaca. Periksa kabel sensor."},
    {"LOCAL ESTIMATE","ESTIMASI LOKAL"},{"LOCAL SENSOR DATA","DATA SENSOR LOKAL"},
    {"INSUFFICIENT DATA","Data belum cukup"},{"UNAVAILABLE","Tidak tersedia"},
    {"INPUT TOO LONG","Masukan terlalu panjang. Hapus beberapa karakter."},
    {"LOW MEMORY","Memori kerja kurang. Coba hitungan yang lebih pendek."},
    {"EMPTY HISTORY","Riwayat masih kosong"},{"NO RESULT","Belum ada hasil"},
    {"CALCULATING...","Sedang menghitung"},{"L/R Back","L/R Kembali"},
    {"1/2 PAGE  L/R Back","1/2 Hal. L/R Kembali"},{"3 SAVE L/R Back","OK Simpan; L/R kembali"},
    {"1/2 SEL 3 OK L/R Back","Atas/bawah; OK"}
  };
  for(const auto& p:pairs)if(!strcmp(text,p[0]))return p[1];
  return text;
}
int width(const char* s){int16_t x,y;uint16_t w,h;oled.getTextBounds(s,0,0,&x,&y,&w,&h);return w;}
void raw(int x,int y,const char* s){oled.setCursor(x,y);while(*s)oled.write(*s++);}
bool fits(int x,int y,const char* s,int right){
  int16_t bx,by;uint16_t w,h;oled.getTextBounds(s,x,y,&bx,&by,&w,&h);
  return x>=0&&y>=0&&(!w||(bx>=0&&bx+w<=right&&by>=0&&by+h<=64));
}
void remember(const char* s){
  while(*s&&count<rows){
    unsigned n=0,space=0;
    while(n<21&&s[n]&&s[n]!='\n'){if(s[n]==' ')space=n;++n;}
    if(s[n]&&s[n]!='\n'&&s[n]!=' '&&space)n=space;
    if(n){memcpy(full[count],s,n);full[count++][n]=0;}
    s+=n;while(*s==' '||*s=='\n')++s;
  }
}
void line(int x,int y,const char* s,int cells=21,bool center=false){
  s=translate(s);
  if(!*s)return;
  const int right=min(127,x+6*cells);
  if(center)x=max(1,(128-width(s))/2);
  if(fits(x,y,s,right)){raw(x,y,s);return;}
  remember(s);
  // Use complete glyphs and mark continuation; do not paint into a neighbor.
  char b[24];unsigned n=min(strlen(s),sizeof b-2);
  do{memcpy(b,s,n);b[n]='>';b[n+1]=0;if(fits(x,y,b,right)){raw(x,y,b);return;}}while(n--);
}
void reader(){
  raw(2,0,tr("Teks lengkap","Full text"));drawMutedStatusIcon();oled.drawFastHLine(0,8,128,1);
  for(unsigned i=0;i<5&&top+i<count;++i)raw(1,11+i*8,full[top+i]);
  oled.drawFastHLine(0,54,128,1);raw(2,56,"BACK = HOLD OK");
}
}
