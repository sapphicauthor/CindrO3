// Wi-Fi, Bluetooth and Airplane Mode, for the pane's tiles.
//
// The rule (by design): Wi-Fi and Bluetooth each have their own tile; when both are off, the
// Kindle goes into Airplane Mode, and switching either one on again leaves Airplane Mode.
//
// Set through the Kindle's own services, like the Kindle's settings do (names from
// kindlemodding.org's list of lipc services):
//   com.lab126.cmd   wirelessEnable  1 = radios allowed, 0 = Airplane Mode
//   com.lab126.wifid enable          Wi-Fi on (1) / off (0)
//   com.lab126.btfd  BTenable        Bluetooth on ("1:1") / off ("0:1"), a text value
//   com.lab126.btfd  BTstate         reads Bluetooth's state (1 = on)
// Every change and every reading is written to the log (cindro3.log), so if a Kindle model or
// firmware behaves differently, the log shows what it said.
//
// On a computer (tests) the radios just live in memory.
#pragma once

#include <cstdio>
#include <string>

#ifdef CINDRO3_KINDLE
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace cindro3 {

class Radios {
 public:
  explicit Radios(bool real) : real_(real) { refresh(); }

  bool wifi() const { return wifi_; }
  bool bluetooth() const { return bluetooth_; }
  bool airplane() const { return !wifi_ && !bluetooth_; }

  // Reads the Kindle's current state (when the pane opens: the Kindle's own settings may have
  // changed it while the app wasn't running).
  void refresh() {
    if (!real_) return;
    const int allowed = readInt("com.lab126.cmd", "wirelessEnable", 1);
    const int wifi = readInt("com.lab126.wifid", "enable", 0);
    const int bt = hasBluetooth_ ? readInt("com.lab126.btfd", "BTstate", 0) : 0;
    std::fprintf(stderr, "radios: wirelessEnable=%d wifid.enable=%d btfd.BTstate=%d\n", allowed, wifi, bt);
    wifi_ = allowed != 0 && wifi != 0;
    bluetooth_ = allowed != 0 && bt == 1;
  }

  // This Kindle has no Bluetooth (hardware.h): never ask btfd anything, and Airplane Mode is just
  // Wi-Fi off.
  void setHasBluetooth(bool has) {
    hasBluetooth_ = has;
    if (!has) bluetooth_ = false;
  }

  void setWifi(bool on) { apply(on, bluetooth_); }
  void setBluetooth(bool on) { apply(wifi_, on); }

 private:
  void apply(bool wifi, bool bluetooth) {
    const bool wasAirplane = airplane();
    wifi_ = wifi;
    bluetooth_ = bluetooth;
    if (airplane()) {
      // Both off: the Kindle's Airplane Mode (which switches every radio off).
      set("com.lab126.wifid", "enable", "0", false);
      if (hasBluetooth_) set("com.lab126.btfd", "BTenable", "0:1", true);
      set("com.lab126.cmd", "wirelessEnable", "0", false);
      std::fprintf(stderr, "radios: Airplane Mode on\n");
      return;
    }
    if (wasAirplane) {
      set("com.lab126.cmd", "wirelessEnable", "1", false);
      std::fprintf(stderr, "radios: Airplane Mode off\n");
    }
    set("com.lab126.wifid", "enable", wifi_ ? "1" : "0", false);
    if (hasBluetooth_) set("com.lab126.btfd", "BTenable", bluetooth_ ? "1:1" : "0:1", true);
  }

  int readInt(const char* service, const char* prop, int fallback) {
    std::string cmd = std::string("lipc-get-prop ") + service + " " + prop + " 2>/dev/null";
    FILE* p = popen(cmd.c_str(), "r");
    if (!p) return fallback;
    int value = fallback;
    if (std::fscanf(p, "%d", &value) != 1) value = fallback;
    pclose(p);
    return value;
  }

  // lipc-set-prop SERVICE PROP VALUE (with -s for text values); waits for it to finish.
  void set(const char* service, const char* prop, const char* value, bool text) {
    std::fprintf(stderr, "radios: set %s %s %s\n", service, prop, value);
    if (!real_) return;
#ifdef CINDRO3_KINDLE
    const pid_t pid = fork();
    if (pid == 0) {
      if (text) execlp("lipc-set-prop", "lipc-set-prop", "-s", service, prop, value, (char*)nullptr);
      else execlp("lipc-set-prop", "lipc-set-prop", service, prop, value, (char*)nullptr);
      _exit(127);
    }
    if (pid > 0) {
      int status = 0;
      waitpid(pid, &status, 0);
      if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        std::fprintf(stderr, "radios: that didn't work (status %d)\n", status);
      }
    }
#endif
  }

  bool real_;
  bool wifi_ = true;  // on a computer: Wi-Fi on, Bluetooth off
  bool bluetooth_ = false;
  bool hasBluetooth_ = true;
};

}  // namespace cindro3
