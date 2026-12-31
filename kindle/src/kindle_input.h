// Kindle (Linux) input: the touchscreen and the "going to sleep" signal.
#pragma once

#include "gesture.h"
#include "touch_decoder.h"

#include <string>

namespace cindro3 {

// What the Kindle's power service just told us.
enum class PowerEvent { None, Sleep, Wake };

// Asks the Kindle to go to sleep, exactly like a press of the power button
// (`lipc-set-prop -i com.lab126.powerd powerButton 1`). The Kindle then sends a Sleep event.
void pressPowerButton();

// The power service's state (`lipc-get-prop com.lab126.powerd state`): "active" while awake; anything
// else ("screenSaver", "readyToSuspend", "suspended", ...) is on the way to or in sleep; "" if it can't
// be read. Asked directly,
// so a missed wake event can never leave the app thinking the Kindle is still asleep.
std::string powerdState();

class KindleInput {
 public:
  ~KindleInput();

  // Finds the touchscreen (/dev/input/event*, name "fts_ts" on the Paperwhite 6; a multi-touch
  // device is preferred over a single-point one, such as a pen), maps its coordinates to the screen
  // size and takes it over (EVIOCGRAB), so taps don't also reach the Kindle's own home screen
  // underneath. Every input device it sees is logged.
  bool openTouch(int screenWidth, int screenHeight, bool swapAxes, bool mirrorX, bool mirrorY,
                 std::string* error);

  // Starts `lipc-wait-event` listeners on the power service: going to sleep (power button, sleep
  // timer, cover), waking up, and one for every event ('*') that logs what this firmware really sends
  // and catches other wake names (exitingScreenSaver, wakeupFromSuspend). Events are recognised by
  // name, so duplicates are harmless.
  void watchPower();

  // Waits up to `timeoutMs` for input and feeds touches to `gestures`. Returns Sleep or Wake when
  // the power service says so (the app stays running through sleep).
  PowerEvent pump(GestureClassifier& gestures, int timeoutMs);

  int touchFd() const { return touchFd_; }

  // Reading orientation (rotation.h): touches are turned into the rotated picture's coordinates.
  void setRotation(int ours) { rotation_ = ours; }

 private:
  void readTouch(GestureClassifier& gestures);
  void handleFrame(const TouchFrame& frame, GestureClassifier& gestures);
  TouchState queryTouchState() const;  // after an overflow (SYN_DROPPED), from the kernel
  void mapPoint(int rawX, int rawY, int& x, int& y) const;  // raw panel coords -> screen pixels

  int touchFd_ = -1;
  static constexpr int kPowerListeners = 3;
  int powerFd_[kPowerListeners] = {-1, -1, -1};  // goingToScreenSaver, outOfScreenSaver, '*'
  int powerPid_[kPowerListeners] = {-1, -1, -1};
  int minX_ = 0, maxX_ = 0, minY_ = 0, maxY_ = 0;
  int screenW_ = 0, screenH_ = 0;
  bool swap_ = false, mirrorX_ = false, mirrorY_ = false;
  int rotation_ = 0;
  TouchDecoder decoder_{true, true};  // raw events -> fingers (touch_decoder.h), set up by openTouch
  bool mt_ = true;                    // the panel reports multi-touch positions
  int slots_ = 0;                     // its number of slots (0: none, or not multi-touch)
  bool hasBtnTouch_ = false;          // the panel has the BTN_TOUCH key ("a finger is down")
  bool wasContact_ = false;
};

uint32_t nowMs();

}  // namespace cindro3
