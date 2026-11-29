// Responsive sizing: every size is given in design pixels (AvesO3's reference screen: 480x800 at
// 235 dpi) and scaled by the screen's real dpi, so it keeps the same physical size on any Kindle —
// a 167 dpi Kindle (2019) or a 300 dpi Paperwhite, Oasis or Scribe. Widths and heights come from the
// actual screen, so bigger screens simply get more room (the same idea as P() in the plugin).
#pragma once

#include <cmath>
#include <cstdint>

namespace cindro3 {

class Scale {
 public:
  static constexpr double kDesignDpi = 235.0;

  explicit Scale(int dpi) : factor_((dpi > 0 ? dpi : 300) / kDesignDpi) {}

  // design pixels -> this screen's pixels.
  int16_t P(double designPx) const { return static_cast<int16_t>(std::lround(designPx * factor_)); }
  // The same, but never thinner than one pixel (lines, borders).
  int16_t line(double designPx) const {
    const int16_t v = P(designPx);
    return v < 1 ? 1 : v;
  }
  double factor() const { return factor_; }

 private:
  double factor_;
};

// The scale of this run's screen, set once at start-up (main.cpp), and a short P() for layout code.
inline Scale& screenScale() {
  static Scale scale(300);
  return scale;
}
inline int16_t P(double designPx) { return screenScale().P(designPx); }

// The interface fonts' line heights in this screen's pixels, set whenever the fonts change
// (main.cpp's kindleTheme()). Layout that holds text (tiles, rows, buttons) grows with them, so a
// font with tall letters, or the doubled text size, always fits.
struct TextLines {
  int16_t small = 0, body = 0, title = 0;
};
inline TextLines& textLines() {
  static TextLines lines;
  return lines;
}
// At least `designPx` (scaled), and at least `line` plus `padDesign` (scaled).
inline int16_t fitText(double designPx, int16_t line, double padDesign) {
  const int16_t a = P(designPx), b = static_cast<int16_t>(line + P(padDesign));
  return a > b ? a : b;
}

}  // namespace cindro3
