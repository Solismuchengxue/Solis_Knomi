#pragma once
#include "../network/UpdateProgress.h"
#include <cstring>
#include <memory>
#include <new>
#include <string>

// Only the browser's MD5, size, firmware form, in that order. Bound the
// preamble and read the binary by length, never by searching it for delimiters.
namespace FirmwareUpload {
template<class Read, class Flash>
bool receive(const std::string &type, size_t length, Read read, Flash &flash, UpdateProgress &p,
             bool recovery = false) {
  const std::string prefix = "multipart/form-data; boundary=";
  if (type.compare(0, prefix.size(), prefix) || type.size() <= prefix.size() ||
      type.size() > prefix.size()+70 || !length || length > 0x170000 + 2048) return false;
  const std::string delimiter = "--" + type.substr(prefix.size());
  const std::string field = delimiter + "\r\nContent-Disposition: form-data; name=\"";
  const std::string trailer = "\r\n" + delimiter + "--";
  std::unique_ptr<char[]> buffer(new(std::nothrow) char[4096]);
  if (!buffer) return false;
  auto fill = [&](size_t amount) {
    size_t have = 0;
    while (have < amount) {
      int n = read(buffer.get()+have, amount-have);
      if (n <= 0 || size_t(n) > amount-have) return false;
      have += n;
    }
    return true;
  };
  const size_t first = length < 2048 ? length : 2048;
  if (!fill(first)) return false;
  const std::string start(buffer.get(), first);
  size_t pos = 0;
  auto take = [&](const std::string &token) {
    if (start.compare(pos, token.size(), token)) return false;
    pos += token.size();
    return true;
  };
  if (!take(field + "MD5\"\r\n\r\n")) return false;
  const auto digest = start.substr(pos,32);
  if (digest.size()!=32 || digest.find_first_not_of("0123456789abcdef") != std::string::npos) return false;
  pos += 32;
  if (!take("\r\n" + field + "size\"\r\n\r\n")) return false;
  size_t size = 0;
  while (pos < first && start[pos] >= '0' && start[pos] <= '9') {
    size = size*10 + (start[pos++] - '0');
    if (size > 0x170000) return false;
  }
  if (!size || !take("\r\n" + field + "firmware\"; filename=\"firmware\"\r\n")) return false;
  if (take("Content-Type: ")) {
    const size_t end = start.find("\r\n",pos);
    if (end == std::string::npos) return false;
    pos = end+2;
  }
  if (!take("\r\n") || length < pos + size + trailer.size()) return false;
  // ESP32 header + first segment header + esp_app_desc_t + SHA-256.
  // Check before begin/erase. The SDK still verifies the complete image.
  if (size < 24+8+256+32 || first-pos < 36) return false;
  const auto *image = reinterpret_cast<const uint8_t *>(buffer.get()+pos);
  if (image[0] != 0xe9 || !image[1] || image[1] > 16 || image[12] || image[13] ||
      image[23] != 1 || memcmp(image+32, "\x32\x54\xcd\xab", 4)) return false;
  const size_t extra = length - pos - size - trailer.size();
  if (extra != 0 && extra != 2) return false;
  const auto tail = trailer + (extra ? "\r\n" : "");

  p.total = int(size);
  p.current = 0;
  p.isInProgress = true;
  // A failed display task must not prevent a verified recovery upload.
  bool begun = (recovery || p.waitForCanWrite()) && flash.begin(size, U_FLASH);
  bool ok = begun && flash.setMD5(digest.c_str());
  size_t left = size;
  size_t available = first-pos;
  while (ok && left) {
    if (!available) {
      available = left < 4096 ? left : 4096;
      if (!fill(available)) { ok = false; break; }
      pos = 0;
    }
    const size_t count = left < available ? left : available;
    ok = flash.write(reinterpret_cast<uint8_t *>(buffer.get()+pos),count) == count;
    pos += count;
    available -= count;
    left -= count;
    p.current = int(size-left);
  }
  if (ok) {
    ok = available <= tail.size() && !memcmp(buffer.get()+pos, tail.data(), available) &&
         fill(tail.size()-available) && !memcmp(buffer.get(),tail.data()+available,tail.size()-available) &&
         flash.end(false);
  }
  if (begun && !ok) flash.abort();
  p.isInProgress = false;
  p.current = 0;
  p.total = 0;
  return ok;
}
}
