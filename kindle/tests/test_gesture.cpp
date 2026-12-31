// Tests the touch gesture rules (FreeInk's thresholds, scaled to 300 dpi).
#include "gesture.h"

#include <cstdio>

static int failures = 0;
#define CHECK(cond)                                         \
  do {                                                      \
    if (!(cond)) {                                          \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond);   \
      ++failures;                                           \
    }                                                       \
  } while (0)

int main() {
  const auto t = cindro3::GestureThresholds::forDpi(300);
  CHECK(t.tapSlopPx == 75);     // 59 design px (looser than FreeInk's 28: Kindle fingertips drift)
  CHECK(t.swipeMinPx == 77);    // 60 design px
  CHECK(t.pinchStepPx == 102);  // 80 design px

  {  // A quick tap
    cindro3::GestureClassifier g(t);
    g.down(0, 100, 200);
    auto s = g.poll(10);
    CHECK(s.touchPressed && !s.touchReleased);
    g.move(105, 203);
    g.up(90);
    s = g.poll(95);
    CHECK(s.touchReleased && !s.longPress && s.touchX == 100 && s.touchY == 200);
  }
  {  // Held still for 500 ms: a long press, reported once while the finger is still down
    cindro3::GestureClassifier g(t);
    g.down(0, 300, 300);
    g.poll(100);
    auto s = g.poll(520);
    CHECK(s.longPress && s.touchReleased);
    s = g.poll(600);
    CHECK(!s.longPress && !s.touchReleased);
    g.up(700);
    s = g.poll(710);
    CHECK(!s.touchReleased);  // lifting after a long press is not also a tap
  }
  {  // Swipes
    cindro3::GestureClassifier g(t);
    g.down(0, 600, 800);
    g.move(400, 810);
    g.up(200);
    auto s = g.poll(210);
    CHECK(s.swipeLeft && !s.touchReleased);
    g.down(1000, 600, 800);
    g.move(600, 1100);
    g.up(1200);
    s = g.poll(1210);
    CHECK(s.prev);  // swipe down = previous page
  }
  {  // Like FreeInk, anything short of a swipe still counts as a tap (release slop = swipe min - 1)
    cindro3::GestureClassifier g(t);
    g.down(0, 100, 100);
    g.move(165, 100);
    g.up(100);
    auto s = g.poll(110);
    CHECK(s.touchReleased && !s.swipeRight);
  }
  {  // Too slow for a swipe
    cindro3::GestureClassifier g(t);
    g.down(0, 600, 800);
    g.poll(100);
    g.move(300, 800);
    g.up(900);
    auto s = g.poll(910);
    CHECK(!s.swipeLeft);
  }
  {  // Scrolling: how far a finger went up or down, quick or slow, told once
    cindro3::GestureClassifier g(t);
    g.down(0, 600, 1200);
    g.poll(10);
    g.move(610, 800);
    g.poll(100);
    CHECK(g.dragY() == 0);  // not while it's still down
    g.up(200);
    auto s = g.poll(210);
    CHECK(s.next && g.dragY() == -400 && g.dragStartY() == 1200);
    g.poll(220);
    CHECK(g.dragY() == 0);
    g.down(1000, 600, 500);  // too slow for a swipe, but it still scrolls
    g.move(600, 900);
    g.up(2500);
    s = g.poll(2510);
    CHECK(!s.prev && !s.touchReleased && g.dragY() == 400 && g.dragStartY() == 500);
    g.down(3000, 600, 500);  // sideways, or hardly at all: no scrolling
    g.move(900, 600);
    g.up(3100);
    g.poll(3110);
    CHECK(g.dragY() == 0);
    g.down(4000, 600, 500);
    g.move(600, 540);
    g.up(4100);
    s = g.poll(4110);
    CHECK(s.touchReleased && g.dragY() == 0);
    g.down(5000, 600, 500);  // a long press, then a slide: the long press was all it meant
    g.poll(5600);
    g.move(600, 900);
    g.up(5900);
    g.poll(5910);
    CHECK(g.dragY() == 0);
  }
  {  // A held finger that drifts ~5 mm (60 px at 300 dpi) is still a long press on the Kindle
    cindro3::GestureClassifier g(t);
    g.down(0, 500, 500);
    g.poll(10);
    g.move(545, 535);
    auto s = g.poll(520);
    CHECK(s.longPress);
  }
  {  // Pinch/spread: separation change maps to signed font-size steps
    cindro3::GestureClassifier g(t);
    CHECK(!g.pinchActive());
    g.pinchBegin(400);
    CHECK(g.pinchActive() && g.pinchSteps() == 0);
    g.pinchUpdate(400 + t.pinchStepPx * 2);  // spread two steps
    CHECK(g.pinchSteps() == 2);
    g.pinchUpdate(400 - t.pinchStepPx);  // pinch below the start
    CHECK(g.pinchSteps() == -1);
    g.pinchEnd();
    CHECK(!g.pinchActive());
    CHECK(g.takePinchEnded() && !g.takePinchEnded());  // reported exactly once
  }
  {  // A second finger cancels a one-finger gesture: no tap or swipe is emitted
    cindro3::GestureClassifier g(t);
    g.down(0, 100, 100);
    g.pinchBegin(500);  // the second finger lands
    g.pinchEnd();
    g.up(50);
    auto s = g.poll(60);
    CHECK(!s.touchPressed && !s.touchReleased && !s.swipeLeft && !s.swipeRight);
  }
  if (failures == 0) std::printf("gesture: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
