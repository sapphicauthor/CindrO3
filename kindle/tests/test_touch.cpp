// Tests the touch decoder (src/touch_decoder.h) with the event shapes each kind of Kindle panel
// sends: multi-touch protocol B (Paperwhite 6 and most others), multi-touch without slots (the
// Kindle 2019's "snow" panel, which never reports a lift by tracking id), and single touch. These run
// on a computer: they are the only check the non-Paperwhite-6 panels get before reaching a device.
#include "touch_decoder.h"

#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond)                                       \
  do {                                                    \
    if (!(cond)) {                                        \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond); \
      ++failures;                                         \
    }                                                     \
  } while (0)

using cindro3::TouchDecoder;
using cindro3::TouchFrame;
using D = TouchDecoder;

struct Ev {
  uint16_t type, code;
  int32_t value;
};

// Feeds events and returns every frame they produce.
static std::vector<TouchFrame> run(TouchDecoder& d, const std::vector<Ev>& events) {
  std::vector<TouchFrame> frames;
  for (const Ev& e : events) {
    TouchFrame f;
    if (d.feed(e.type, e.code, e.value, &f)) frames.push_back(f);
  }
  return frames;
}

static const Ev kSyn{D::kEvSyn, D::kSynReport, 0};

int main() {
  {  // Protocol B: one finger down, moves, lifts (tracking id -1).
    TouchDecoder d(true, true);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtSlot, 0}, {D::kEvAbs, D::kAbsMtTrackingId, 41},
                     {D::kEvAbs, D::kAbsMtPositionX, 100}, {D::kEvAbs, D::kAbsMtPositionY, 200},
                     {D::kEvKey, D::kBtnTouch, 1}, kSyn,
                     {D::kEvAbs, D::kAbsMtPositionX, 110}, kSyn,
                     {D::kEvAbs, D::kAbsMtTrackingId, -1}, {D::kEvKey, D::kBtnTouch, 0}, kSyn});
    CHECK(f.size() == 3);
    CHECK(f[0].fingers == 1 && f[0].rawX[0] == 100 && f[0].rawY[0] == 200);
    CHECK(f[1].fingers == 1 && f[1].rawX[0] == 110 && f[1].rawY[0] == 200);
    CHECK(f[2].fingers == 0);
  }
  {  // Protocol B: a second finger (slot 1) for a pinch, then both lift one by one.
    TouchDecoder d(true, true);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 7}, {D::kEvAbs, D::kAbsMtPositionX, 10},
                     {D::kEvAbs, D::kAbsMtPositionY, 20}, kSyn,
                     {D::kEvAbs, D::kAbsMtSlot, 1}, {D::kEvAbs, D::kAbsMtTrackingId, 8},
                     {D::kEvAbs, D::kAbsMtPositionX, 300}, {D::kEvAbs, D::kAbsMtPositionY, 400}, kSyn,
                     {D::kEvAbs, D::kAbsMtSlot, 0}, {D::kEvAbs, D::kAbsMtTrackingId, -1}, kSyn,
                     {D::kEvAbs, D::kAbsMtSlot, 1}, {D::kEvAbs, D::kAbsMtTrackingId, -1}, kSyn});
    CHECK(f.size() == 4);
    CHECK(f[0].fingers == 1);
    CHECK(f[1].fingers == 2 && f[1].rawX[0] == 10 && f[1].rawX[1] == 300 && f[1].rawY[1] == 400);
    CHECK(f[2].fingers == 1 && f[2].rawX[0] == 300);  // the finger left is the one in slot 1
    CHECK(f[3].fingers == 0);
  }
  {  // Snow panel (Kindle 2019): no slots, no tracking id -1; only BTN_TOUCH 0 ends the touch.
    TouchDecoder d(true, false);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 0}, {D::kEvAbs, D::kAbsMtPositionX, 50},
                     {D::kEvAbs, D::kAbsMtPositionY, 60}, {D::kEvKey, D::kBtnTouch, 1}, kSyn,
                     {D::kEvAbs, D::kAbsMtTrackingId, 0}, {D::kEvAbs, D::kAbsMtPositionX, 55}, kSyn,
                     {D::kEvKey, D::kBtnTouch, 0}, kSyn});
    CHECK(f.size() == 3);
    CHECK(f[0].fingers == 1 && f[0].rawX[0] == 50);
    CHECK(f[1].fingers == 1 && f[1].rawX[0] == 55);
    CHECK(f[2].fingers == 0);  // the bug this guards against: before 0.32.1 the touch never ended
  }
  {  // Snow panel, two fingers: the tracking id names the finger.
    TouchDecoder d(true, false);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 0}, {D::kEvAbs, D::kAbsMtPositionX, 10},
                     {D::kEvAbs, D::kAbsMtPositionY, 10}, {D::kEvAbs, D::kAbsMtTrackingId, 1},
                     {D::kEvAbs, D::kAbsMtPositionX, 500}, {D::kEvAbs, D::kAbsMtPositionY, 600}, kSyn,
                     {D::kEvKey, D::kBtnTouch, 0}, kSyn});
    CHECK(f.size() == 2);
    CHECK(f[0].fingers == 2 && f[0].rawX[0] == 10 && f[0].rawX[1] == 500 && f[0].rawY[1] == 600);
    CHECK(f[1].fingers == 0);
  }
  {  // A later Kindle 2019 unit with a normal panel but no slot axis: tracking id -1 still lifts.
    TouchDecoder d(true, false);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 0}, {D::kEvAbs, D::kAbsMtPositionX, 5}, kSyn,
                     {D::kEvAbs, D::kAbsMtTrackingId, -1}, kSyn});
    CHECK(f.size() == 2 && f[0].fingers == 1 && f[1].fingers == 0);
  }
  {  // Single-touch panel: ABS_X/ABS_Y, pressed and released by BTN_TOUCH.
    TouchDecoder d(false, false);
    auto f = run(d, {{D::kEvAbs, D::kAbsX, 30}, {D::kEvAbs, D::kAbsY, 40}, {D::kEvKey, D::kBtnTouch, 1}, kSyn,
                     {D::kEvAbs, D::kAbsX, 35}, kSyn, {D::kEvKey, D::kBtnTouch, 0}, kSyn});
    CHECK(f.size() == 3);
    CHECK(f[0].fingers == 1 && f[0].rawX[0] == 30 && f[0].rawY[0] == 40);
    CHECK(f[1].fingers == 1 && f[1].rawX[0] == 35);
    CHECK(f[2].fingers == 0);
  }
  {  // Protocol B: BTN_TOUCH 0 alone also lifts every finger (no finger is left stuck down).
    TouchDecoder d(true, true);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 3}, {D::kEvAbs, D::kAbsMtPositionX, 1}, kSyn,
                     {D::kEvKey, D::kBtnTouch, 0}, kSyn});
    CHECK(f.size() == 2 && f[1].fingers == 0);
  }
  {  // SYN_DROPPED (the kernel's buffer overflowed): no frame and no made-up lift, but a resync.
    TouchDecoder d(true, true);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 3}, {D::kEvAbs, D::kAbsMtPositionX, 1}, kSyn,
                     {D::kEvSyn, D::kSynDropped, 0}, {D::kEvAbs, D::kAbsMtPositionX, 999}, kSyn});
    CHECK(f.size() == 1 && f[0].fingers == 1);  // the dropped stretch makes no frame
    CHECK(d.resyncDue());
    cindro3::TouchState st;                       // the kernel: the finger is still down, it moved
    st.slotsKnown = st.touchKnown = st.touchDown = true;
    st.id[0] = 3;
    st.x[0] = 250;
    st.y[0] = 260;
    TouchFrame r = d.resync(st);
    CHECK(!d.resyncDue());
    CHECK(r.fingers == 1 && r.rawX[0] == 250 && r.rawY[0] == 260);
    f = run(d, {{D::kEvAbs, D::kAbsMtPositionX, 270}, kSyn,      // the drag goes on
                {D::kEvAbs, D::kAbsMtTrackingId, -1}, kSyn});    // and lifts normally
    CHECK(f.size() == 2 && f[0].fingers == 1 && f[0].rawX[0] == 270 && f[1].fingers == 0);
  }
  {  // SYN_DROPPED that swallowed the lift: the kernel says nothing is down, so the finger lifts.
    TouchDecoder d(true, true);
    run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 3}, kSyn, {D::kEvSyn, D::kSynDropped, 0}, kSyn});
    cindro3::TouchState st;
    st.slotsKnown = st.touchKnown = true;  // no tracking ids, BTN_TOUCH up
    CHECK(d.resync(st).fingers == 0);
  }
  {  // SYN_DROPPED with nobody to resync: the next events carry on from the last known state.
    TouchDecoder d(true, true);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 3}, {D::kEvAbs, D::kAbsMtPositionX, 1}, kSyn,
                     {D::kEvSyn, D::kSynDropped, 0}, kSyn, {D::kEvAbs, D::kAbsMtPositionX, 70}, kSyn});
    CHECK(f.size() == 2 && f[1].fingers == 1 && f[1].rawX[0] == 70);
    CHECK(!d.resyncDue());
  }
  {  // No slots, tracking ids that count up (not 0/1): each touch still gets a slot of its own.
    TouchDecoder d(true, false);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 7}, {D::kEvAbs, D::kAbsMtPositionX, 10}, kSyn,
                     {D::kEvAbs, D::kAbsMtTrackingId, 7}, {D::kEvAbs, D::kAbsMtPositionX, 12},
                     {D::kEvAbs, D::kAbsMtTrackingId, 8}, {D::kEvAbs, D::kAbsMtPositionX, 400}, kSyn,
                     {D::kEvKey, D::kBtnTouch, 0}, kSyn,
                     {D::kEvAbs, D::kAbsMtTrackingId, 9}, {D::kEvAbs, D::kAbsMtPositionX, 33}, kSyn});
    CHECK(f.size() == 4);
    CHECK(f[0].fingers == 1 && f[0].rawX[0] == 10);
    CHECK(f[1].fingers == 2 && f[1].rawX[0] == 12 && f[1].rawX[1] == 400);  // two fingers, not one
    CHECK(f[2].fingers == 0);
    CHECK(f[3].fingers == 1 && f[3].rawX[0] == 33);  // a new touch after all were up
  }

  {  // Resync: when the slots are known they decide, whatever BTN_TOUCH says.
    TouchDecoder d(true, true);
    run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 3}, kSyn, {D::kEvSyn, D::kSynDropped, 0}, kSyn});
    cindro3::TouchState st;
    st.slotsKnown = st.touchKnown = true;  // touchDown false (a panel without BTN_TOUCH reads 0)
    st.id[0] = 3;
    st.x[0] = 9;
    CHECK(d.resync(st).fingers == 1);
  }
  {  // Protocol B: a lone finger in slot 2 (some drivers use the contact number as the slot).
    TouchDecoder d(true, true);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtSlot, 2}, {D::kEvAbs, D::kAbsMtTrackingId, 1},
                     {D::kEvAbs, D::kAbsMtPositionX, 77}, {D::kEvAbs, D::kAbsMtPositionY, 88}, kSyn,
                     {D::kEvAbs, D::kAbsMtTrackingId, -1}, kSyn});
    CHECK(f.size() == 2 && f[0].fingers == 1 && f[0].rawX[0] == 77 && f[0].rawY[0] == 88 && f[1].fingers == 0);
  }
  {  // No slots: a frame that names one finger means the other lifted; a plain move keeps both.
    TouchDecoder d(true, false);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 0}, {D::kEvAbs, D::kAbsMtPositionX, 10},
                     {D::kEvAbs, D::kAbsMtTrackingId, 1}, {D::kEvAbs, D::kAbsMtPositionX, 500}, kSyn,
                     {D::kEvAbs, D::kAbsMtPositionX, 20}, kSyn,                       // no ids: both stay
                     {D::kEvAbs, D::kAbsMtTrackingId, 0}, {D::kEvAbs, D::kAbsMtPositionX, 30}, kSyn,
                     {D::kEvKey, D::kBtnTouch, 0}, kSyn});
    CHECK(f.size() == 4);
    CHECK(f[0].fingers == 2);
    CHECK(f[1].fingers == 2 && f[1].rawX[0] == 20);  // positions without an id go to the first finger
    CHECK(f[2].fingers == 1 && f[2].rawX[0] == 30);  // finger 1 wasn't named: it lifted (a palm)
    CHECK(f[3].fingers == 0);
  }

  {  // No slots, a unit that sends -1: with two fingers down, the -1 can't say which one lifted, so
     // the finger the frame still names stays and the other lifts.
    TouchDecoder d(true, false);
    auto f = run(d, {{D::kEvAbs, D::kAbsMtTrackingId, 0}, {D::kEvAbs, D::kAbsMtPositionX, 10},
                     {D::kEvAbs, D::kAbsMtTrackingId, 1}, {D::kEvAbs, D::kAbsMtPositionX, 500}, kSyn,
                     {D::kEvAbs, D::kAbsMtTrackingId, 1}, {D::kEvAbs, D::kAbsMtPositionX, 510},
                     {D::kEvAbs, D::kAbsMtTrackingId, -1}, kSyn});
    CHECK(f.size() == 2 && f[0].fingers == 2);
    CHECK(f[1].fingers == 1 && f[1].rawX[0] == 510);  // finger 1 stays (it moved), finger 0 lifted
  }

  if (failures == 0) std::printf("touch: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
