// Use the linked library's desktop code path; shim only LittleFS and the screen.
#include <fstream>
#include <string>
#include <algorithm>
#include <iterator>
#include <cstdlib>
#define __MACH__ 1
#define __builtin_bswap16 _byteswap_ushort
#include "../.pio/libdeps/knomiv1-4mb/AnimatedGIF/src/AnimatedGIF.cpp"
using String = std::string;
using ulong = unsigned long;
constexpr int DISPLAY_WIDTH=240,DISPLAY_HEIGHT=240;
#define LV_LOG_WARN(...)
#define LV_LOG_RESOURCEIMAGE(...)
unsigned long millis(){static ulong t=0;return t+=100000;}
namespace fs {
struct File {
  std::string content;
  size_t pos=0;
  operator bool() { return !content.empty(); }
  size_t size(){return content.size();}
  void close(){}
  size_t position(){return pos;}
  void seek(size_t n){pos=n;}
  size_t read(uint8_t *p,size_t n){
    if(pos>=size())return 0;
    n=std::min(n,size()-pos);
    memcpy(p,content.data()+pos,n);
    pos+=n;
    return n;
  }
};
}
struct Store {
  std::string bytes;
  bool exists(String){return !bytes.empty();}
  fs::File open(const char*,const char*){return {bytes};}
} LittleFS;
struct DisplayHAL {
  int rows=0;
  void GIFDraw(GIFDRAW*,int,int,int,int){++rows;}
};
#include "image.inc"

int main(){
  for(auto name:{"AP_Config","AP_Config_Back","AfterPrinting","BTT_LOGO","BeforePrinting","Disconnect_Back",
      "Home","Print_ok","Printing","Standby","Voron","bed_temp","ext_temp","probing","qgling"}){
    std::ifstream f(String("data/")+name+".gif",std::ios::binary);
    LittleFS.bytes=String(std::istreambuf_iterator<char>(f),{});
    ResourceImage image("Paused.gif",0,0,true);
    DisplayHAL screen;
    int frames=0;
    do {image.tick(&screen);++frames;} while(!image.failed()&&!image.isPlayedToEnd()&&frames<500);
    image.tick(&screen);
    if(image.failed()||!screen.rows||frames==500){
      printf("FAIL %s %d %d\n",name,frames,screen.rows); return 1;
    }
  }
  // Declares two scanlines but encodes just one pixel before EOI.
  const uint8_t shortFrame[]={'G','I','F','8','9','a',1,0,2,0,128,0,0,0,0,0,255,255,255,
      44,0,0,0,0,1,0,2,0,0,2,2,68,1,0,59};
  LittleFS.bytes.assign((const char*)shortFrame,sizeof(shortFrame));
  ResourceImage bad("Paused.gif",0,0,true);
  DisplayHAL screen;
  bad.tick(&screen);
  if(!bad.failed()){printf("partial GIF accepted with %d/2 rows\n",screen.rows);return 2;}
  puts("PASS 15 GIFs including replay + incomplete frame fallback");
}
