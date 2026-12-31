// The Kindle's frontlight (the "backlight"): brightness and warmth.
//
// Set through the Kindle's own power service:
//   lipc-set-prop com.lab126.powerd flIntensity N        brightness, 0..24 (0 = off on the Paperwhite 6)
//   lipc-set-prop com.lab126.powerd currentAmberLevel N  warmth, 0..24 (0 = coolest/blue, 24 = warmest/red)
// The power service knows what each level means for this hardware, and it remembers the levels after
// the app closes, like the Kindle's own light settings.
//
// On a computer (tests) the levels just live in memory.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>

#ifdef CINDRO3_KINDLE
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace cindro3 {

class Frontlight {
 public:
  static constexpr int kMaxLevel = 24;

  explicit Frontlight(bool real) : real_(real) {
    brightness_ = real_ ? readProp("flIntensity", 12) : 12;
    warmth_ = real_ ? readProp("currentAmberLevel", 0) : 6;
    on_ = brightness_ > 0;
    lastOnLevel_ = on_ ? brightness_ : 12;
    sentBrightness_ = brightness_;
    sentWarmth_ = warmth_;
  }

  int brightness() const { return on_ ? brightness_ : lastOnLevel_; }  // the level shown on the slider
  int warmth() const { return warmth_; }
  bool on() const { return on_; }

  // As a percentage for the readout ("62%"), like AvesO3.
  static int percent(int level) { return (level * 100 + kMaxLevel / 2) / kMaxLevel; }

  // These change the wanted levels; apply() sends them to the Kindle. While a slider is being
  // dragged, main.cpp calls apply() at most every 150 ms (and once more when the finger lifts), so a
  // drag doesn't start dozens of lipc calls a second.

  // Brightness 1..24 (dragging the slider also switches the light on, as on AvesO3).
  void setBrightness(int level) {
    level = clamp(level, 1, kMaxLevel);
    brightness_ = lastOnLevel_ = level;
    on_ = true;
  }

  void setWarmth(int level) { warmth_ = clamp(level, 0, kMaxLevel); }

  // The Backlight tile: off remembers the level, on brings it back.
  void toggle() {
    if (on_) {
      lastOnLevel_ = brightness_ > 0 ? brightness_ : lastOnLevel_;
      on_ = false;
    } else {
      setBrightness(lastOnLevel_);
    }
  }

  // At start-up with the light off: the level to come back to (saved by the app last time).
  void rememberOnLevel(int level) {
    if (!on_ && level > 0) lastOnLevel_ = clamp(level, 1, kMaxLevel);
  }

  bool needsApply() const { return (on_ ? brightness_ : 0) != sentBrightness_ || warmth_ != sentWarmth_; }

  // Sends whatever changed to the Kindle.
  void apply() {
    const int wanted = on_ ? brightness_ : 0;
    if (wanted != sentBrightness_) {
      if (hasLight_) writeProp("flIntensity", wanted);
      sentBrightness_ = wanted;
    }
    if (warmth_ != sentWarmth_) {
      if (hasWarmth_) writeProp("currentAmberLevel", warmth_);
      sentWarmth_ = warmth_;
    }
    ++applied_;
  }

  // Waking from sleep, the Kindle brings the light back at a level of its own choosing — possibly far
  // brighter than yours, in a dark room. This re-sends your levels whatever was sent before.
  void reassert() {
    sentBrightness_ = -1;
    sentWarmth_ = -1;
    apply();
    if (!real_) simKindleLevel_ = sentBrightness_;  // the pretend Kindle now shows it too
  }
  int wantedLevel() const { return on_ ? brightness_ : 0; }
  // What the Kindle's light is at right now (-1 if it can't be read).
  int kindleLevel() {
    if (!real_) return simKindleLevel_ >= 0 ? simKindleLevel_ : sentBrightness_;
    int v = -1;
    return readRaw("flIntensity", &v) ? clamp(v, 0, kMaxLevel) : -1;
  }
  // Kindles with an ambient light sensor (Voyage, Oasis 2/3, Paperwhite 5 Signature, Scribe, Colorsoft…)
  // answer powerd's "alsLux". Their owners may have auto-brightness
  // on — a switch no tool can read — so on those the app follows the Kindle's level, only refusing to
  // wake brighter than yours.
  bool hasLightSensor() {
    if (!real_) return simSensor_;
    if (sensorKnown_) return sensor_;
    int v = -1;
    sensor_ = readRaw("alsLux", &v) && v >= 0;
    sensorKnown_ = true;
    return sensor_;
  }
  // Computer tests only: pretend the Kindle woke at `level`, with or without a light sensor.
  void simulateWake(int level, bool sensor) {
    simKindleLevel_ = level;
    simSensor_ = sensor;
    sentBrightness_ = level;
  }

  int appliedCount() const { return applied_; }  // for tests

  // What this Kindle's light can do (hardware.h): no warm light means no warmth to send; no light
  // at all means nothing to send.
  void setHardware(bool frontlight, bool warmth) {
    hasLight_ = frontlight;
    hasWarmth_ = frontlight && warmth;
  }

 private:
  static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
  bool sensorKnown_ = false, sensor_ = false, simSensor_ = false;
  bool hasLight_ = true, hasWarmth_ = true;
  int simKindleLevel_ = -1;

  // Reads a powerd property as a whole number, without clamping; false if it can't be read.
  bool readRaw(const char* name, int* out) {
    std::string cmd = std::string("lipc-get-prop com.lab126.powerd ") + name + " 2>/dev/null";
    FILE* p = popen(cmd.c_str(), "r");
    if (!p) return false;
    const bool ok = std::fscanf(p, "%d", out) == 1;
    pclose(p);
    return ok;
  }

  int readProp(const char* name, int fallback) {
    std::string cmd = std::string("lipc-get-prop com.lab126.powerd ") + name + " 2>/dev/null";
    FILE* p = popen(cmd.c_str(), "r");
    if (!p) return fallback;
    int value = fallback;
    if (std::fscanf(p, "%d", &value) != 1) value = fallback;
    pclose(p);
    return clamp(value, 0, kMaxLevel);
  }

  void writeProp(const char* name, int value) {
    if (!real_) return;
#ifdef CINDRO3_KINDLE
    // Runs lipc-set-prop and waits for it (a few tens of milliseconds).
    char level[8];
    std::snprintf(level, sizeof(level), "%d", value);
    const pid_t pid = fork();
    if (pid == 0) {
      execlp("lipc-set-prop", "lipc-set-prop", "com.lab126.powerd", name, level, (char*)nullptr);
      _exit(127);
    }
    if (pid > 0) waitpid(pid, nullptr, 0);
#else
    (void)name;
    (void)value;
#endif
  }

  bool real_;
  int brightness_ = 12;
  int warmth_ = 0;
  int lastOnLevel_ = 12;
  bool on_ = true;
  int sentBrightness_ = -1, sentWarmth_ = -1;  // what the Kindle has now
  int applied_ = 0;
};

}  // namespace cindro3
