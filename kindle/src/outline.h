// Raincloud's rule for drawing UI over a background picture ("home outline", RaincloudTheme.cpp's
// composeOutlinedBackground in the AvesO3 Picco repo), for the Kindle's 1-bit buffers.
//
// The UI is drawn on white first. Then the background is laid back in only in the open space around
// it: every UI pixel keeps a round white border at least `outlinePx` wide in every direction
// (diagonals included — Raincloud's octagon was a little thinner there), and anything the UI encloses
// (boxes, the holes of letters) stays white. So the picture shows everywhere except right
// around the UI, which stays crisp and readable over any image. With a plain white background the
// result is simply the UI on white.
//
// Buffers: 1 bit per pixel, rows of `rowBytes`, MSB = leftmost, set bit = white (as panel.h).
// Pure code, unit-tested on a computer (tests/test_outline.cpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace cindro3 {

inline void composeOutlined(uint8_t* ui, const uint8_t* background, int width, int height, int rowBytes,
                            int outlinePx) {
  if (width <= 0 || height <= 0) return;
  const size_t n = static_cast<size_t>(width) * static_cast<size_t>(height);
  const auto at = [&](int x, int y) { return static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x); };
  const auto isWhite = [rowBytes](const uint8_t* buf, int x, int y) {
    return (buf[static_cast<size_t>(y) * static_cast<size_t>(rowBytes) + static_cast<size_t>(x / 8)] >> (7 - x % 8)) & 1;
  };

  // The halo: every pixel within `outlinePx` of a black UI pixel (a round brush, so the border is the
  // same width all the way round). Only ink pixels at an edge need to stamp it.
  std::vector<uint8_t> ink(n, 0), halo(n, 0);
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x) ink[at(x, y)] = !isWhite(ui, x, y);
  std::vector<std::pair<int, int>> brush;
  const int R = outlinePx < 0 ? 0 : outlinePx;
  for (int dy = -R; dy <= R; ++dy)
    for (int dx = -R; dx <= R; ++dx)
      if (dx * dx + dy * dy <= R * R + R) brush.emplace_back(dx, dy);  // +R rounds the disc out to >= R
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      if (!ink[at(x, y)]) continue;
      halo[at(x, y)] = 1;
      const bool edge = x == 0 || y == 0 || x == width - 1 || y == height - 1 || !ink[at(x - 1, y)] ||
                        !ink[at(x + 1, y)] || !ink[at(x, y - 1)] || !ink[at(x, y + 1)];
      if (!edge) continue;
      for (const auto& b : brush) {
        const int nx = x + b.first, ny = y + b.second;
        if (nx >= 0 && ny >= 0 && nx < width && ny < height) halo[at(nx, ny)] = 1;
      }
    }
  }

  // The open space: everything reachable from the screen's edges without crossing the halo.
  std::vector<uint8_t> open(n, 0);
  std::vector<size_t> todo;
  const auto seed = [&](int x, int y) {
    const size_t i = at(x, y);
    if (!halo[i] && !open[i]) {
      open[i] = 1;
      todo.push_back(i);
    }
  };
  for (int x = 0; x < width; ++x) {
    seed(x, 0);
    seed(x, height - 1);
  }
  for (int y = 0; y < height; ++y) {
    seed(0, y);
    seed(width - 1, y);
  }
  while (!todo.empty()) {
    const size_t i = todo.back();
    todo.pop_back();
    const int x = static_cast<int>(i % static_cast<size_t>(width)), y = static_cast<int>(i / static_cast<size_t>(width));
    if (x > 0) seed(x - 1, y);
    if (x + 1 < width) seed(x + 1, y);
    if (y > 0) seed(x, y - 1);
    if (y + 1 < height) seed(x, y + 1);
  }

  // Open space shows the background; the UI, its outline and what it encloses keep the UI's pixels.
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      if (!open[at(x, y)]) continue;
      uint8_t& byte = ui[static_cast<size_t>(y) * static_cast<size_t>(rowBytes) + static_cast<size_t>(x / 8)];
      const uint8_t bit = static_cast<uint8_t>(0x80 >> (x % 8));
      if (isWhite(background, x, y)) byte = static_cast<uint8_t>(byte | bit);
      else byte = static_cast<uint8_t>(byte & ~bit);
    }
  }
}

}  // namespace cindro3
