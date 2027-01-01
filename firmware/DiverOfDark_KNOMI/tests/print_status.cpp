#include <ArduinoJson.h>
#include <atomic>
#include <cmath>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>
using std::string;
using ulong = unsigned long;
#define LV_LOG_INFO(...) ((void)0)
#define LV_LOG_WARN(...) ((void)0)
#define LV_LOG_DEBUG(...) ((void)0)
class String : public string {
public:
  using string::string;
  bool startsWith(const char *prefix) const { return find(prefix) == 0; }
  size_t write(uint8_t c) { push_back(c); return 1; }
  size_t write(const uint8_t *p, size_t n) { append((const char *)p, n); return n; }
  String(const string &s) : string(s) {}
  explicit String(int value) : string(std::to_string(value)) {}
  explicit operator bool() const { return !empty(); }
  friend String operator+(int n, const String &s) { return std::to_string(n) + s; }
  String(double value, int) : string(std::to_string(value)) {}
};
uint32_t clockMs = 2000;
uint32_t millis() { return clockMs; }
void esp_task_wdt_add(void *) {}
void esp_task_wdt_reset() {}
void vTaskDelay(int) {}
void xTaskCreatePinnedToCore(...) {}
struct Button { bool isPressed() { return false; } };
struct WifiManager { bool isInConfigMode() { return false; } };
struct Network { bool isConnected() { return true; } } WiFi;
struct KnomiWebServer { bool started = true; };
struct UpdateProgress { bool isInProgress = false, canStartUpdate = false; int current = 1, total = 2; };
struct KlipperConfig {
  String method = "slicer";
  String getHost() { return "test"; }
  String getPrintPercentageMethod() { return method; }
  bool getSkipStandbyAlternate() { return true; }
};
struct Config { KlipperConfig k; KlipperConfig *getKlipperConfig() { return &k; } };
struct UIConfig { int getBackgroundColor() { return 0; } };
using esp_websocket_client_handle_t = void *;
using esp_event_base_t = int;
struct esp_websocket_client_config_t { const char *uri; bool disable_auto_reconnect; };
struct esp_websocket_event_data_t { int data_len; char *data_ptr; int payload_len, payload_offset; };
enum { WEBSOCKET_EVENT_ANY, WEBSOCKET_EVENT_CONNECTED, WEBSOCKET_EVENT_DISCONNECTED,
       WEBSOCKET_EVENT_ERROR, WEBSOCKET_EVENT_DATA, portMAX_DELAY };
void (*onEvent)(void *, int, int32_t, void *);
void *context;
string subscription;
void *esp_websocket_client_init(void *p) { return &context; }
void esp_websocket_register_events(void *, int, decltype(onEvent) cb, void *arg) { onEvent = cb; context = arg; }
void esp_websocket_client_start(void *) { onEvent(context, 0, WEBSOCKET_EVENT_CONNECTED, nullptr); }
bool esp_websocket_client_is_connected(void *) { return true; }
void esp_websocket_client_close(...) {}
void esp_websocket_client_stop(...) {}
void esp_websocket_client_destroy(...) {}
void esp_websocket_client_send_text(void *, const char *s, size_t, int) {
  if (strstr(s, "printer.objects.subscribe")) subscription = s;
}
string screen;
int successes = 0, checks = 0, failures = 0;
static string uploaded;
static bool broken = false;
static int paints = 0;
struct DisplayHAL {
  void setBackgroundColor(int) { screen.clear(); }
  void drawStatusIcon(const char *filename) {
    ++paints;
    screen = string(filename).substr(0,strlen(filename)-4);
    for (char &c : screen) c = char(toupper(c));
  }
};
enum fontSize { small, large };
struct TextLabel {
  TextLabel(UIConfig *, fontSize, int, int) {}
  void setText(String &s) { screen = s; }
  void tick(DisplayHAL *) {}
};
struct Arc { Arc(UIConfig *) {} void setProgress(int) {} void tick(DisplayHAL *) {} };
struct ResourceImage {
  ResourceImage(const string &s,int=0,int=0):name(s) {}
  static ResourceImage *optional(const char *s) { return uploaded == s ? new ResourceImage(s) : nullptr; }
  bool failed() const { return broken; }
  string name;
  bool played = false;
  bool isPlayedToEnd() { return played; }
  void tick(DisplayHAL *) { if (!played && name == "Print_ok") ++successes; screen = name; played = true; }
};
struct KnownResourceImages {
#define IMAGE(n) static ResourceImage *get_##n(int = 0, int = 0) { return new ResourceImage{#n}; }
  IMAGE(AP_Config) IMAGE(AP_Config_Back) IMAGE(AfterPrinting) IMAGE(BTT_LOGO) IMAGE(BeforePrinting)
  IMAGE(Disconnect_Back) IMAGE(Home) IMAGE(Print_ok) IMAGE(Printing) IMAGE(Standby) IMAGE(Voron)
  IMAGE(bed_temp) IMAGE(ext_temp) IMAGE(probing) IMAGE(qgling)
};
#include "scenes.inc"

