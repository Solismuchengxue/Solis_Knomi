#include <cstdio>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <memory>
static int blocks, sends, bytes, failAt;
void *operator new[](size_t n) { ++blocks; return malloc(n); }
void operator delete[](void *p) noexcept { --blocks; free(p); }
struct Reader {
  size_t left = 10500;
  operator bool() {return true;}
  size_t size(){return 10500;}
  size_t read(uint8_t*,size_t n){n=std::min(left,n); left-=n; return n;}
  void close(){}
};
struct Store { Reader open(const char*){return {};} } LittleFS;
namespace fs { using File = Reader; }
constexpr int ESP_OK=0, ESP_FAIL=-1;
int httpd_resp_send_chunk(int,const char*,size_t n){
  if(++sends==failAt) return ESP_FAIL;
  bytes+=int(n);
  return ESP_OK;
}
int httpd_resp_send_500(int){return ESP_FAIL;}
int preview(int req,const char *filename) {
#include "preview.inc"
}
int main(){
  for (int i=0;i<100;i++){
    failAt=i%2 ? 2 : -1;
    sends=bytes=0;
    const auto result=preview(0,"/Home.gif");
    if(blocks || (failAt>0 ? (result!=ESP_FAIL || sends!=2) : (result!=ESP_OK || bytes!=10500))){
      printf("leaked blocks %d, sends %d, bytes %d, result %d\n",blocks,sends,bytes,result);
      return 1;
    }
  }
  puts("PASS 100 preview transfers including disconnects");
}
