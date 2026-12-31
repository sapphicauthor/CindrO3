// The simulator's layout check (never in the Kindle build): notes every line of text and every touch
// target a screen draws, then says what doesn't fit. It's how the screens are checked at the size of
// every Kindle CindrO3 is for, since only one of them is here to look at (tests/check_models.py).
// The notes also let a test script press a button by its words ("press Settings"), so a script works
// on any screen size and survives a button moving.
#pragma once

#include <FreeInkUIDisplayTarget.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace cindro3 {

// The app's drawing target, noting the text that is still visible (text a later box covers is forgotten,
// as it's gone from the screen).
class CheckedTarget : public freeink::ui::DisplayTarget {
 public:
  using freeink::ui::DisplayTarget::DisplayTarget;

  struct Line {
    std::string text;   // as drawn ("..." and all)
    std::string whole;  // the text it's part of
    freeink::ui::Rect rect;
    int drawn;   // which text() call drew it: lines of one call can't overlap each other
    int height;  // the line's own height, before anything covered or clipped part of it
  };
  const std::vector<Line>& lines() const { return lines_; }
  // Text that couldn't be drawn at all, because its box had no width or height left.
  const std::vector<std::string>& lost() const { return lost_; }
  void forget() {
    lines_.clear();
    lost_.clear();
  }

  void text(const freeink::ui::Rect rect, const char* text, const freeink::ui::TextStyle style) override {
    freeink::ui::DisplayTarget::text(rect, text, style);
    if (!text || !text[0]) return;
    if (rect.empty()) lost_.push_back(text);
    ++drawn_;
    const freeink::ui::Rect clip = clipRect();
    freeink::ui::layoutText(*this, rect, text, style, [&](const char* line, const freeink::ui::Rect r) {
      const int top = std::max<int>(r.y, clip.y), bottom = std::min<int>(r.bottom(), clip.y + clip.height);
      if (bottom > top && line[0])
        lines_.push_back({line, text, {r.x, static_cast<int16_t>(top), r.width, static_cast<int16_t>(bottom - top)}, drawn_, r.height});
    });
  }

  void fill(const freeink::ui::Rect rect, const freeink::ui::Paint paint, const uint8_t radius = 0,
            const uint8_t corners = freeink::ui::CornersAll) override {
    freeink::ui::DisplayTarget::fill(rect, paint, radius, corners);
    if (paint.kind != freeink::ui::PaintKind::Solid && paint.kind != freeink::ui::PaintKind::Dither) return;
    if (rect.x <= 0 && rect.y <= 0 && rect.right() >= logicalWidth() && rect.bottom() >= logicalHeight()) return forget();
    for (size_t i = lines_.size(); i-- > 0;) {
      freeink::ui::Rect& r = lines_[i].rect;
      int left = r.x, top = r.y, right = r.right(), bottom = r.bottom();
      if (rect.x >= right || rect.right() <= left || rect.y >= bottom || rect.bottom() <= top) continue;
      if (rect.x <= left && rect.right() >= right) {  // covered from side to side: what's left is above or below
        if (rect.y <= top) top = rect.bottom();
        if (rect.bottom() >= bottom) bottom = rect.y;
      } else if (rect.y <= top && rect.bottom() >= bottom) {  // ...or from top to bottom
        if (rect.x <= left) left = rect.right();
        if (rect.right() >= right) right = rect.x;
      } else {  // a corner or the middle is gone: nobody reads the rest
        bottom = top;
      }
      if (bottom <= top || right <= left) {
        lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i));
      } else {
        r = {static_cast<int16_t>(left), static_cast<int16_t>(top), static_cast<int16_t>(right - left),
             static_cast<int16_t>(bottom - top)};
      }
    }
  }

  // The middle of the text a script names: the whole text if there is one, else one starting with it.
  bool find(const std::string& label, int* x, int* y) const {
    for (int pass = 0; pass < 2; ++pass) {
      for (size_t i = lines_.size(); i-- > 0;) {  // the last drawn is on top
        const Line& l = lines_[i];
        if (pass == 0 ? l.whole != label : l.whole.compare(0, label.size(), label) != 0) continue;
        *x = l.rect.x + l.rect.width / 2;
        *y = l.rect.y + l.rect.height / 2;
        return true;
      }
    }
    return false;
  }

 private:
  std::vector<Line> lines_;
  std::vector<std::string> lost_;
  int drawn_ = 0;
};

