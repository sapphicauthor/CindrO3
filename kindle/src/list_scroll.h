// Where a swipe takes a scrolling list (the AO3 Library).
//
// The list is one long strip of rows, each as tall as it needs, seen through a window (`view`) that is
// filled to its last pixel: the row at the bottom may be cut off. A swipe moves the strip in proportion
// to how far the finger went, then settles with a whole row at the top. It never moves so far that a row
// is skipped: the one cut off at the bottom is the furthest that can come to the top. The list loops:
// from its end a swipe on goes back to the start, and from its start a swipe back goes to the end.
//
// Every size is in the screen's own pixels and comes from the caller, so it works the same on any
// Kindle. Pure arithmetic (no drawing), unit-tested in tests/test_list_scroll.cpp.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <vector>

namespace cindro3 {

// `tops` holds where each row starts, then the strip's whole height (one more entry than rows).

// The furthest the strip can move: its last row against the bottom of the window.
inline int scrollEnd(const std::vector<int>& tops, int view) { return tops.empty() ? 0 : std::max(0, tops.back() - view); }

inline int scrollClamp(const std::vector<int>& tops, int view, int at) {
  return std::max(0, std::min(at, scrollEnd(tops, view)));
}

// The row at `at` (the one at the top of the window, whole or cut off).
inline size_t rowAt(const std::vector<int>& tops, int at) {
  size_t row = 0;
  while (row + 2 < tops.size() && tops[row + 1] <= at) ++row;
  return row;
}

// The strip moves twice as far as the finger, so a comfortable swipe (about half the screen) is a
// screenful, and a short one a row or two.
constexpr int kScrollPerSwipe = 2;

// Where the list is after a swipe. `up` is how far the finger went up (negative: down).
inline int scrollAfterSwipe(const std::vector<int>& tops, int view, int at, int up) {
  const int end = scrollEnd(tops, view);
  if (end == 0 || up == 0) return scrollClamp(tops, view, at);
  at = scrollClamp(tops, view, at);
  const size_t top = rowAt(tops, at);
  int limit, want;
  if (up > 0) {
    if (at >= end) return 0;  // past the end: the start again
    size_t cut = top;         // the first row that isn't whole in the window
    while (cut + 2 < tops.size() && tops[cut + 1] <= at + view) ++cut;
    limit = tops[cut] > at ? tops[cut] : at + view;  // (a row taller than the window scrolls through it)
    want = std::min(at + up * kScrollPerSwipe, limit);
  } else {
    if (at <= 0) return end;  // before the start: the end
    const int seen = tops[top] < at ? tops[top + 1] : at;  // all above this has yet to be shown whole
    limit = std::max(0, seen - view);
    want = std::max(at + up * kScrollPerSwipe, limit);
  }
  // Settle on the nearest row that starts between here and the limit.
  int best = want;
  bool found = false;
  for (size_t i = 0; i + 1 < tops.size(); ++i) {
    const bool inReach = up > 0 ? tops[i] > at && tops[i] <= limit : tops[i] < at && tops[i] >= limit;
    if (inReach && (!found || std::abs(tops[i] - want) < std::abs(best - want))) {
      best = tops[i];
      found = true;
    }
  }
  return std::max(0, std::min(best, end));
}

}  // namespace cindro3
