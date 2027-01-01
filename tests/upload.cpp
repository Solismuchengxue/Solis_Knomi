#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <io.h>
#include <fcntl.h>
#include <iterator>
static unsigned checks, clockMs;
#define CHECK(x) do { ++checks; if (!(x)) {printf("FAIL %d: %s\n", __LINE__, #x); exit(1);} } while (0)
unsigned millis() {return clockMs;}
void vTaskDelay(int t) { clockMs += t; }
#define pdMS_TO_TICKS(t) (t)
#include "network/UpdateProgress.h"
constexpr int U_FLASH = 0;
std::string digest = "0123456789abcdef0123456789abcdef";
std::string payload(9087, 'F');
struct Flash {
  bool busy = false, failWrite = false, failBegin = false;
  int switches = 0, starts = 0;
  std::string data, expected;
  bool begin(size_t n, int kind) {
    ++starts; data.clear(); expected.clear();
    return busy = !failBegin && kind == U_FLASH && n == payload.size();
  }
  bool setMD5(const char *s) { expected = s; return busy; }
  size_t write(uint8_t *p, size_t n) {
    if (!busy || failWrite) return 0;
    data.append((char*)p, n); return n;
  }
  void abort() { busy = false; }
  bool end(bool partial) {
    if (partial || !busy || data != payload || expected != digest) return false;
    busy = false; ++switches; return true;
  }
};
#include "ota/FirmwareUpload.h"

int main(int argc, char **argv) {
  if (argc == 4) {
    std::ifstream file(argv[1], std::ios::binary);
    payload.assign(std::istreambuf_iterator<char>(file), {});
    digest = argv[2];
    Flash flash; UpdateProgress p{};
    p.canStartUpdate = true;
    _setmode(_fileno(stdin), _O_BINARY);
    std::string type;
    char line[160];
    CHECK(fgets(line, sizeof(line), stdin));
    type.assign(line, strlen(line)-1);
    auto read = [](char *buf, size_t n) { return int(fread(buf,1,std::min(n,size_t(983)),stdin)); };
    CHECK(FirmwareUpload::receive(type, strtoul(argv[3],nullptr,10), read, flash, p));
    CHECK(flash.switches==1 && flash.data==payload);
    printf("PASS full FormData roundtrip: %zu bytes\n", payload.size());
    return 0;
  }
  payload[0] = char(0xe9); payload[1] = 5;
  payload[12] = payload[13] = 0; payload[23] = 1;
  payload.replace(32,4,"\x32\x54\xcd\xab");
  const std::string delim = "--KnBoundary";
  const std::string field = delim + "\r\nContent-Disposition: form-data; name=\"";
  const std::string header = field + "MD5\"\r\n\r\n" + digest + "\r\n" +
    field + "size\"\r\n\r\n9087\r\n" + field + "firmware\"; filename=\"firmware\"\r\nContent-Type: application/octet-stream\r\n\r\n";
  const std::string body = header + payload + "\r\n" + delim + "--\r\n";
  Flash flash; UpdateProgress p{};
  p.canStartUpdate = true;
  bool recovery = false;
  auto attempt = [&](std::string s, bool success, int chunk = 211, int failAt = -1, int error = -1) {
    size_t offset = 0;
    auto read = [&](char *buf, size_t n) -> int {
      n = std::min(n, std::min(size_t(chunk), s.size()-offset));
      if (failAt >= 0) {
        if (offset >= size_t(failAt)) return error;
        n = std::min(n, size_t(failAt)-offset);
      }
      memcpy(buf,s.data()+offset,n); offset += n; return int(n);
    };
    int previous = flash.switches;
    bool ok = FirmwareUpload::receive("multipart/form-data; boundary=KnBoundary",s.size(), read, flash, p, recovery);
    CHECK(ok == success); CHECK(flash.switches == previous + int(success));
    CHECK(!flash.busy && !p.isInProgress && !p.current && !p.total);
  };
  for (int n : {1, 7, 256, 4096}) attempt(body,true,n);
  attempt(body.substr(0,body.size()-2),true);
  for (int cut : {0, 20, 4095, 8000, int(body.size()-1)}) {
    attempt(body,false,117,cut,-1); attempt(body,false,117,cut,0);
  }
  attempt(body + "junk",false);
  attempt(body.substr(0,body.size()-3),false);
  attempt(std::string(body).replace(body.find("9087"),4,"9088"),false);
  attempt(std::string(body).replace(body.find("9087"),4,"0000"),false);
  attempt(std::string(body).replace(body.find(digest),1,"a"),false);
  attempt(std::string(body).replace(body.find("firmware"),8,"filesystem"),false);
  const int started = flash.starts;
  for (int n : {1,15,16,24,256}) {
    auto small = std::string(body).replace(header.size(),payload.size(),payload.substr(0,n));
    attempt(small.replace(small.find("9087"),4,std::to_string(n)),false);
  }
  for (int i : {0,1,12,13,23,32}) {
    auto corrupt = body; corrupt[header.size()+i] = char(0xff); attempt(corrupt,false);
  }
  CHECK(flash.starts == started);
  flash.failWrite = true; attempt(body,false); flash.failWrite = false;
  flash.failBegin = true; attempt(body,false); flash.failBegin = false;
  p.canStartUpdate = false; clockMs = 0xffffff00; attempt(body,false);
  CHECK(clockMs >= 244 && clockMs < 300);
  recovery = true;
  attempt(body,false,97,6500);
  attempt(std::string(body).replace(body.find(digest),1,"a"),false);
  attempt(body,true);
  recovery = false;
  p.canStartUpdate = true; attempt(body,true);
  printf("PASS: %u transport checks\n",checks);
}
