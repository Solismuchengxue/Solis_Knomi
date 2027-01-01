#pragma once
#include <ArduinoJson.h>
#include <cstdint>
#include <cstring>
#include <mutex>

// WebSocket callbacks and display refresh run on separate tasks. Never retain a
// JsonObject or a String owned by the receive buffer across that boundary.
class PrinterStatus {
public:
  enum class Notice { None, Success, Paused, Resume, Cancel, Runout, Error, Offline, Wipe, Purge,
                      Home, Probe, QGL, HeatBed, HeatNozzle };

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

  // A missed falling edge must not cover the progress display indefinitely.
  // Repeated true snapshots are not new actions. Rearm only on false/reset.
  struct Action {
    bool high = false, suppressed = false;
    uint32_t started = 0;

    void update(JsonVariantConst field, bool snapshot, uint32_t now) {
      if (!snapshot && !field.is<bool>()) return;
      bool value = field.is<bool>() && field.as<bool>();
      if (value && !high) started = now;
      if (!value) suppressed = false;
      high = value;
    }

    bool active(uint32_t now) {
      if (high && int32_t(now - started) >= 10 * 60 * 1000) suppressed = true;
      return high && !suppressed;
    }
  };
  Action home, probe, qgl, heatBed, heatNozzle;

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
    home = probe = qgl = heatBed = heatNozzle = Action{};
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
    home.update(flags["homing"], snapshot, now);
    probe.update(flags["probing"], snapshot, now);
    qgl.update(flags["qgling"], snapshot, now);
    heatBed.update(flags["heating_bed"], snapshot, now);
    heatNozzle.update(flags["heating_nozzle"], snapshot, now);
    if (flags["cleaning"].is<bool>()) cleaning = flags["cleaning"].as<bool>();
    if (flags["purging"].is<bool>()) purging = flags["purging"].as<bool>();

    const char *state = data["print_stats"]["state"].as<const char *>();
    if (!state) return;
    Job next = decode(state);
    if (next == job) return;
    // A fresh connection starts idle. A historical terminal snapshot cannot
    // create an event, and resubscription to the same state never restarts one.
    bool active = job == Job::Printing || job == Job::Paused;
    if (active && next != Job::Printing && next != Job::Paused) {
      for (auto action : {&home, &probe, &qgl, &heatBed, &heatNozzle})
        action->suppressed = action->high;
    }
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
    if (home.active(now)) return Notice::Home;
    if (probe.active(now)) return Notice::Probe;
    if (qgl.active(now)) return Notice::QGL;
    if (heatBed.active(now)) return Notice::HeatBed;
    if (heatNozzle.active(now)) return Notice::HeatNozzle;
    return Notice::None;
  }
};