// Prints what doesn't fit on the frame just drawn, one "  layout: ..." line each.
// `scrolls`: a scrolling list, whose items at the edges may be only partly there.
template <typename Interactions>
void checkLayout(const CheckedTarget& t, const Interactions* touch, const char* screen, bool scrolls = false) {
  using freeink::ui::Rect;
  const int W = t.logicalWidth(), H = t.logicalHeight();
  const auto say = [&](const char* what, const std::string& text, const Rect& r) {
    std::printf("  layout: %s: %s: \"%s\" at %d,%d %dx%d\n", screen, what, text.c_str(), r.x, r.y, r.width, r.height);
  };
  for (const std::string& s : t.lost()) say("no room", s, {});
  const auto& lines = t.lines();
  for (size_t i = 0; i < lines.size(); ++i) {
    const auto& a = lines[i];
    if (a.rect.x < 0 || a.rect.y < 0 || a.rect.right() > W || a.rect.bottom() > H) say("off the screen", a.text, a.rect);
    if (a.text.size() >= 3 && a.text.compare(a.text.size() - 3, 3, "\xE2\x80\xA6") == 0 && a.text != a.whole)
      say("cut", a.whole, a.rect);
    for (size_t j = 0; j < i; ++j) {
      const auto& b = lines[j];
      if (a.drawn == b.drawn) continue;
      const int w = std::min(a.rect.right(), b.rect.right()) - std::max(a.rect.x, b.rect.x);
      const int h = std::min(a.rect.bottom(), b.rect.bottom()) - std::max(a.rect.y, b.rect.y);
      if (w > 2 && h * 4 > std::min(a.height, b.height)) say("overlaps", a.text + "\" and \"" + b.text, a.rect);
    }
  }
  if (!touch) return;
  const auto* hits = touch->publishedData();
  const size_t count = touch->publishedCount();
  const auto inside = [](const Rect& a, const Rect& b) {  // a in b
    return a.x >= b.x && a.y >= b.y && a.right() <= b.right() && a.bottom() <= b.bottom();
  };
  for (size_t i = 0; i < count; ++i) {
    const Rect& r = hits[i].rect;
    if (r.empty()) continue;
    const std::string name = "action " + std::to_string(hits[i].action) + "/" + std::to_string(hits[i].value);
    if (r.x < 0 || r.y < 0 || r.right() > W || r.bottom() > H) say("target off the screen", name, r);
    if (!scrolls && (r.width < P(28) || r.height < P(28))) say("target too small", name, r);
    // The words on a button belong inside it. (A lone "+" sits in the middle of its line, so the line's
    // height says nothing about it.)
    for (const auto& l : lines) {
      const int cx = l.rect.x + l.rect.width / 2, cy = l.rect.y + l.rect.height / 2;
      if (r.contains(static_cast<int16_t>(cx), static_cast<int16_t>(cy)) && !inside(l.rect, r) &&
          ((l.rect.height > r.height && l.text.size() > 1) || l.rect.x < r.x || l.rect.right() > r.right()))
        say("sticks out of its button", l.text, l.rect);
    }
    for (size_t j = 0; j < i; ++j) {  // targets may sit inside others (a tag on a card), not across them
      const Rect& q = hits[j].rect;
      if (hits[i].action == hits[j].action) continue;  // (Home's covers overlap on purpose)
      const int w = std::min(r.right(), q.right()) - std::max(r.x, q.x), h = std::min(r.bottom(), q.bottom()) - std::max(r.y, q.y);
      if (w > P(4) && h > P(4) && !inside(r, q) && !inside(q, r))
        say("targets overlap", name + " and " + std::to_string(hits[j].action) + "/" + std::to_string(hits[j].value), r);
    }
  }
}

}  // namespace cindro3
