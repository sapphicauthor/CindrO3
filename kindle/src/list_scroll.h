// Where a swipe takes a scrolling list (the AO3 Library).
//
// The list is one long strip of rows, each as tall as it needs, seen through a window (`view`) that is
// filled to its last pixel: the row at the bottom may be cut off. A swipe, long or short, moves it four
// rows, with a whole row at the top. It never moves so far that a row is skipped: the one cut off at the
// bottom is the furthest that can come to the top, so where fewer than four fit whole it moves by those.
// The list loops: from its end a swipe on goes back to the start, and from its start a swipe back goes to
// the end.
//
// Every size is in the screen's own pixels and comes from the caller, so it works the same on any
// Kindle. Pure arithmetic (no drawing), unit-tested in tests/test_list_scroll.cpp.
#pragma once

#include <algorithm>
#include <cstddef>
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

// How many rows a swipe moves the list.
constexpr size_t kRowsPerSwipe = 4;

// Where the list is after a swipe up (`on`: further down the list) or down (back towards its start).
inline int scrollAfterSwipe(const std::vector<int>& tops, int view, int at, bool on) {
  const int end = scrollEnd(tops, view);
  at = scrollClamp(tops, view, at);
  if (end == 0) return at;
  const size_t top = rowAt(tops, at);
  if (on) {
    if (at >= end) return 0;  // past the end: the start again
    size_t cut = top;         // the first row that isn't whole in the window
    while (cut + 2 < tops.size() && tops[cut + 1] <= at + view) ++cut;
    if (tops[cut] <= at) return std::min(at + view, end);  // a row taller than the window: scroll through it
    return std::min(tops[std::min(top + kRowsPerSwipe, cut)], end);
  }
  if (at <= 0) return end;  // before the start: the end
  const size_t first = tops[top] < at ? top + 1 : top;  // all above this row has yet to be shown whole
  const int limit = std::max(0, tops[first] - view);
  for (size_t i = first > kRowsPerSwipe ? first - kRowsPerSwipe : 0; i < first; ++i)
    if (tops[i] >= limit && tops[i] < at) return tops[i];
  return limit;
}

}  // namespace cindro3
