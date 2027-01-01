#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <map>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <iterator>
static unsigned ticks, checks;
unsigned millis() { return ticks; }
void vTaskDelay(int n) {ticks+=n;}
#define pdMS_TO_TICKS(n) (n)
#include "network/ThemeUpload.h"
#define CHECK(x) do { ++checks; if (!(x)) {printf("FAIL %d: %s\n",__LINE__, #x); exit(1);} } while(0)
using namespace std;
struct Store {
  map<string,string> files;
  bool failWrite=false,failRename=false;
  int capacity=1000000;
  int usedBytes(){return 0;}
  int totalBytes(){return capacity;}
  void remove(const char *s){files.erase(s);}
  bool rename(const char *a,const char *b){
    if(failRename)return false;
    files[b]=files.at(a);remove(a);return true;
  }
  struct File {
    string *bytes; size_t pos=0;
    operator bool(){return bytes!=nullptr;}
    size_t size(){return bytes->size();}
    int read(){return pos<size()?uint8_t((*bytes)[pos++]):-1;}
    bool seek(size_t n){pos=n;return n<=size();}
    size_t position(){return pos;}
    size_t write(uint8_t *p,size_t n){bytes->append((char*)p,n);return n;}
    void close(){}
  };
  File open(const char *name,const char *mode){
    if(*mode=='w'){if(failWrite)return {nullptr}; files[name].clear();}
    return {&files.at(name)};
  }
};
int main(){
  Store fs;
  UpdateProgress p;
  p.canStartUpdate=true;
  const string field="--xyz\r\nContent-Disposition: form-data; name=\"";
  auto attempt=[&](string gif,string file,bool pass,int cut=0,int extra=0) {
    const string body=field+"filename\"\r\n\r\n"+file+"\r\n"+field+"size\"\r\n\r\n"+
        to_string(gif.size()+extra)+"\r\n"+field+"file\"; filename=\""+file+
        "\"\r\nContent-Type: image/gif\r\n\r\n"+gif+"\r\n--xyz--\r\n";
    size_t sent=0;
    auto read=[&](char *buf,size_t n){
      size_t left=body.size()-sent-cut;
      if(!left)return -1;
      n=min({left,n,size_t(137)});
      memcpy(buf,body.data()+sent,n);sent+=n;return int(n);
    };
    fs.files={{"/"+file,"original"}};
    bool ok=ThemeUpload::receive("multipart/form-data; boundary=xyz",body.size(),read,fs,p);
    CHECK(ok==pass);
    CHECK(fs.files.at("/"+file)==(pass?gif:"original"));
    CHECK(fs.files.size()==1 && !p.isInProgress && p.total==0);
  };
  auto fixture=[](const char *name){
    ifstream f(string("data/")+name,ios::binary);
    return string(istreambuf_iterator<char>(f),{});
  };
  const auto gif=fixture("Home.gif");
  CHECK(gif.size()>10000);
  for(auto name:{"Paused","Resume","Cancel","Error","Wipe","Purge","Runout","Offline"})
    attempt(gif,string(name)+".gif",true);
  for(auto name:{"AP_Config","AP_Config_Back","AfterPrinting","BTT_LOGO","BeforePrinting","Disconnect_Back",
      "Home","Print_ok","Printing","Standby","Voron","bed_temp","ext_temp","probing","qgling"}){
    auto file=string(name)+".gif";attempt(fixture(file.c_str()),file,true);
  }
  for(auto name:{"config.json","../Paused.gif","Random.gif",""})attempt(gif,name,false);
  for(int cut:{1,11,100,5000,120000})attempt(gif,"Paused.gif",false,cut);
  attempt("GIF89a","Paused.gif",false);
  attempt(gif.substr(0,500)+";","Paused.gif",false);
  attempt(gif,"Paused.gif",false,0,1);
  auto large=gif;large[7]=1;attempt(large,"Error.gif",false);
  fs.failRename=true;attempt(gif,"Wipe.gif",false);
  fs.failRename=false;fs.failWrite=true;attempt(gif,"Wipe.gif",false);
  fs.failWrite=false;fs.capacity=gif.size();attempt(gif,"Wipe.gif",false);
  fs.capacity=1000000;p.canStartUpdate=false;attempt(gif,"Wipe.gif",false);
  printf("PASS %u theme upload checks\n",checks);
}
