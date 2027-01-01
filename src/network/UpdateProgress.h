#pragma once
#include <atomic>

struct UpdateProgress {
  std::atomic<bool> isInProgress{false};

  std::atomic<int> current{0};
  std::atomic<int> total{0};

  std::atomic<bool> canStartUpdate{false};

  bool waitForCanWrite() const {
    const uint32_t now = millis();
    while (!canStartUpdate && uint32_t(millis() - now) < 500) {
      vTaskDelay(pdMS_TO_TICKS(25));
    }
    return canStartUpdate;
  }
};
