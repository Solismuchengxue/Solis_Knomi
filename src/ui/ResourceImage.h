#pragma once
#include "AnimatedGIF.h"
#include "DisplayHAL.h"
#include "LittleFS.h"
#include "log.h"
#include <Arduino.h>
#include <string>
#include <new>

struct LittleFile {
  fs::File file;
};

class ResourceImage {
private:
  String filename;
  AnimatedGIF *gif = nullptr;
  bool strict = false;
  bool invalid = false;
  int rowsDrawn = 0;
  int frameHeight = 0;
  int x;
  int y;
  int width = 0;
  int height = 0;
  ulong nextFrame = 0;
  bool playedTillEnd;

  // we don't own this
  DisplayHAL *currentHal;

public:
  static ResourceImage *optional(const char *name) {
    if (!LittleFS.exists(String("/") + name)) return nullptr;
    return new (std::nothrow) ResourceImage(name, 0, 0, true);
  }
  bool failed() const { return invalid; }

  ResourceImage(const String &filename, int x, int y, bool optionalGif = false) : strict(optionalGif) {
    this->playedTillEnd = false;
    this->filename = "/" + filename;
    this->x = x;
    this->y = y;

    const char *szFilename = this->filename.c_str();
    gif = new (std::nothrow) AnimatedGIF();
    if (!gif) { invalid = playedTillEnd = true; return; }
    gif->begin(BIG_ENDIAN_PIXELS);
    if (gif->open(szFilename, gifOpen, gifClose, gifRead, gifSeek, gifDraw)) {
      this->width = gif->getCanvasWidth();
      this->height = gif->getCanvasHeight();
      if (strict && (width < 1 || height < 1 || width > DISPLAY_WIDTH || height > DISPLAY_HEIGHT))
        invalid = true;
    } else {
      invalid = true;
      LV_LOG_WARN("Failed to open %s", szFilename);
      this->playedTillEnd = true;
    }
    LV_LOG_RESOURCEIMAGE(("Created resource image " + this->filename).c_str());
  }

  void tick(GIFDRAW *pDraw) {
    if (strict && (pDraw->iX < 0 || pDraw->iY < 0 || pDraw->y < 0 ||
                   pDraw->iWidth < 1 || pDraw->iX + pDraw->iWidth > width || pDraw->iY + pDraw->y >= height)) {
      invalid = true;
      return;
    }
    if (strict) {
      ++rowsDrawn;
      frameHeight = pDraw->iHeight;
    }
    currentHal->GIFDraw(pDraw, x, y, width, height);
  }

  void tick(DisplayHAL *displayHal) {
    if (invalid || this->width == 0 || this->height == 0)
      return;

    this->currentHal = displayHal;
    ulong now = millis();

    if (nextFrame < now) {
      int delay = 0;
      rowsDrawn = frameHeight = 0;
      int hasNextFrame = gif->playFrame(false, &delay, this);
      // Early end-of-information can be reported as success by AnimatedGIF.
      // Count the frame rectangle's rows, not the full canvas height.
      if (hasNextFrame < 0 || (strict && (invalid || !rowsDrawn || rowsDrawn != frameHeight ||
                                          (!hasNextFrame && gif->getLastError() != GIF_SUCCESS)))) {
        invalid = playedTillEnd = true;
        return;
      }
      if (!hasNextFrame && delay == 0) {
        delay = 10;
      }
      if (!hasNextFrame) {
        playedTillEnd = true;
      }
      nextFrame = now + delay;
    }
  }

  bool isPlayedToEnd() const { return playedTillEnd; }

  ~ResourceImage() {
    LV_LOG_RESOURCEIMAGE(("Deleting resource image " + this->filename).c_str());
    if (gif) gif->close();
    delete gif;
    LV_LOG_RESOURCEIMAGE(("Deleted resource image " + this->filename).c_str());
  }

  static void *gifOpen(const char *szFilename, int32_t *pFileSize) {
    auto lf = new (std::nothrow) LittleFile();
    if (!lf) return nullptr;
    lf->file = LittleFS.open(szFilename, "r");
    if (!lf->file || !lf->file.size()) { delete lf; return nullptr; }
    *pFileSize = lf->file.size();
    return (void *)lf;
  }

  static void gifClose(void *pHanldle) {
    if (!pHanldle) return;
    auto lf = (LittleFile *)pHanldle;
    lf->file.close();
    delete lf;
  }

  static int32_t gifRead(GIFFILE *pFile, uint8_t *pBuf, int32_t iLen) {
    auto lf = (LittleFile *)pFile->fHandle;
    int32_t iBytesRead = iLen;
    if ((pFile->iSize - pFile->iPos) < iLen)
      iBytesRead = pFile->iSize - pFile->iPos - 1; // <-- ugly work-around
    if (iBytesRead <= 0)
      return 0;
    iBytesRead = (int32_t)lf->file.read(pBuf, iBytesRead);
    pFile->iPos = lf->file.position();
    return iBytesRead;
  }

  static int32_t gifSeek(GIFFILE *pFile, int32_t iPosition) {
    auto lf = (LittleFile *)pFile->fHandle;
    lf->file.seek(iPosition);
    pFile->iPos = lf->file.position();
    return pFile->iPos;
  }

  static void gifDraw(GIFDRAW *pDraw) {
    auto img = (ResourceImage *)pDraw->pUser;
    img->tick(pDraw);
  }
};
