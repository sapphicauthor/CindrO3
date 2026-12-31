// Turns a touchscreen's raw Linux input events into "which fingers are down, and where", one frame
// per SYN_REPORT. Pure (no hardware), so every Kindle's way of reporting touches can be unit-tested
// on a computer (tests/test_touch.cpp); kindle_input.cpp feeds it from the real device.
//
// Kindle touch panels report in three ways (device behaviour as documented by KOReader's Kindle
// support, used here as a reference):
//   - Multi-touch "protocol B" (most Kindles, the Paperwhite 6 included): ABS_MT_SLOT picks a finger,
//     ABS_MT_TRACKING_ID >= 0 puts it down, -1 lifts it. Up to kMaxSlots slots are followed (a driver
//     may put even a lone finger in slot 2 or higher); the frame reports the first two fingers down.
//   - Multi-touch without slots (the Kindle 2019, "snow" panels): no ABS_MT_SLOT axis, the tracking id
//     names the finger, and a lift is never reported by tracking id, only by BTN_TOUCH 0. Some later
//     units of the same model send -1 like protocol B (a -1 there just ends the frame's list). Tracking ids are given slots through a small
//     table (KOReader saw 0 and 1; anything else still works). In a frame that names fingers by
//     tracking id, a finger it leaves out has lifted (these panels repeat every finger still down);
//     a frame that names none (a plain move) keeps them all.
//   - Single touch (old panels): ABS_X / ABS_Y and BTN_TOUCH.
// BTN_TOUCH 0 means "no finger on the panel" on all of them, so it lifts every finger.
//
// If the kernel's event buffer overflows (SYN_DROPPED), the events up to the next SYN_REPORT are
// gone, and the kernel won't repeat what it already said about fingers still down. The decoder then
// waits for resync(): the caller drops what is still queued, asks the kernel what is down right now
// (kindle_input.cpp, with the EVIOCG* ioctls) and hands it over as a TouchState.
#pragma once

#include <cstdint>

namespace cindro3 {

struct TouchFrame {
  int fingers = 0;           // 0, 1 or 2
  int rawX[2] = {0, 0};      // raw panel coordinates of each finger down, lowest slot first
  int rawY[2] = {0, 0};
};

constexpr int kMaxTouchSlots = 10;

// What the kernel says is on the panel right now, after an overflow. Fields not known stay false.
struct TouchState {
  bool slotsKnown = false;            // protocol B: the slot fields below are valid
  int slot = 0;                       // the current slot (ABS_MT_SLOT)
  int id[kMaxTouchSlots];             // tracking id per slot (-1 = no finger)
  int x[kMaxTouchSlots] = {}, y[kMaxTouchSlots] = {};
  bool touchKnown = false;            // BTN_TOUCH below is valid (the panel has that key)
  bool touchDown = false;
  bool pointKnown = false;            // single touch: ABS_X / ABS_Y below are valid
  int px = 0, py = 0;
  TouchState() {
    for (int& v : id) v = -1;
  }
};

class TouchDecoder {
 public:
  // Linux input constants, kept here so the decoder (and its tests) build without <linux/input.h>.
  static constexpr uint16_t kEvSyn = 0x00, kEvKey = 0x01, kEvAbs = 0x03;
  static constexpr uint16_t kSynReport = 0, kSynDropped = 3;
  static constexpr uint16_t kBtnTouch = 0x14a;
  static constexpr uint16_t kAbsX = 0x00, kAbsY = 0x01;
  static constexpr uint16_t kAbsMtSlot = 0x2f, kAbsMtPositionX = 0x35, kAbsMtPositionY = 0x36,
                            kAbsMtTrackingId = 0x39;

  // multiTouch: the panel reports ABS_MT_POSITION_*. hasSlots: it also has an ABS_MT_SLOT axis.
  TouchDecoder(bool multiTouch, bool hasSlots) : mt_(multiTouch), slots_(hasSlots) {}

