#pragma once
#include "AbstractScene.h"

class StatusScene : public AbstractScene {
  const char *filename;
  ResourceImage *image;
  bool painted = false;

  static const char *fileFor(PrinterStatus::Notice notice) {
    using Notice = PrinterStatus::Notice;
    switch (notice) {
    case Notice::Paused: return "Paused.gif";
    case Notice::Resume: return "Resume.gif";
    case Notice::Cancel: return "Cancel.gif";
    case Notice::Runout: return "Runout.gif";
    case Notice::Offline: return "Offline.gif";
    case Notice::Wipe: return "Wipe.gif";
    case Notice::Purge: return "Purge.gif";
    default: return "Error.gif";
    }
  }

public:
  explicit StatusScene(SceneDeps deps, PrinterStatus::Notice notice)
      : AbstractScene(deps), filename(fileFor(notice)), image(ResourceImage::optional(filename)) {}
  ~StatusScene() override { delete image; }

  SwitchSceneRequest *NextScene() override { return nullptr; }
  void Tick() override {
    if (painted) return;
    if (image) {
      image->tick(deps.displayHAL);
      if (!image->failed()) return;
      delete image;
      image = nullptr;
    }
    deps.displayHAL->drawStatusIcon(filename);
    painted = true;
  }
};
