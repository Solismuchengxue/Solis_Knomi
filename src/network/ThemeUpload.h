#pragma once
#include "UpdateProgress.h"
#include <cstring>
#include <memory>
#include <new>
#include <string>

namespace ThemeUpload {
inline bool optional(const std::string &name) {
  for (auto file : {"Paused.gif", "Resume.gif", "Cancel.gif", "Error.gif", "Runout.gif", "Wipe.gif", "Purge.gif", "Offline.gif"})
    if (name == file) return true;
  return false;
}
inline bool allowed(const std::string &name) {
  for (auto file : {"BeforePrinting.gif", "Printing.gif", "Print_ok.gif", "AfterPrinting.gif", "ext_temp.gif", "bed_temp.gif", "Home.gif", "probing.gif", "qgling.gif", "BTT_LOGO.gif", "Standby.gif", "Voron.gif", "AP_Config.gif", "AP_Config_Back.gif", "Disconnect_Back.gif"})
    if (name == file) return true;
  return optional(name);
}

// Check the container before replacing an existing file. LZW decoding stays
// in the display task, with a built-in icon on optional image decode errors.
template<class File>
bool validGif(File &f) {
  auto readLE16 = [&]() {
    const int a = f.read(), b = f.read();
    return (a < 0 || b < 0) ? -1 : a + 256*b;
  };
  auto skip = [&](size_t n) {
    const size_t end = f.position() + n;
    return end <= f.size() && f.seek(end);
  };
  auto palette = [&](int flags) {
    return flags >= 0 && (!(flags & 128) || skip(6u << (flags & 7)));
  };
  char sig[6];
  for (char &c : sig) c = char(f.read());
  if (memcmp(sig,"GIF89a",6) && memcmp(sig,"GIF87a",6)) return false;
  const int w = readLE16(), h = readLE16(), globalFlags = f.read();
  if (w <= 0 || h <= 0 || w > 240 || h > 240 || !skip(2) || !palette(globalFlags)) return false;
  bool frame = false;
  for (;;) {
    int marker = f.read();
    if (marker == 0x3b) return frame && f.position() == f.size();
    if (marker == 0x21) {
      if (f.read() < 0) return false;
    } else if (marker == 0x2c) {
      const int x = readLE16(), y = readLE16(), fw = readLE16(), fh = readLE16(), flags = f.read();
      if (x < 0 || y < 0 || fw <= 0 || fh <= 0 || x+fw > w || y+fh > h ||
          !((flags | globalFlags) & 128) || !palette(flags)) return false;
      const int bits = f.read();
      if (bits < 2 || bits > 8) return false;
      frame = true;
    } else return false;
    int n = f.read();
    if (marker == 0x2c && n == 0) return false;
    while (n > 0 && skip(n)) n = f.read();
    if (n != 0) return false;
  }
}

template<class Read, class FS>
bool receive(const std::string &type, size_t length, Read read, FS &fs, UpdateProgress &p) {
  const std::string prefix = "multipart/form-data; boundary=";
  if (type.compare(0, prefix.size(), prefix) || type.size() <= prefix.size() ||
      type.size() > prefix.size()+70 || !length || length > 0x100000 + 1024) return false;
  const std::string delimiter = "--" + type.substr(prefix.size());
  const std::string field = delimiter + "\r\nContent-Disposition: form-data; name=\"";
  const std::string trailer = "\r\n" + delimiter + "--";
  std::unique_ptr<char[]> buffer(new(std::nothrow) char[1024]);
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
  const size_t first = length < 1024 ? length : 1024;
  if (!fill(first)) return false;
  const std::string start(buffer.get(), first);
  size_t pos = 0;
  auto take = [&](const std::string &token) {
    if (start.compare(pos, token.size(), token)) return false;
    pos += token.size();
    return true;
  };

  if (!take(field + "filename\"\r\n\r\n")) return false;
  auto name = start.substr(pos, start.find("\r\n",pos) - pos);
  if (!allowed(name)) return false;
  pos += name.size();
  if (!take("\r\n" + field + "size\"\r\n\r\n")) return false;
  size_t size = 0;
  while (pos < first && start[pos] >= '0' && start[pos] <= '9') {
    size = size*10 + (start[pos++] - '0');
    if (size > 0x100000) return false;
  }

  if (!size || !take("\r\n" + field + "file\"; filename=\"" + name +
                     "\"\r\nContent-Type: image/gif\r\n\r\n") ||
      length < pos + size + trailer.size()) return false;
  const size_t extra = length - pos - size - trailer.size();
  if (extra != 0 && extra != 2) return false;
  const auto tail = trailer + (extra ? "\r\n" : "");

  p.total = int(size);
  p.current = 0;
  p.isInProgress = true;

  constexpr const char *tmp = "/.knomi-upload.tmp";
  auto transfer = [&]() {
    if (!p.waitForCanWrite()) return false;
    fs.remove(tmp);
    if (size_t(fs.usedBytes()) + size + 8192 > size_t(fs.totalBytes())) return false;
    auto out = fs.open(tmp, "w");
    if (!out) return false;
    size_t left = size, available = first-pos;
    while (left) {
      if (!available) {
        available = left < 1024 ? left : 1024;
        if (!fill(available)) return false;
        pos = 0;
      }
      const size_t count = left < available ? left : available;
      if (out.write(reinterpret_cast<uint8_t *>(buffer.get()+pos),count) != count) return false;
      pos += count;
      available -= count;
      left -= count;
      p.current = int(size-left);
    }
    out.close();
    if (available > tail.size() || memcmp(buffer.get()+pos,tail.data(),available) ||
        !fill(tail.size()-available) || memcmp(buffer.get(),tail.data()+available,tail.size()-available))
      return false;
    auto file = fs.open(tmp, "r");
    if (!file || file.size() != size || !validGif(file)) return false;
    file.close();
    return fs.rename(tmp, ("/"+name).c_str());
  };
  bool ok = transfer();
  if (!ok && p.canStartUpdate) fs.remove(tmp);
  p.isInProgress = false;
  p.current = 0;
  p.total = 0;
  return ok;
}
}