  // Feeds one event. Returns true at the end of a frame (SYN_REPORT), with `out` filled in.
  bool feed(uint16_t type, uint16_t code, int32_t value, TouchFrame* out) {
    if (dropping_) {  // the kernel's buffer overflowed: skip to the next frame, then ask for resync()
      if (type == kEvSyn && code == kSynReport) {
        dropping_ = false;
        resyncDue_ = true;
      }
      return false;
    }
    resyncDue_ = false;  // events came in without a resync (no caller for it): carry on from here
    if (type == kEvSyn) {
      if (code == kSynDropped) {
        dropping_ = true;
        seen_ = 0;
        sawId_ = false;
        return false;
      }
      if (code == kSynReport) return endFrame(out);
      return false;
    }
    if (type == kEvKey && code == kBtnTouch) {
      if (value == 0) liftAll();
      else if (!mt_) slot_[0].active = true;  // multi-touch panels say which finger by tracking id
      return false;
    }
    if (type != kEvAbs) return false;
    if (!mt_) {
      if (code == kAbsX) slot_[0].x = value;
      if (code == kAbsY) slot_[0].y = value;
      return false;
    }
    switch (code) {
      case kAbsMtSlot:
        cur_ = value;
        break;
      case kAbsMtTrackingId:
        if (!slots_) {
          sawId_ = true;
          // No slots: the tracking id names the finger. A -1 can't say which finger lifted, so it
          // only marks the frame as naming fingers: the ones not named in it lift at its end.
          if (value < 0) break;
          cur_ = slotForId(value);
        }
        if (valid(cur_)) {
          slot_[cur_].active = value >= 0;
          slot_[cur_].id = value;
          if (!slots_ && value >= 0) seen_ |= 1u << cur_;
        }
        break;
      case kAbsMtPositionX:
        if (valid(cur_)) slot_[cur_].x = value;
        break;
      case kAbsMtPositionY:
        if (valid(cur_)) slot_[cur_].y = value;
        break;
      default:
        break;
    }
    return false;
  }

  // True after an overflow, until resync() (or the next event) – see the top of the file.
  bool resyncDue() const { return resyncDue_; }

  // Takes what the kernel says is down now and returns the frame that follows from it. Whatever the
  // state doesn't say is kept as it was (never a lift that didn't happen).
  TouchFrame resync(const TouchState& s) {
    resyncDue_ = false;
    if (mt_ && slots_ && s.slotsKnown) {  // the slots say exactly which fingers are down
      for (int i = 0; i < kMaxTouchSlots; ++i) {
        slot_[i].active = s.id[i] >= 0;
        slot_[i].id = s.id[i];
        slot_[i].x = s.x[i];
        slot_[i].y = s.y[i];
      }
      cur_ = s.slot;
    } else {
      if (!mt_ && s.pointKnown) {
        slot_[0].x = s.px;
        slot_[0].y = s.py;
      }
      if (s.touchKnown && !s.touchDown) liftAll();  // nothing on the panel
      else if (!mt_ && s.touchKnown) slot_[0].active = true;
    }
    TouchFrame f;
    report(&f);
    return f;
  }

 private:
  struct Slot {
    int x = 0, y = 0;
    int id = -1;               // tracking id of the finger in this slot
    bool active = false;
  };
  static bool valid(int s) { return s >= 0 && s < kMaxTouchSlots; }
  void liftAll() {
    for (Slot& s : slot_) {
      s.active = false;
      s.id = -1;
    }
  }
  // No slots: the slot already holding this tracking id, else the first free one, else slot 0.
  int slotForId(int id) const {
    for (int s = 0; s < kMaxTouchSlots; ++s) {
      if (slot_[s].active && slot_[s].id == id) return s;
    }
    for (int s = 0; s < kMaxTouchSlots; ++s) {
      if (!slot_[s].active) return s;
    }
    return 0;
  }
  bool endFrame(TouchFrame* out) {
    if (!slots_ && mt_) {
      // A frame that named fingers names every finger still down: the others have lifted.
      if (sawId_) {
        for (int s = 0; s < kMaxTouchSlots; ++s) {
          if (slot_[s].active && !(seen_ & (1u << s))) {
            slot_[s].active = false;
            slot_[s].id = -1;
          }
        }
      }
      seen_ = 0;
      sawId_ = false;
      cur_ = 0;  // the next frame's first tracking id picks the finger again
    }
    report(out);
    return true;
  }
  void report(TouchFrame* out) const {
    TouchFrame f;
    for (int s = 0; s < kMaxTouchSlots && f.fingers < 2; ++s) {
      if (!slot_[s].active) continue;
      f.rawX[f.fingers] = slot_[s].x;
      f.rawY[f.fingers] = slot_[s].y;
      ++f.fingers;
    }
    *out = f;
  }

  bool mt_, slots_;
  bool dropping_ = false, resyncDue_ = false;
  int cur_ = 0;
  uint32_t seen_ = 0;          // slotless: slots named by a tracking id in this frame
  bool sawId_ = false;         // slotless: this frame named any finger
  Slot slot_[kMaxTouchSlots];
};

}  // namespace cindro3
