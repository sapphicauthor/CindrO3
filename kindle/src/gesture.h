// Turns raw finger down / move / up events into the taps, long presses and swipes FreeInkUI
// understands (its InputSnapshot). The thresholds are FreeInk's InputManager values, which are in
// design pixels (235 dpi); they are scaled to the panel's dpi so a tap feels the same on the Kindle.
//
// Pure code (no Linux, no hardware), so it is unit-tested on a computer: tests/test_gesture.cpp.
#pragma once

#include <FreeInkUI.h>

#include <cstdint>
#include <cstdlib>

namespace cindro3 {

struct GestureThresholds {
  int tapSlopPx;          // TOUCH_TAP_SLOP_PX: movement still counted as "not moving" for a long press
  int tapReleaseSlopPx;   // TOUCH_TAP_RELEASE_SLOP_PX: largest movement at release that is still a tap
  int swipeMinPx;         // TOUCH_SWIPE_MIN_PX
  uint32_t swipeMaxMs;    // TOUCH_SWIPE_MAX_MS
  uint32_t longPressMs;   // TOUCH_LONG_PRESS_MS
  int pinchStepPx;        // two-finger separation change that counts as one reader font-size step

  // FreeInk's numbers, scaled from AvesO3's 235 dpi to this panel — except the long-press
  // stillness: a fingertip on the Kindle's big capacitive panel drifts more than FreeInk's 28 px
  // (about 3 mm) while held, which turned long presses into taps. It now uses the tap release slop,
  // so a press that would still count as a tap can also become a long press.
  static GestureThresholds forDpi(int dpi) {
    const auto scale = [dpi](int px) { return (px * dpi + 117) / 235; };
    return GestureThresholds{scale(59), scale(59), scale(60), 700, 500, scale(80)};
  }
};

class GestureClassifier {
 public:
  explicit GestureClassifier(GestureThresholds t) : t_(t) {}

  // Feed every finger event (time in ms, position in screen pixels).
  void down(uint32_t ms, int x, int y) {
    down_ = true;
    longFired_ = false;
    startMs_ = ms;
    startX_ = lastX_ = x;
    startY_ = lastY_ = y;
    pendingPress_ = true;
  }
  void move(int x, int y) {
    lastX_ = x;
    lastY_ = y;
  }
  void up(uint32_t ms) {
    if (!down_) return;
    down_ = false;
    pendingUp_ = true;
    upMs_ = ms;
  }

  // Drops any one-finger gesture in progress without emitting a tap or swipe (used when a second
  // finger lands, so a pinch can't also turn a page).
  void cancel() {
    down_ = false;
    pendingPress_ = false;
    pendingUp_ = false;
    longFired_ = false;
  }

  // Two-finger pinch/spread, for the reader's font size. `pinchSteps()` is signed: positive while
  // the fingers are farther apart than where they started (spread = bigger), negative for a pinch.
  void pinchBegin(int separationPx) {
    cancel();
    pinchActive_ = true;
    pinchStartSep_ = separationPx;
    pinchSteps_ = 0;
  }
  void pinchUpdate(int separationPx) {
    if (!pinchActive_) return;
    const int step = t_.pinchStepPx > 0 ? t_.pinchStepPx : 1;
    pinchSteps_ = (separationPx - pinchStartSep_) / step;
  }
  void pinchEnd() {
    if (!pinchActive_) return;
    pinchActive_ = false;
    pinchEnded_ = true;
  }
  bool pinchActive() const { return pinchActive_; }
  int pinchSteps() const { return pinchSteps_; }
  bool takePinchEnded() {  // true once, right after the fingers lift
    const bool e = pinchEnded_;
    pinchEnded_ = false;
    return e;
  }

  // Call once per loop: returns what happened since the last call.
  freeink::ui::InputSnapshot poll(uint32_t nowMs) {
    freeink::ui::InputSnapshot s;
    dragY_ = 0;
    if (pendingPress_) {
      pendingPress_ = false;
      s.touchPressed = true;
      s.touchX = static_cast<int16_t>(startX_);
      s.touchY = static_cast<int16_t>(startY_);
    }
    const int dx = lastX_ - startX_;
    const int dy = lastY_ - startY_;
    if (down_) {
      // A finger held still long enough is a long press (fired once, while still down).
      if (!longFired_ && nowMs - startMs_ >= t_.longPressMs && std::abs(dx) <= t_.tapSlopPx &&
          std::abs(dy) <= t_.tapSlopPx) {
        longFired_ = true;
        s.longPress = true;
        s.touchReleased = true;  // FreeInkUI routes a long press as a release flagged longPress
        s.touchX = static_cast<int16_t>(startX_);
        s.touchY = static_cast<int16_t>(startY_);
      } else {
        s.touchHeld = true;
        s.touchX = static_cast<int16_t>(lastX_);
        s.touchY = static_cast<int16_t>(lastY_);
      }
    }
    if (pendingUp_) {
      pendingUp_ = false;
      const uint32_t duration = upMs_ - startMs_;
      if (!longFired_ && std::abs(dy) >= t_.swipeMinPx && std::abs(dy) > std::abs(dx)) {
        dragY_ = dy;
        dragStartY_ = startY_;
      }
      if (longFired_) {
        // already reported
      } else if (std::abs(dx) >= t_.swipeMinPx && std::abs(dx) > std::abs(dy) && duration <= t_.swipeMaxMs) {
        swipeStartX_ = startX_;
        swipeStartY_ = startY_;
        (dx < 0 ? s.swipeLeft : s.swipeRight) = true;
      } else if (std::abs(dy) >= t_.swipeMinPx && std::abs(dy) > std::abs(dx) && duration <= t_.swipeMaxMs) {
        swipeStartX_ = startX_;
        swipeStartY_ = startY_;
        // Vertical swipes: FreeInkUI pages lists with prev/next.
        (dy < 0 ? s.next : s.prev) = true;
      } else if (std::abs(dx) <= t_.tapReleaseSlopPx && std::abs(dy) <= t_.tapReleaseSlopPx) {
        s.touchReleased = true;
        s.touchX = static_cast<int16_t>(startX_);
        s.touchY = static_cast<int16_t>(startY_);
      }
      s.touchHeld = false;
    }
    return s;
  }

  bool isDown() const { return down_; }

  // Where the finger is (or last was).
  int lastX() const { return lastX_; }
  int lastY() const { return lastY_; }

  // Where the last swipe began (y), e.g. to tell a swipe down from the top edge.
  int swipeStartY() const { return swipeStartY_; }
  int swipeStartX() const { return swipeStartX_; }  // (x), e.g. a swipe in from the left edge

  // For scrolling: how far a finger that lifted just now had moved up (negative) or down, however
  // slowly (a swipe has to be quick); 0 at every other poll. And where it started (y).
  int dragY() const { return dragY_; }
  int dragStartY() const { return dragStartY_; }

 private:
  GestureThresholds t_;
  bool down_ = false;
  bool longFired_ = false;
  bool pendingPress_ = false;
  bool pendingUp_ = false;
  uint32_t startMs_ = 0;
  uint32_t upMs_ = 0;
  int startX_ = 0, startY_ = 0, lastX_ = 0, lastY_ = 0;
  int swipeStartY_ = -1, swipeStartX_ = -1;
  int dragY_ = 0, dragStartY_ = -1;
  bool pinchActive_ = false;
  bool pinchEnded_ = false;
  int pinchStartSep_ = 0;
  int pinchSteps_ = 0;
};

}  // namespace cindro3
