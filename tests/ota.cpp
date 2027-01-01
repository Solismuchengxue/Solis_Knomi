#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <algorithm>
#define CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE 1
#define CONFIG_APP_ROLLBACK_ENABLE 1
#define KNOMI_OTA_GUARD 1
static int checks;
#define CHECK(x) do { ++checks; if (!(x)) {printf("FAIL %d: %s\n", __LINE__, #x); exit(1);} } while (0)
enum esp_ota_img_states_t { ESP_OTA_IMG_NEW, ESP_OTA_IMG_PENDING_VERIFY, ESP_OTA_IMG_VALID, ESP_OTA_IMG_INVALID, ESP_OTA_IMG_ABORTED, ESP_OTA_IMG_UNDEFINED };
constexpr int ESP_OK = 0, ESP_ERR_NOT_FOUND = -1;
using esp_timer_handle_t = void*;
struct esp_timer_create_args_t { void (*callback)(void*); const char* name; };
static esp_ota_img_states_t image;
static int64_t now;
static int marks, rejects, resets, markResult, readResult, timerResult, nvsResult;
static bool oldValid, persisted, failReadback;
static bool taskOk;
static void (*workerFn)(void*);
constexpr int pdPASS = 1;
int xTaskCreate(void (*fn)(void *),const char *,int,void *,int,void *) {
  if (!taskOk) return 0;
  workerFn = fn;
  return pdPASS;
}
void vTaskDelete(void *) {}
static void (*alarmFn)(void*);
int64_t esp_timer_get_time() { return now; }
int esp_timer_create(const esp_timer_create_args_t *args, void **timer) {
  alarmFn = args->callback; *timer = &image; return timerResult;
}
int esp_timer_start_once(void *, uint64_t us) { CHECK(us == 30000000); return 0; }
int esp_timer_stop(void*) { return 0; }
int esp_timer_delete(void*) { return 0; }
using esp_err_t = int;
constexpr int ESP_FAIL = -1, ESP_ERR_NVS_NO_FREE_PAGES = -3, ESP_ERR_NVS_NEW_VERSION_FOUND = -4;
extern "C" int __real_nvs_flash_init() { return nvsResult; }
struct esp_partition_t { uint32_t address, size; };
struct esp_partition_pos_t { uint32_t offset, size; };
struct esp_image_metadata_t {};
constexpr int ESP_IMAGE_VERIFY_SILENT = 1, ESP_ERR_IMAGE_INVALID = 0x2002, ESP_ERR_IMAGE_FLASH_FAIL = 0x2001;
static esp_partition_t running{0x10000,0x170000}, other{0x180000,0x170000};
static int inactiveResult;
auto esp_ota_get_running_partition() { return &running; }
auto esp_ota_get_next_update_partition(const esp_partition_t *) { return &other; }
int esp_image_verify(int mode, const esp_partition_pos_t *part, esp_image_metadata_t *) {
  CHECK(mode == ESP_IMAGE_VERIFY_SILENT && part->offset == other.address && part->size == 0x170000);
  return inactiveResult;
}
static bool matchingBoot = true;
auto esp_ota_get_boot_partition() { return matchingBoot ? &running : nullptr; }
int esp_ota_get_state_partition(const void*, esp_ota_img_states_t *out) { *out = image; return readResult; }
bool esp_ota_check_rollback_is_possible() { return oldValid; }
int esp_ota_mark_app_valid_cancel_rollback() {
  marks++; if (!markResult && persisted) image = ESP_OTA_IMG_VALID;
  if (failReadback) readResult = ESP_ERR_NOT_FOUND;
  return markResult;
}
int esp_ota_mark_app_invalid_rollback_and_reboot() { ++rejects; return -1; }
void esp_restart() { ++resets; }
#include "guard.inc"

