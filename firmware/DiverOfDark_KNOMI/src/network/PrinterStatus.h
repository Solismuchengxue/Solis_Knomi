#pragma once
#include <ArduinoJson.h>
#include <cstdint>
#include <cstring>
#include <mutex>

// WebSocket callbacks and display refresh run on separate tasks. Never retain a
// JsonObject or a String owned by the receive buffer across that boundary.
class PrinterStatus {
public:
  enum class Notice { None, Success, Paused, Resume, Cancel, Runout, Error, Offline, Wipe, Purge };

private:
  enum class Job { Idle, Printing, Paused, Complete, Cancelled, Error };
  struct Sensor {
    bool enabled = false;
    bool missing = false;

    void update(JsonObjectConst fields) {
      if (fields["enabled"].is<bool>()) enabled = fields["enabled"].as<bool>();
      if (fields["filament_detected"].is<bool>()) missing = !fields["filament_detected"].as<bool>();
    }
    bool runout() const { return enabled && missing; }
  };

  mutable std::mutex lock;
  Job job = Job::Idle;
  Sensor extruder, toolhead;
  Notice fault = Notice::None;
  Notice event = Notice::None;
  uint32_t since = 0;
  bool cleaning = false, purging = false;

  static Job decode(const char *value) {
    if (!strcmp(value, "printing")) return Job::Printing;
    if (!strcmp(value, "paused")) return Job::Paused;
    if (!strcmp(value, "complete")) return Job::Complete;
    if (!strcmp(value, "cancelled")) return Job::Cancelled;
    if (!strcmp(value, "error")) return Job::Error;
    return Job::Idle;
  }

public:
  void reset(Notice reason = Notice::None) {
    std::lock_guard<std::mutex> guard(lock);
    job = Job::Idle;
    fault = reason;
    event = Notice::None;
    extruder = toolhead = Sensor{};
    cleaning = purging = false;
  }

  void update(JsonObjectConst data, bool snapshot, uint32_t now) {
    std::lock_guard<std::mutex> guard(lock);
    if (fault != Notice::None) return;
    if (snapshot) {
      // Full subscriptions replace optional objects; deltas only merge present fields.
      extruder = toolhead = Sensor{};
      cleaning = purging = false;
    }
    extruder.update(data["filament_switch_sensor extruder_sensor"]);
    toolhead.update(data["filament_switch_sensor toolhead_sensor"]);
    JsonObjectConst flags = data["gcode_macro _KNOMI_STATUS"];
    if (flags["cleaning"].is<bool>()) cleaning = flags["cleaning"].as<bool>();
    if (flags["purging"].is<bool>()) purging = flags["purging"].as<bool>();

    const char *state = data["print_stats"]["state"].as<const char *>();
    if (!state) return;
    Job next = decode(state);
    if (next == job) return;
    // A fresh connection starts idle. A historical terminal snapshot cannot
    // create an event, and resubscription to the same state never restarts one.
    bool active = job == Job::Printing || job == Job::Paused;
    if (active && next == Job::Complete) event = Notice::Success;
    else if (active && next == Job::Cancelled) event = Notice::Cancel;
    else if (job == Job::Paused && next == Job::Printing) event = Notice::Resume;
    else if (next != Job::Idle || event == Notice::Resume) event = Notice::None;
    if (next != Job::Idle) since = now;
    job = next;
  }

  bool printing() const {
    std::lock_guard<std::mutex> guard(lock);
    return job == Job::Printing;
  }

  Notice take(uint32_t now) {
    std::lock_guard<std::mutex> guard(lock);
    if (fault != Notice::None) return fault;
    if (job == Job::Error) return Notice::Error;
    if (event == Notice::Success) {
      event = Notice::None;
      return Notice::Success;
    }
    if (event == Notice::Cancel && now - since < 3000) return Notice::Cancel;
    if ((job == Job::Printing || job == Job::Paused) && (extruder.runout() || toolhead.runout()))
      return Notice::Runout;
    if (job == Job::Paused) return Notice::Paused;
    if (event == Notice::Resume && now - since < 1500) return Notice::Resume;
    event = Notice::None;
    if (cleaning) return Notice::Wipe;
    if (purging) return Notice::Purge;
    return Notice::None;
  }
};
