// Reading orientation (the reader menu's More > Orientation): how a rotated, "logical" picture maps
// onto the Kindle's portrait panel, and touches back. The same transforms as FreeInkUI's
// DisplayTarget::plot (which match CrossPoint's GfxRenderer::rotateCoordinates), so the book page
// (drawn by the book engine into its own buffer) and the UI drawn through the DisplayTarget agree.
//
// Our orientations: 0 portrait (upright), 1 landscape (turned clockwise), 2 upside down,
// 3 landscape turned the other way. FreeInkUI names them for landscape-native panels, so on the
// Kindle's portrait panel its "LandscapeCounterClockwise" is upright.
#pragma once

#include <FreeInkUICore.h>

#include <cstdint>
#include <cstring>

namespace cindro3 {

inline freeink::ui::Orientation uiOrientation(int ours) {
  switch (ours) {
    case 1: return freeink::ui::Orientation::Portrait;            // 90° clockwise
    case 2: return freeink::ui::Orientation::LandscapeClockwise;  // 180°
    case 3: return freeink::ui::Orientation::PortraitInverted;    // 90° counter-clockwise
    default: return freeink::ui::Orientation::LandscapeCounterClockwise;  // the panel as it is
  }
}

inline bool turnedSideways(int ours) { return ours == 1 || ours == 3; }

// A logical pixel -> the panel's pixel (pw x ph is the panel's own size).
inline void logicalToPanel(int ours, int pw, int ph, int x, int y, int& px, int& py) {
  switch (ours) {
    case 1: px = y; py = ph - 1 - x; break;
    case 2: px = pw - 1 - x; py = ph - 1 - y; break;
    case 3: px = pw - 1 - y; py = x; break;
    default: px = x; py = y; break;
  }
}

// A touch on the panel -> the logical picture (the inverse of logicalToPanel).
inline void panelToLogical(int ours, int pw, int ph, int px, int py, int& x, int& y) {
  switch (ours) {
    case 1: x = ph - 1 - py; y = px; break;
    case 2: x = pw - 1 - px; y = ph - 1 - py; break;
    case 3: x = py; y = pw - 1 - px; break;
    default: x = px; y = py; break;
  }
}

// Copies a 1-bit logical picture (lw x lh) onto the panel's buffer (pw x ph), turned.
inline void blitRotated(int ours, const uint8_t* src, int lw, int lh, uint8_t* dst, int pw, int ph) {
  const int srb = (lw + 7) / 8, drb = (pw + 7) / 8;
  if (ours == 0) {
    std::memcpy(dst, src, static_cast<size_t>(drb) * ph);
    return;
  }
  for (int y = 0; y < lh; ++y) {
    const uint8_t* row = src + static_cast<size_t>(y) * srb;
    for (int x = 0; x < lw; ++x) {
      int px, py;
      logicalToPanel(ours, pw, ph, x, y, px, py);
      uint8_t& byte = dst[static_cast<size_t>(py) * drb + px / 8];
      const uint8_t bit = static_cast<uint8_t>(0x80 >> (px % 8));
      if (row[x / 8] & (0x80 >> (x % 8))) byte = static_cast<uint8_t>(byte | bit);
      else byte = static_cast<uint8_t>(byte & ~bit);
    }
  }
}

}  // namespace cindro3