void frame(string s) {
  int n = static_cast<int>(s.size());
  esp_websocket_event_data_t data{n, s.data(), n, 0};
  onEvent(context, 0, WEBSOCKET_EVENT_DATA, &data);
}
void update(string fields, bool snapshot = false) {
  frame(snapshot ? "{\"id\":5434,\"result\":{\"status\":{" + fields + "}}}" :
                   "{\"method\":\"notify_status_update\",\"params\":[{" + fields + "},12.3]}");
}
void state(string s, bool snapshot = false) { update("\"print_stats\":{\"state\":\"" + s + "\"}", snapshot); }
void check(bool ok, const char *what) {
  ++checks;
  if (!ok) { ++failures; std::cerr << "FAIL " << what << " (screen=" << screen << ")\n"; }
}
int main() {
  Config config; KlipperStreaming stream(&config); WifiManager wifi; KnomiWebServer web;
  UpdateProgress ota; UIConfig styles; DisplayHAL hal; Button button;
  SceneManager display(&web, &ota, &stream, &wifi, &styles, &config.k, &hal, &button);
  auto draw = [&](int ms = 0) {
    clockMs += ms;
    for (int i = 0; i < 10; ++i) { ++clockMs; display.refreshScene(); }
  };
  auto expect = [&](const char *s) { draw(); check(screen == s, s); };
  auto ready = [&] { frame(R"({"id":5153,"result":{"state":"ready"}})"); clockMs += 1100; stream.tick(); };
  draw();
  check(display.frameCount() == 0, "boot logo alone is not a healthy display");
  stream.start(); ready();
  JsonDocument request;
  check(!deserializeJson(request, subscription), "valid subscription");
  for (const char *key : {"filament_switch_sensor extruder_sensor", "filament_switch_sensor toolhead_sensor",
                           "gcode_macro _KNOMI_STATUS", "display_status", "virtual_sdcard", "print_stats"})
    check(!request["params"]["objects"].as<JsonObjectConst>()[key].isUnbound(), key);
  state("complete", true); expect("Standby"); check(successes == 0, "historical complete");
  check(display.frameCount() > 0, "real scene advanced for OTA health");
  state("printing"); state("complete"); expect("AfterPrinting");
  check(successes == 1, "fast completion before a display tick");
  state("complete", true); draw(5100); expect("Standby"); check(successes == 1, "no replay");
  update(R"("print_stats":{"state":"printing"},"display_status":{"progress":1})"); expect("100%");
  draw(8000); check(screen == "100%" && successes == 1, "percentage is not success");
  state("paused"); expect("PAUSED"); state("printing"); expect("RESUME"); draw(2000); expect("100%");
  state("cancelled"); expect("CANCEL"); draw(4000); state("cancelled", true); expect("Standby");
  state("complete"); draw(); check(successes == 1, "cancel cannot become success");
  state("printing"); state("error"); expect("ERROR"); state("complete"); draw();
  check(successes == 1, "error cannot become success");
  state("printing"); state("complete"); expect("AfterPrinting"); check(successes == 2, "second job");
  state("printing"); expect("100%");
  update(R"("filament_switch_sensor extruder_sensor":{"enabled":false,"filament_detected":false})"); expect("100%");
  update(R"("filament_switch_sensor extruder_sensor":{"enabled":true})"); expect("RUNOUT");
  state("paused"); expect("RUNOUT");
  update(R"("filament_switch_sensor extruder_sensor":{"filament_detected":true})"); expect("PAUSED");
  update(R"("filament_switch_sensor toolhead_sensor":{"enabled":true,"filament_detected":false})"); expect("RUNOUT");
  state("cancelled"); expect("CANCEL"); draw(4000); expect("Standby");
  state("printing", true); expect("100%");
  update(R"("gcode_macro _KNOMI_STATUS":{"cleaning":true})"); expect("WIPE");
  update(R"("gcode_macro _KNOMI_STATUS":{"cleaning":false,"purging":true})"); expect("PURGE");
  update(R"("gcode_macro _KNOMI_STATUS":{"purging":false})"); expect("100%");
  frame(R"({"method":"notify_klippy_shutdown"})"); expect("ERROR");
  ota.isInProgress = true; expect("50%"); ota.isInProgress = false; expect("ERROR");
  frame(R"({"method":"notify_klippy_disconnected"})"); expect("OFFLINE");
  ready(); state("complete", true); draw(6000); check(successes == 2, "reconnect cannot replay");
  state("printing"); expect("100%");
  onEvent(context, 0, WEBSOCKET_EVENT_DISCONNECTED, nullptr); expect("Disconnect_Back");
  clockMs += 1100; stream.tick(); // Tear down the disconnected client.
  clockMs += 1100; stream.tick(); // Start the replacement transport.
  ready(); state("complete", true);
  expect("Standby"); check(successes == 2, "lost connection disarms success");
  frame(R"({"id":5153,"result":{"state":"error"}})"); expect("ERROR");
  ready(); state("standby", true); expect("Standby");
  update(R"("filament_switch_sensor extruder_sensor":{"enabled":true,"filament_detected":false})");
  expect("Standby");
  update(R"("print_stats":{"state":"printing"},"filament_switch_sensor extruder_sensor":{"enabled":true})", true);
  expect("100%");
  state("complete"); state("standby"); expect("AfterPrinting"); check(successes == 3, "fast idle after complete");
  state("printing"); state("complete"); state("printing"); expect("100%");
  check(successes == 3, "new job supersedes undrawn completion");
  update(R"("gcode_macro _KNOMI_STATUS":{"cleaning":true,"purging":true})"); expect("WIPE");
  state("paused"); expect("PAUSED"); state("cancelled"); expect("CANCEL");
  update(R"("gcode_macro _KNOMI_STATUS":{"cleaning":false,"purging":false})"); draw(3500);
  update(R"("print_stats":{"state":"printing","filament_used":12},"virtual_sdcard":{"progress":0.375,"file_position":120},"display_status":{"progress":0.625})");
  frame(R"({"id":66829,"result":{"filament_total":48,"gcode_start_byte":30,"gcode_end_byte":150}})");
  expect("62%");
  for (auto method : {"file-relative", "file-absolute", "filament"}) {
    config.k.method = method;
    for (int i = 0; i < 22; ++i) draw();
    expect(config.k.method == "filament" ? "25%" : "37%");
  }
  state("standby"); expect("Standby");
  state("printing"); state("complete"); display.refreshScene();
  int beforeNewJob = successes;
  state("printing"); display.refreshScene();
  check(successes == beforeNewJob, "must not draw the old success frame after the next job starts");
  state("standby"); expect("Standby");
  update(R"("gcode_macro _KNOMI_STATUS":{"homing":true,"probing":true})"); expect("Home");
  update(R"("gcode_macro _KNOMI_STATUS":{"homing":false,"probing":false})"); expect("Standby");
  for (auto item : std::vector<std::pair<string,string>>{{"homing","Home"},{"probing","probing"},{"qgling","qgling"},
                                                          {"heating_bed","bed_temp"},{"heating_nozzle","ext_temp"}}) {
    update("\"gcode_macro _KNOMI_STATUS\":{\"" + item.first + "\":true}"); expect(item.second.c_str());
    update("\"gcode_macro _KNOMI_STATUS\":{\"" + item.first + "\":false}"); expect("Standby");
  }
  frame(R"({"method":"notify_status_update","params":[{"print_stats":{"state":"printing"}},94.1]})");
  expect("25%");
  int beforeStale = successes;
  frame(R"({"id":5434,"result":{"eventtime":91.1,"status":{"print_stats":{"state":"complete"}}}})");
  expect("25%"); check(successes == beforeStale, "stale subscription cannot finish a new job");
  frame(R"({"id":5434,"result":{"eventtime":95.1,"status":{"print_stats":{"state":"complete"}}}})");
  expect("AfterPrinting"); check(successes == beforeStale + 1, "fresh snapshot can reconcile a missed completion");
  frame(R"({"method":"notify_klippy_shutdown"})"); expect("ERROR");
  ready();
  frame(R"({"id":5434,"result":{"eventtime":2.0,"status":{"gcode_macro _KNOMI_STATUS":{"homing":true}}}})");
  expect("Home");
  frame(R"({"method":"notify_klippy_disconnected"})"); expect("OFFLINE");
  ready(); state("standby", true); expect("Standby");
  // The old standby-only dispatch missed every macro once the progress arc was up.
  config.k.method = "slicer";
  auto flags = [&](string fields) { update("\"gcode_macro _KNOMI_STATUS\":{" + fields + "}"); };
  auto nextFrame = [&](const char *want) { ++clockMs; display.refreshScene(); check(screen == want, want); };
  for (auto percent : {0, 37}) {
    update("\"print_stats\":{\"state\":\"printing\"},\"display_status\":{\"progress\":" +
           string(percent ? "0.37" : "0") + "}", true);
    const char *progress = percent ? "37%" : "0%";
    expect(progress);
    for (auto item : std::vector<std::pair<string,string>>{{"homing","Home"},{"qgling","qgling"},{"probing","probing"},
                                                            {"heating_nozzle","ext_temp"},{"heating_bed","bed_temp"}}) {
      flags("\"" + item.first + "\":true");
      nextFrame(item.second.c_str());
      draw(item.first == "heating_bed" ? 47000 : 950);
      check(screen == item.second, "hold while flag is true");
      flags("\"" + item.first + "\":false");
      nextFrame(progress);
    }
    state("standby"); expect("Standby");
  }
  update(R"("print_stats":{"state":"printing"},"display_status":{"progress":0})");
  expect("0%");
  flags(R"("homing":true)"); nextFrame("Home");
  flags(R"("homing":false,"qgling":true)"); nextFrame("qgling");
  draw(20000); check(screen == "qgling", "Z tilt remains visible");
  flags(R"("qgling":false,"probing":true)"); nextFrame("probing");
  update(R"("heater_bed":{"target":60,"temperature":36},"display_status":{"progress":0.625})");
  flags(R"("probing":false,"heating_nozzle":true)"); nextFrame("ext_temp");
  flags(R"("heating_nozzle":false,"heating_bed":true)"); nextFrame("bed_temp");
  flags(R"("heating_bed":false)"); nextFrame("62%");
  update(R"("heater_bed":{"target":0})");
  flags(R"("probing":true,"purging":true)"); expect("PURGE");
  flags(R"("cleaning":true,"purging":false)"); expect("WIPE");
  flags(R"("cleaning":false)"); nextFrame("probing");
  state("paused"); expect("PAUSED"); state("printing"); expect("RESUME");
  draw(1600); check(screen == "probing", "action survives pause");
  state("cancelled"); expect("CANCEL"); draw(3100); expect("Standby");
  state("printing"); expect("62%");
  flags(R"("qgling":true)"); expect("qgling");
  state("error"); expect("ERROR"); state("standby"); expect("Standby");
  state("printing"); expect("62%");
  flags(R"("heating_bed":true)"); expect("bed_temp");
  state("complete"); expect("AfterPrinting"); draw(5100); expect("Standby");
  state("printing"); expect("62%");
  flags(R"("homing":true)"); expect("Home");
  state("printing", true); nextFrame("62%");
  flags(R"("probing":true)"); expect("probing");
  draw(590000);
  update(R"("print_stats":{"state":"printing"},"gcode_macro _KNOMI_STATUS":{"probing":true})", true);
  draw(20000); expect("62%");
  flags(R"("probing":true)"); expect("62%");
  flags(R"("probing":false)"); flags(R"("probing":true)"); expect("probing");
  update(R"("filament_switch_sensor extruder_sensor":{"enabled":true,"filament_detected":false})");
  expect("RUNOUT");
  update(R"("filament_switch_sensor extruder_sensor":{"filament_detected":true})"); expect("probing");
  state("standby"); expect("Standby");
  // A subscription can land during an action, before the first progress frame.
  update(R"("print_stats":{"state":"printing"},"gcode_macro _KNOMI_STATUS":{"heating_bed":true},"heater_bed":{"temperature":35,"target":60})", true);
  expect("bed_temp");
  flags(R"("heating_bed":false)"); expect("62%");
  state("standby"); expect("bed_temp"); // idle temperature fallback is still available
  update(R"("heater_bed":{"target":0})"); expect("Standby");
  flags(R"("homing":true)"); expect("Home");
  ota.isInProgress = true; expect("50%"); ota.isInProgress = false; expect("Home");
  frame(R"({"method":"notify_klippy_disconnected"})"); expect("OFFLINE");
  ready(); state("standby", true); expect("Standby");
  SceneDeps deps(&stream,&ota,&wifi,&web,&styles,&hal,&config.k);
  using N = PrinterStatus::Notice;
  for (auto item : std::vector<std::pair<N,string>>{{N::Paused,"Paused.gif"},{N::Resume,"Resume.gif"},
       {N::Cancel,"Cancel.gif"},{N::Error,"Error.gif"},{N::Runout,"Runout.gif"},{N::Offline,"Offline.gif"},
       {N::Wipe,"Wipe.gif"},{N::Purge,"Purge.gif"}}) {
    uploaded = item.second;
    { StatusScene scene(deps,item.first); scene.Tick(); check(screen==uploaded,"custom GIF selected"); }
    broken=true;
    { int before=paints; StatusScene scene(deps,item.first); scene.Tick(); scene.Tick();
      check(paints==before+1,"decode failure paints fallback once"); }
    broken=false; uploaded.clear();
    { int before=paints; StatusScene scene(deps,item.first); scene.Tick(); scene.Tick();
      check(paints==before+1,"missing file paints fallback once"); }
  }
  std::cout << checks << " display checks, " << failures << " failures\n";
  return failures != 0;
}
