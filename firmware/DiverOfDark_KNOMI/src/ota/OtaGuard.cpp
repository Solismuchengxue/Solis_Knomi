#include "OtaGuard.h"
#ifdef KNOMI_OTA_GUARD
#include <atomic>
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs_flash.h>

#if !CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE || !CONFIG_APP_ROLLBACK_ENABLE
#error "KNOMI requires ESP-IDF bootloader and application rollback"
#endif

namespace {
enum class Phase { Blocked, RetryRead, Trial, RollbackNeeded, Confirming, RetryConfirmRead, Recovery, Ready };
std::atomic<Phase> phase{Phase::Blocked};
esp_timer_handle_t timer;
bool fallback;
esp_ota_img_states_t trialState;
constexpr int64_t trialUs = 30000000;
int64_t since, lastFrameTime, deadline, retryAt;
uint32_t lastFrames;

bool readCurrent(esp_ota_img_states_t &state) {
  const auto *running = esp_ota_get_running_partition();
  return running && esp_ota_get_state_partition(running, &state) == ESP_OK &&
         running == esp_ota_get_boot_partition();
}

bool accepted(esp_ota_img_states_t state) {
  return state == ESP_OTA_IMG_VALID || state == ESP_OTA_IMG_UNDEFINED;
}

void reject() {
  phase = Phase::Blocked;
  esp_ota_img_states_t current;
  if (!readCurrent(current) || current != trialState) return;
  if (!fallback) {
    phase = Phase::Recovery;
    return;
  }
  // Success never returns. Reset alone is safe only for a pending image.
  esp_ota_mark_app_invalid_rollback_and_reboot();
  if (current == ESP_OTA_IMG_PENDING_VERIFY) esp_restart();
}

void rollbackWorker(void *) {
  reject();
  vTaskDelete(nullptr);
}

void verifyConfirmation() {
  esp_ota_img_states_t state;
  if (!readCurrent(state)) {
    retryAt = esp_timer_get_time() + 1000000;
    phase = Phase::RetryConfirmRead;
    return;
  }
  if (state != ESP_OTA_IMG_VALID) { reject(); return; }
  phase = Phase::Ready;
}

void timeout(void *) {
  // Never do flash verification on the timer service task. A reset while
  // PENDING_VERIFY makes the bootloader skip this slot on the next boot.
  Phase expected = Phase::Trial;
  if (!phase.compare_exchange_strong(expected, Phase::Blocked)) return;
  if (!fallback) {
    phase = Phase::Recovery;
    return;
  }
  if (trialState == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_restart();
  } else if (xTaskCreate(rollbackWorker, "ota-reject", 6144, nullptr, 5, nullptr) != pdPASS) {
    phase = Phase::RollbackNeeded;
  }
}
}

// Called by initArduino before its default automatic acceptance and NVS setup.
extern "C" bool verifyRollbackLater() {
  OtaGuard::begin();
  return true;
}

// Arduino 2.x erases the NVS partition on NO_FREE_PAGES or NEW_VERSION_FOUND.
// Propagate failure without granting permission to erase credentials, even
// outside a trial or if the trial timer could not be started.
extern "C" esp_err_t __real_nvs_flash_init();
extern "C" esp_err_t __wrap_nvs_flash_init() {
  const auto result = __real_nvs_flash_init();
  if (result == ESP_OK) return result;
  if (phase == Phase::Trial) reject();
  phase = Phase::Blocked;
  return ESP_FAIL;
}

void OtaGuard::begin() {
  phase = Phase::Blocked;
  esp_ota_img_states_t state;
  if (!readCurrent(state)) {
    // NOT_FOUND also covers failed flash mappings and invalid metadata.
    retryAt = esp_timer_get_time() + 1000000;
    phase = Phase::RetryRead;
    return;
  }
  if (accepted(state)) {
    phase = Phase::Ready;
    return;
  }
  if (state != ESP_OTA_IMG_PENDING_VERIFY && state != ESP_OTA_IMG_NEW) return;

  trialState = state;
  fallback = esp_ota_check_rollback_is_possible();
  since = lastFrameTime = 0;
  lastFrames = 0;
  phase = Phase::Trial;
  deadline = esp_timer_get_time() + trialUs;
  esp_timer_create_args_t args = {};
  args.callback = timeout;
  args.name = "ota-trial";
  if (esp_timer_create(&args, &timer) != ESP_OK ||
      esp_timer_start_once(timer, trialUs) != ESP_OK) {
    reject();
  }
}

void OtaGuard::tick(bool ready, uint32_t frames) {
  if (phase == Phase::RetryConfirmRead && esp_timer_get_time() >= retryAt) {
    verifyConfirmation();
    return;
  }
  if (phase == Phase::RollbackNeeded) { reject(); return; }
  if (phase == Phase::RetryRead && esp_timer_get_time() >= retryAt) begin();
  if (phase != Phase::Trial) return;
  const int64_t now = esp_timer_get_time();
  if (now >= deadline) {
    timeout(nullptr);
    return;
  }
  if (!ready || !frames || now - lastFrameTime > 1000000) since = 0;
  if (frames == lastFrames) return;
  lastFrames = frames;
  lastFrameTime = now;
  if (!ready || !frames) return;
  if (!since) since = now;
  if (now - since < 5000000) return;

  // Keep the original trial deadline armed across transient metadata failures.
  esp_ota_img_states_t state;
  if (!readCurrent(state) || state != trialState) return;
  if (esp_timer_get_time() >= deadline) { timeout(nullptr); return; }
  Phase expected = Phase::Trial;
  if (!phase.compare_exchange_strong(expected, Phase::Confirming)) return;
  esp_timer_stop(timer);
  esp_timer_delete(timer);
  if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) {
    reject();
    return;
  }
  verifyConfirmation();
}

bool OtaGuard::canUpdate() {
  esp_ota_img_states_t state;
  return phase == Phase::Ready && readCurrent(state) && accepted(state);
}

// Only after the normal Basic-auth dispatch. No bootstrap uploads in recovery.
// A failed rollback probe alone is NOT proof that the other image is bad.
bool OtaGuard::canRecover(bool configured) {
  esp_ota_img_states_t state;
  if (!configured || phase != Phase::Recovery || !readCurrent(state) ||
      state != trialState || esp_ota_check_rollback_is_possible()) return false;
  const auto *running = esp_ota_get_running_partition();
  const auto *next = esp_ota_get_next_update_partition(nullptr);
  if (!running || !next || running->size != 0x170000 || next->size != 0x170000 ||
      !((running->address == 0x10000 && next->address == 0x180000) ||
        (running->address == 0x180000 && next->address == 0x10000))) return false;
  const esp_partition_pos_t location = {next->address, next->size};
  esp_image_metadata_t meta = {};
  return esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &location, &meta) == ESP_ERR_IMAGE_INVALID;
}
#endif
