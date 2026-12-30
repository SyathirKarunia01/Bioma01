#pragma once
// Presentation routes retain the existing service page and view IDs.
namespace Navigation {
struct Entry { const char* id; const char* en; int view; };
constexpr Entry environment[]={
 {"Ringkasan","Overview",0},{"Suhu udara","Temperature",1},
 {"Kelembapan relatif","Relative Humidity",2},{"Tekanan barometrik","Barometric Pressure",3},
 {"Ketinggian","Altitude",4},{"Titik embun","Dew Point",5},
 {"Kelembapan absolut","Absolute Humidity",6},{"Kelembapan tanah","Soil Moisture",9},
 {"Informasi sensor","Sensor Information",-1},{"Kalibrasi pengukuran","Calibration",-2},
 {"Riwayat pengukuran","Data History",13},{"Diagnostik sensor","Sensor Diagnostics",14},
 {"Pemrosesan sinyal","Signal Processing",12},{"Konfigurasi sensor","Sensor Configuration",15},
 {"Environment Analytics","Environment Analytics",100},{"Plant Analyzer","Plant Analyzer",101},
 {"Smart Alert System","Smart Alert System",102},{"Calibration Wizard","Calibration Wizard",103},{"Env Intelligence","Env Intelligence",104},{"Plant Intelligence","Plant Intelligence",105},{"Sensor Intelligence","Sensor Intelligence",106},{"Plant Management","Plant Management",107},{"Data Intelligence","Data Intelligence",108},{"Sensor Support","Sensor Support",109}};
constexpr Entry information[]={{"Informasi AHT20","AHT20 Information",8},{"Informasi BMP280","BMP280 Information",7},{"Sensor tanah","Soil Sensor",9}};
constexpr Entry calibration[]={{"Kalibrasi sensor","Sensor Calibration",10},{"Acuan ketinggian","Altitude Reference",11},{"Arah ADC tanah","Soil ADC Direction",9}};
int selection[3]{}, group=0;
bool directory=true, fromSettings=false;
const Entry* entries(){return group==1?information:group==2?calibration:environment;}
int count(){return group==1?3:group==2?3:sizeof environment/sizeof *environment;}
void openView(int view,bool activate){
  Weather::view=view;Weather::detail=0;Weather::section=0;Weather::confirm=false;
  directory=false;
  if(activate)Weather::button(2);
}
void enter(bool settings=false,int target=0){
  directory=true;group=0;fromSettings=settings;
  if(settings){if(target<0)group=-target;else openView(target,target!=14);}
}
void input(int button){
  if(Advanced::app>=0){Advanced::input(button);return;}
  if(PlantEngine::screen>=-1){PlantEngine::input(button);return;}
  if(PlantIntel::screen>=-1){PlantIntel::input(button);return;}
  if(!directory){
    Weather::button(button);
    if(menu){
      menu=false;directory=true;
      if(fromSettings){page=settingsPage;fromSettings=false;}
    }
    return;
  }
  if(button==3){
    if(group){group=0;return;}
    if(fromSettings){page=settingsPage;fromSettings=false;}else menu=true;
    return;
  }
  int& selected=selection[group];
  if(button<2)selected=(selected+count()+(button==0?-1:1))%count();
  if(button==2||button==Buttons::Right){
    const int destination=entries()[selected].view;
    if(destination==104){PlantIntel::open();return;}
    if(destination>=107&&destination<=109){Management::open(destination-107);return;}
    if(destination==105||destination==106){PlantEngine::open(destination==106);return;}
    if(destination>=100){Advanced::open(destination-100);return;}
    if(destination<0){group=-destination;return;}
    openView(destination,group==2||destination==12||destination==13||destination==15);
    if(group==2&&destination==9)Soil::screen=6;
  }
}
void draw(){
  if(Advanced::app>=0){Advanced::draw();return;}
  if(PlantEngine::screen>=-1){PlantEngine::draw();return;}
  if(PlantIntel::screen>=-1){PlantIntel::draw();return;}
  if(!directory){drawEnvironmentUI();return;}
  const int selected=selection[group], n=count();
  char position[10];snprintf(position,sizeof position,"%d/%d",selected+1,n);
  drawStatusBar(group==1?"SENSOR INFO":group==2?"CALIBRATION":"ENVIRONMENT",position);
  drawMenuList(selected,n,[&](int index){const auto& item=entries()[index];return Layout::tr(item.id,item.en);});
  NavHint::menu();
}
}