void boot(esp_ota_img_states_t initial = ESP_OTA_IMG_PENDING_VERIFY, bool viable = true,
          int timerError = 0, int readError = 0, int nvsError = 0) {
  image = initial; oldValid = viable; persisted = true; alarmFn = nullptr;
  workerFn = nullptr; taskOk = true;
  now = marks = rejects = resets = markResult = 0;
  timerResult = timerError; readResult = readError; nvsResult = nvsError;
  CHECK(verifyRollbackLater());
  int result = __wrap_nvs_flash_init();
  CHECK(result != ESP_ERR_NVS_NO_FREE_PAGES && result != ESP_ERR_NVS_NEW_VERSION_FOUND);
  CHECK((result == ESP_OK) == !nvsError);
}
void run(bool healthy = true, bool advancing = true) {
  for (int i = 1; i <= 80; i++) {
    now = i * 100000;
    OtaGuard::tick(healthy, advancing ? i : 1);
    if (i < 50 && (image == ESP_OTA_IMG_PENDING_VERIFY || image == ESP_OTA_IMG_NEW))
      CHECK(!OtaGuard::canUpdate());
  }
}
int main() {
  boot(ESP_OTA_IMG_PENDING_VERIFY,true,0,ESP_ERR_NOT_FOUND);
  CHECK(!OtaGuard::canUpdate() && !marks && !alarmFn);
  run(false);
  CHECK(!OtaGuard::canUpdate() && !marks && !resets && !alarmFn);
  readResult = ESP_OK;
  now = 9100000;
  OtaGuard::tick(true,1);
  CHECK(alarmFn && !OtaGuard::canUpdate() && !marks);
  for (int i=92;i<=160;i++) {
    now = i*100000;
    OtaGuard::tick(true,i);
  }
  CHECK(OtaGuard::canUpdate() && marks == 1);
  readResult = ESP_ERR_NOT_FOUND;
  CHECK(!OtaGuard::canUpdate());
  readResult = ESP_OK;
  matchingBoot = false;
  CHECK(!OtaGuard::canUpdate());
  boot(); run(); CHECK(!marks && !OtaGuard::canUpdate());
  matchingBoot = true;
  boot(); readResult = ESP_ERR_NOT_FOUND; run();
  CHECK(!marks && !resets && !OtaGuard::canUpdate());
  readResult = ESP_OK; now += 100000; OtaGuard::tick(true,81);
  CHECK(marks == 1 && OtaGuard::canUpdate());
  boot(); failReadback = true; run();
  CHECK(marks == 1 && !resets && !OtaGuard::canUpdate());
  failReadback = false; readResult = ESP_OK; now += 1100000; OtaGuard::tick(true,81);
  CHECK(marks == 1 && OtaGuard::canUpdate());
  boot(ESP_OTA_IMG_VALID,true,0,ESP_ERR_NOT_FOUND,-1);
  readResult = ESP_OK; run(); CHECK(!OtaGuard::canUpdate());
  boot(ESP_OTA_IMG_VALID); run(false);
  CHECK(OtaGuard::canUpdate() && !alarmFn && !marks && !resets);
  boot(ESP_OTA_IMG_NEW); CHECK(!OtaGuard::canUpdate() && alarmFn); run();
  CHECK(OtaGuard::canUpdate() && marks == 1 && image == ESP_OTA_IMG_VALID);
  alarmFn(nullptr); CHECK(!workerFn && !resets);
  boot(ESP_OTA_IMG_NEW); run(false); alarmFn(nullptr);
  CHECK(workerFn && !marks && !OtaGuard::canUpdate());
  workerFn(nullptr); CHECK(rejects == 1 && !resets);
  boot(ESP_OTA_IMG_NEW); taskOk = false; alarmFn(nullptr);
  OtaGuard::tick(true,1); CHECK(rejects == 1 && !marks && !resets);
  boot(ESP_OTA_IMG_NEW); matchingBoot = false; run();
  CHECK(!marks && !rejects && !OtaGuard::canUpdate());
  matchingBoot = true;
  boot(ESP_OTA_IMG_VALID, true, 0, -2); run();
  CHECK(!OtaGuard::canUpdate() && !marks);
  boot(); CHECK(alarmFn && !OtaGuard::canUpdate()); run();
  CHECK(marks == 1 && !resets && OtaGuard::canUpdate()); alarmFn(nullptr); CHECK(!resets);
  boot(); run(false); alarmFn(nullptr); run(); CHECK(!marks && resets == 1 && !OtaGuard::canUpdate());
  boot(); run(true,false); alarmFn(nullptr); CHECK(!marks && resets == 1);
  boot(); alarmFn(nullptr); CHECK(resets == 1 && !marks);
  boot(); run(false);
  for (int i = 250; i <= 305; ++i) {
    now = i * 100000;
    OtaGuard::tick(true, i);
  }
  CHECK(!marks && resets == 1 && !OtaGuard::canUpdate());
  boot(); markResult = -1; run(); CHECK(marks == 1 && rejects == 1 && resets == 1 && !OtaGuard::canUpdate());
  boot(); persisted = false; run(); CHECK(!OtaGuard::canUpdate() && resets == 1);
  boot(ESP_OTA_IMG_PENDING_VERIFY, true, -1); CHECK(resets == 1 && !OtaGuard::canUpdate());
  boot(ESP_OTA_IMG_PENDING_VERIFY, true, 0, 0, -1); CHECK(resets == 1 && !marks);
  boot(ESP_OTA_IMG_PENDING_VERIFY, false); run(false); CHECK(!marks && !resets && !OtaGuard::canUpdate());
  inactiveResult = ESP_ERR_IMAGE_INVALID;
  CHECK(!OtaGuard::canRecover(true));
  alarmFn(nullptr); run();
  CHECK(!marks && !resets && !OtaGuard::canUpdate() && OtaGuard::canRecover(true));
  CHECK(!OtaGuard::canRecover(false));
  inactiveResult = ESP_OK; CHECK(!OtaGuard::canRecover(true));
  inactiveResult = ESP_ERR_IMAGE_FLASH_FAIL; CHECK(!OtaGuard::canRecover(true));
  inactiveResult = ESP_ERR_IMAGE_INVALID;
  oldValid = true; CHECK(!OtaGuard::canRecover(true));
  oldValid = false;
  readResult = ESP_ERR_NOT_FOUND; CHECK(!OtaGuard::canRecover(true));
  readResult = ESP_OK;
  other.address = running.address; CHECK(!OtaGuard::canRecover(true));
  other.address = 0x180000;
  std::swap(running, other);
  CHECK(OtaGuard::canRecover(true));
  other.size -= 4096; CHECK(!OtaGuard::canRecover(true));
  other.size += 4096;
  matchingBoot = false; CHECK(!OtaGuard::canRecover(true));
  matchingBoot = true;
  std::swap(running, other);
  boot(ESP_OTA_IMG_NEW,false); now=31000000; OtaGuard::tick(false,0);
  CHECK(!resets && !marks && OtaGuard::canRecover(true));
  boot(ESP_OTA_IMG_PENDING_VERIFY,false); run();
  CHECK(marks == 1 && OtaGuard::canUpdate() && !OtaGuard::canRecover(true));
  for (int e : {ESP_ERR_NVS_NO_FREE_PAGES, ESP_ERR_NVS_NEW_VERSION_FOUND}) {
    boot(ESP_OTA_IMG_PENDING_VERIFY, false, -1, 0, e); run(); CHECK(!marks && !resets && !OtaGuard::canUpdate());
    CHECK(!OtaGuard::canRecover(true));
    boot(ESP_OTA_IMG_PENDING_VERIFY, true, 0, 0, e); run(); CHECK(!marks && resets == 1);
    boot(ESP_OTA_IMG_VALID, true, 0, 0, e); run(); CHECK(!marks && !resets && !OtaGuard::canUpdate());
  }
  printf("PASS: %d OTA checks\n",checks);
}
