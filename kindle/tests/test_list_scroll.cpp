// Tests where swipes take the AO3 Library's scrolling list (src/list_scroll.h).
#include "list_scroll.h"

#include <cstdio>
#include <set>

using cindro3::rowAt;
using cindro3::scrollAfterSwipe;
using cindro3::scrollClamp;
using cindro3::scrollEnd;

static int failures = 0;
#define CHECK(x) \
  do { \
    if (!(x)) { \
      ++failures; \
      std::printf("FAIL line %d: %s\n", __LINE__, #x); \
    } \
  } while (0)

static std::vector<int> strip(const std::vector<int>& heights) {
  std::vector<int> tops{0};
  for (int h : heights) tops.push_back(tops.back() + h);
  return tops;
}

int main() {
  const int view = 1500;
  const std::vector<int> t = strip(std::vector<int>(12, 324));  // 3888 tall: four rows and most of a fifth fit
  CHECK(scrollEnd(t, view) == 2388);
  // A long swipe: the row cut off at the bottom (the fifth) comes to the top, no further.
  CHECK(scrollAfterSwipe(t, view, 0, 1200) == 4 * 324);
  CHECK(scrollAfterSwipe(t, view, 0, 5000) == 4 * 324);
  // A short swipe: one row; a middling one: in proportion.
  CHECK(scrollAfterSwipe(t, view, 0, 80) == 324);
  CHECK(scrollAfterSwipe(t, view, 0, 330) == 2 * 324);
  // Near the end it stops against it, and the next swipe goes back to the start.
  CHECK(scrollAfterSwipe(t, view, 4 * 324, 1200) == 2388);
  CHECK(scrollAfterSwipe(t, view, 2388, 80) == 0);
  // And the other way round.
  CHECK(scrollAfterSwipe(t, view, 0, -80) == 2388);
  CHECK(scrollAfterSwipe(t, view, 2 * 324, -5000) == 0);
  CHECK(scrollAfterSwipe(t, view, 2388, -80) == 7 * 324);  // the cut-off top row, whole
  // Everything fits, or there's nothing: it never moves.
  CHECK(scrollAfterSwipe(strip({300, 300}), view, 0, 900) == 0 && scrollAfterSwipe(strip({300, 300}), view, 0, -900) == 0);
  CHECK(scrollAfterSwipe({0}, view, 0, 900) == 0 && scrollAfterSwipe({}, view, 5, 900) == 0);
  // Out of range (fewer books than before): brought back in.
  CHECK(scrollClamp(t, view, 99999) == 2388 && scrollClamp(t, view, -5) == 0 && scrollClamp({0}, view, 700) == 0);
  CHECK(rowAt(t, 0) == 0 && rowAt(t, 323) == 0 && rowAt(t, 324) == 1 && rowAt(t, 3887) == 11);

  // Any library on any screen: going through it either way, with swipes of any length, shows every row
  // whole, always moves, ends at the end, and then loops.
  unsigned seed = 11;
  const auto random = [&](int n) { return static_cast<int>(((seed = seed * 1103515245u + 12345u) >> 16) % static_cast<unsigned>(n)); };
  for (int round = 0; round < 2000; ++round) {
    const int v = 500 + random(2000);  // from a 600 x 800 Kindle to a Scribe
    std::vector<int> heights;
    for (int i = 0, n = 1 + random(60); i < n; ++i) heights.push_back(90 + random(400));
    const std::vector<int> tops = strip(heights);
    const int end = scrollEnd(tops, v);
    if (end == 0) continue;
    for (const int way : {1, -1}) {
      int at = way > 0 ? 0 : end, steps = 0;
      const int stop = end - at;
      std::set<size_t> seen;
      for (;; ++steps) {
        for (size_t i = 0; i + 1 < tops.size(); ++i)
          if (tops[i] >= at && tops[i + 1] <= at + v) seen.insert(i);
        if (at == stop || steps > 200) break;
        const int next = scrollAfterSwipe(tops, v, at, way * (60 + random(1500)));
        CHECK((next - at) * way > 0 && next >= 0 && next <= end);
        at = next;
      }
      CHECK(at == stop && seen.size() + 1 == tops.size());
      CHECK(scrollAfterSwipe(tops, v, at, way * 300) == end - stop);
    }
  }
  if (failures) return std::printf("%d failure(s)\n", failures), 1;
  std::printf("list scroll: every fic comes by whole on any screen, either way, and the list loops\n");
  return 0;
}
