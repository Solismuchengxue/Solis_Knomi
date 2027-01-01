#pragma once
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include <atomic>
#include "log.h"
#include "network/WifiManager.h"
#include "scenes/AbstractScene.h"
#include "scenes/BootupLogo.h"
#include "scenes/SwitchSceneRequest.h"

class SceneManager {
private:
  std::atomic<uint32_t> frames{0};
  AbstractScene *currentScene = nullptr;
  SceneId currentSceneId;
  using Notice = PrinterStatus::Notice;
  Notice currentNotice = Notice::None;
  bool returnToProgress = false;
  SceneDeps deps;
  Button *button;

  static void refreshSceneCallback(void *arg) {
    esp_task_wdt_add(NULL);
    while (true) {
      esp_task_wdt_reset();
      auto *manager = static_cast<SceneManager *>(arg);
      manager->refreshScene();
      vTaskDelay(15);
    }
  }

public:
  uint32_t frameCount() const { return frames.load(); }
  explicit SceneManager(KnomiWebServer *webServer, UpdateProgress *progress, KlipperStreaming *klipperStreaming,
                        WifiManager *manager, UIConfig *config, KlipperConfig *klipperConfig, DisplayHAL *displayHAL,
                        Button *btn)
      : deps(klipperStreaming, progress, manager, webServer, config, displayHAL, klipperConfig) {
    this->currentScene = new BootupLogoScene(deps);
    this->currentSceneId = SceneId::BootupLogo;
    this->button = btn;
    xTaskCreatePinnedToCore(
        refreshSceneCallback, "displayUpdate", 16000, /* Stack size in words */
        this,
        21,       // see https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-guides/performance/speed.html
        NULL, 0); /* Core ID */
  }

  void refreshScene() {
    if (!deps.webServer->started) {
      currentScene->Tick();
      return;
    }

    SwitchSceneRequest *switchSceneRequest = nullptr;

    if (deps.progress->isInProgress) {
      if (currentSceneId != SceneId::FirmwareUpdate)
        switchSceneRequest = new SwitchSceneRequest(deps, SceneId::FirmwareUpdate);
    } else if (deps.mgr->isInConfigMode()) {
      if (currentSceneId != SceneId::APConfig && currentSceneId != SceneId::BootupLogo)
        switchSceneRequest = new SwitchSceneRequest(deps, SceneId::APConfig);
    } else if (WiFi.isConnected() && !button->isPressed() && !deps.klipperStreaming->connected &&
               currentSceneId != SceneId::NoKlipper && currentSceneId != SceneId::BootupLogo &&
               currentSceneId != SceneId::APConfig) {
      switchSceneRequest = new SwitchSceneRequest(deps, SceneId::NoKlipper);
    } else if (deps.klipperStreaming->connected && currentSceneId != SceneId::BootupLogo &&
               currentSceneId != SceneId::APConfig && currentSceneId != SceneId::FirmwareUpdate) {
      switchSceneRequest = printerNotice();
    }

    // While a notice owns the display, a GIF loop or temperature delta
    // must not send the action back through standby.
    if (switchSceneRequest == nullptr && currentNotice == Notice::None) {
      switchSceneRequest = currentScene->NextScene();
      if (switchSceneRequest != nullptr) {
        LV_LOG_INFO(
            ("Going to switch from " + String(currentSceneId) + " to " + String(switchSceneRequest->id)).c_str());
      }
    }

    if (switchSceneRequest != nullptr) {
      LV_LOG_DEBUG(("Deleting current scene " + String(currentSceneId)).c_str());
      delete currentScene;
      currentScene = nullptr;
      LV_LOG_DEBUG((String("Switching scene to ") + String(switchSceneRequest->id)).c_str());
      currentScene = switchSceneRequest->Provide();
      currentSceneId = switchSceneRequest->id;
      currentNotice = switchSceneRequest->notice;
      if (currentNotice == Notice::None) returnToProgress = false;
      delete switchSceneRequest;
    }
    // Never draw a superseded frame after a terminal event, fault or new job.
    currentScene->Tick();
    if (currentSceneId != SceneId::BootupLogo) ++frames;
  }

private:
  static SceneId noticeScene(Notice notice) {
    switch (notice) {
    case Notice::Home: return SceneId::Homing;
    case Notice::Probe: return SceneId::Leveling;
    case Notice::QGL: return SceneId::QGLeveling;
    case Notice::HeatBed: return SceneId::BedHeating;
    case Notice::HeatNozzle: return SceneId::ExtruderHeating;
    default: return SceneId::Status;
    }
  }

  SwitchSceneRequest *printerNotice() {
    auto *stream = deps.klipperStreaming;
    Notice notice = stream->status.take(millis());
    if (notice == Notice::Success)
      return new SwitchSceneRequest(deps, SceneId::Printing100Percent);

    bool finishing = currentSceneId == SceneId::Printing100Percent || currentSceneId == SceneId::AfterPrint;
    if (finishing && !stream->isPrinting() &&
        (notice == Notice::Wipe || notice == Notice::Purge || noticeScene(notice) != SceneId::Status))
      return nullptr;
    if (notice != Notice::None) {
      if (currentNotice == notice) return nullptr;
      if (currentSceneId == SceneId::Printing1Percent || notice == Notice::Resume) returnToProgress = true;
      if (notice == Notice::Cancel || notice == Notice::Error || notice == Notice::Offline) returnToProgress = false;
      return new SwitchSceneRequest(deps, noticeScene(notice), notice);
    }
    if (currentNotice != Notice::None) {
      // Never route an active job through standby's temperature heuristic.
      if (stream->isPrinting())
        return new SwitchSceneRequest(deps, returnToProgress ? SceneId::Printing1Percent : SceneId::BeforePrint);
      if (currentSceneId == SceneId::Status) return new SwitchSceneRequest(deps, SceneId::Standby);
      currentNotice = Notice::None; // Allow an idle action to finish its animation.
    }
    if (finishing && stream->isPrinting()) return new SwitchSceneRequest(deps, SceneId::Standby);
    return nullptr;
  }
};
