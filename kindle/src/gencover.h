// Generated covers: grayscale math art for books without a cover picture (the carousel, the AO3
// Library's cards, the home background), and opt-in sleep backgrounds.
//
// Every book always gets the same picture: its seed comes from its title and author (lower case,
// trimmed, so a re-download or a stray space doesn't change it), or its AO3 work id when there is
// one (two fics called "Home" by different people look different). A series shares one style and
// tone, so its parts look like a set; the details change from part to part.
//
// Odd seeds draw a fractal: a Julia set, a piece of the Mandelbrot set's edge, the Burning Ship or a
// Newton fractal. Even seeds draw flow lines, Truchet tiles, moiré rings, Voronoi glass, plasma clouds or
// a starfield with a moon. Pure code (no files), the same on every Kindle.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "covers.h"

namespace cindro3 {

namespace gen_detail {

inline uint32_t fnv(const std::string& s, uint32_t h = 2166136261u) {
  for (unsigned char c : s) h = (h ^ c) * 16777619u;
  return h;
}

inline std::string tidy(const std::string& s) {
  std::string out;
  bool space = true;
  for (unsigned char c : s) {
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      if (!space) out += ' ';
      space = true;
    } else {
      out += static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
      space = false;
    }
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

// A small, fast random number generator (xorshift), fully decided by its seed.
struct Rng {
  uint32_t s;
  explicit Rng(uint32_t seed) : s(seed ? seed : 0x9E3779B9u) {}
  uint32_t next() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
  double unit() { return (next() >> 8) / 16777216.0; }  // 0..1
  double range(double a, double b) { return a + (b - a) * unit(); }
  int pick(int n) { return static_cast<int>(next() % static_cast<uint32_t>(n)); }
};

inline uint8_t clamp8(double v) { return static_cast<uint8_t>(std::max(0.0, std::min(255.0, v))); }

// How long z -> z^2 + c takes to run away from z (a smooth count), or -1 if it hasn't after `most`
// steps. `ship` drops the signs first (the Burning Ship).
inline float escapeTime(float x, float y, float cx, float cy, int most, bool ship) {
  for (int n = 0; n < most; ++n) {
    if (ship) {
      x = std::fabs(x);
      y = std::fabs(y);
    }
    const float xx = x * x, yy = y * y;
    if (xx + yy > 256.0f) return static_cast<float>(n) + 4.0f - std::log2(std::log2(xx + yy));
    y = 2 * x * y + cy;
    x = xx - yy + cx;
  }
  return -1;
}

// Newton's method for z^3 = 1: how long it takes to settle, a little apart for each of the three roots.
inline float newtonTime(float x, float y, int most) {
  for (int n = 0; n < most; ++n) {
    const float xx = x * x, yy = y * y, d = 3 * (xx + yy) * (xx + yy);
    if (d < 1e-9f) return static_cast<float>(most);
    const float nx = (2 * x + (xx - yy) * 3 / d) / 3, ny = (2 * y - 2 * x * y * 3 / d) / 3;
    const float moved = (nx - x) * (nx - x) + (ny - y) * (ny - y);
    x = nx;
    y = ny;
    if (moved < 1e-3f) return static_cast<float>(n) + 2 + std::log10(moved + 1e-9f) * 0.2f + (y > 0.1f ? 1.5f : y < -0.1f ? 3.0f : 0.0f);
  }
  return static_cast<float>(most);
}

}  // namespace gen_detail

constexpr int kGeneratedStyles = 6;    // what an even seed picks from
constexpr int kGeneratedFractals = 4;  // what an odd seed picks from

struct CoverSeed {
  uint32_t style = 0;   // which style and its tones (shared by a series)
  uint32_t detail = 0;  // the details (each book its own)
};

// The seed for a book: `workId` if it has one (AO3), else title + author; `series` (if any) picks the
// style, so a series looks like a set.
inline CoverSeed coverSeed(const std::string& title, const std::string& author, const std::string& workId = "",
                           const std::string& series = "", int part = 0) {
  using namespace gen_detail;
  CoverSeed seed;
  const uint32_t book = !workId.empty() ? fnv("ao3:" + workId) : fnv(tidy(title) + "\n" + tidy(author));
  seed.style = series.empty() ? book : fnv("series:" + tidy(series));
  seed.detail = series.empty() ? book : fnv(std::to_string(part), book);
  return seed;
}

// Draws a w x h generated picture into `out` (gray, 0 = black).
inline void generateCover(const CoverSeed& seed, int w, int h, Cover* out) {
  using namespace gen_detail;
  out->width = static_cast<uint16_t>(std::max(1, w));
  out->height = static_cast<uint16_t>(std::max(1, h));
  out->gray.assign(static_cast<size_t>(out->width) * out->height, 255);
  Rng look(seed.style), rng(seed.detail);
  // Tones: a light and a dark end, so pictures stay soft enough for text and UI over them.
  const double lo = look.range(30, 110), hi = look.range(170, 245);
  const double scale = std::min(w, h);
  uint8_t* g = out->gray.data();
  const auto put = [&](int x, int y, double t) {  // t in 0..1 between dark and light
    g[static_cast<size_t>(y) * w + x] = clamp8(lo + (hi - lo) * t);
  };

  if (seed.style & 1) {  // a fractal
    struct Spot {
      float x, y, size;  // where to look, and how much of it the shorter side shows
    };
    static const Spot kJulia[] = {{-0.4f, 0.6f, 2.4f},   {0.285f, 0.01f, 2.0f}, {-0.7018f, -0.3842f, 2.2f}, {-0.835f, -0.2321f, 2.0f},
                                  {-0.8f, 0.156f, 2.0f}, {-0.54f, 0.54f, 2.4f}, {-0.123f, 0.745f, 2.2f},    {0.0f, 0.8f, 2.2f}};  // (x, y) is c here
    static const Spot kMandelbrot[] = {{-0.16f, 1.0405f, 0.05f},   {-0.1011f, 0.9563f, 0.03f}, {-0.5622f, 0.6428f, 0.05f},
                                       {0.3602f, 0.6413f, 0.02f},  {-1.2561f, 0.3817f, 0.05f}, {0.4245f, 0.2075f, 0.05f},
                                       {-1.4011f, 0.0f, 0.1f},     {-0.6343f, 0.6795f, 0.06f}, {-0.235f, 0.8272f, 0.02f},
                                       {0.375f, 0.67f, 0.08f},     {0.4391f, 0.3743f, 0.05f},  {-1.315f, 0.0735f, 0.03f}};
    static const Spot kShip[] = {{-1.762f, -0.03f, 0.08f}, {-1.625f, -0.015f, 0.06f}, {-1.8615f, -0.0015f, 0.012f}, {-1.941f, -0.001f, 0.012f},
                                {-1.575f, -0.015f, 0.05f}, {-1.7f, -0.012f, 0.05f}};
    const int kind = static_cast<int>(seed.style / 2 % kGeneratedFractals);
    const auto spot = [&](const Spot* list, size_t n) { return list[rng.next() % n]; };
    const int most = kind == 0 ? 64 : kind == 3 ? 24 : 80;
    Spot at = kind == 0   ? spot(kJulia, sizeof(kJulia) / sizeof(Spot))
              : kind == 1 ? spot(kMandelbrot, sizeof(kMandelbrot) / sizeof(Spot))
              : kind == 2 ? spot(kShip, sizeof(kShip) / sizeof(Spot))
                          : Spot{0, 0, static_cast<float>(rng.range(1.2, 3.2))};
    const float size = at.size * static_cast<float>(rng.range(0.7, 1.15));
    const float turn = kind == 2 ? 0.0f : static_cast<float>(rng.range(0, 6.283));  // (ships stay upright)
    const float ux = std::cos(turn) * size / static_cast<float>(scale), uy = std::sin(turn) * size / static_cast<float>(scale);
    const float ox = kind == 3 ? static_cast<float>(rng.range(-0.8, 0.8)) : 0, oy = kind == 3 ? static_cast<float>(rng.range(-0.8, 0.8)) : 0;
    const float jx = static_cast<float>(rng.range(-0.004, 0.004)), jy = static_cast<float>(rng.range(-0.004, 0.004));
    const auto value = [&](int x, int y) {
      const float dx = static_cast<float>(x) - w * 0.5f, dy = static_cast<float>(y) - h * 0.5f;
      const float px = dx * ux - dy * uy, py = dx * uy + dy * ux;
      if (kind == 0) return escapeTime(px, py, at.x + jx, at.y + jy, most, false);
      if (kind == 3) return newtonTime(px + ox, py + oy, most);
      return escapeTime(0, 0, at.x + px, at.y + py, most, kind == 2);
    };
    // A fractal is slow to work out, so a big picture is worked out on a coarser grid (every `step`
    // pixels) and smoothed up to size: a full screen then takes a Kindle about as long as a cover.
    int step = 1;
    while (static_cast<long>(w / step) * (h / step) > 120000) ++step;
    const int gw = w / step + 2, gh = h / step + 2;
    std::vector<float> grid(static_cast<size_t>(gw) * gh), sample;
    for (int y = 0; y < gh; ++y)
      for (int x = 0; x < gw; ++x) grid[static_cast<size_t>(y) * gw + x] = value(x * step, y * step);
    // The tones are shared out evenly, going by a sample of the picture, so every fractal has soft greys
    // from light to dark however deep it goes. What never runs away is the darkest.
    for (size_t k = 0; k < grid.size(); k += 1 + grid.size() / 4000)
      if (grid[k] >= 0) sample.push_back(grid[k]);
    std::sort(sample.begin(), sample.end());
    for (float& v : grid) {
      const auto rank = std::lower_bound(sample.begin(), sample.end(), v) - sample.begin();
      v = v < 0 || sample.empty() ? 0.0f : 1.0f - static_cast<float>(rank) / static_cast<float>(sample.size());
    }
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const float* at4 = &grid[static_cast<size_t>(y / step) * gw + x / step];
        const float fx = static_cast<float>(x % step) / step, fy = static_cast<float>(y % step) / step;
        const float upper = at4[0] + (at4[1] - at4[0]) * fx, lower = at4[gw] + (at4[gw + 1] - at4[gw]) * fx;
        put(x, y, upper + (lower - upper) * fy);
      }
    return;
  }
  const int style = static_cast<int>(seed.style / 2 % kGeneratedStyles);
  if (style == 0) {  // flow lines: wavy streams across a soft field
    const double f1 = rng.range(1.5, 4.0) / scale, f2 = rng.range(1.5, 4.0) / scale, ph = rng.range(0, 6.28);
    const double band = rng.range(10, 24);
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const double v = y + 0.16 * scale * std::sin(x * f1 * 6.28 + ph) + 0.08 * scale * std::sin(y * f2 * 6.28 + x * f1 * 3.1);
        const double stripe = std::fabs(std::fmod(v / band, 1.0) - 0.5) * 2;  // 0 at a line, 1 between
        put(x, y, stripe > 0.18 ? 0.55 + 0.45 * stripe : 0.0);
      }
  } else if (style == 1) {  // Truchet tiles: quarter circles in random turns
    const int cell = std::max(8, static_cast<int>(scale / rng.range(6, 12)));
    const int cols = w / cell + 2;
    std::vector<uint8_t> turn(static_cast<size_t>(cols) * (h / cell + 2));
    for (auto& t : turn) t = static_cast<uint8_t>(rng.next() & 1);
    const double thick = cell * rng.range(0.08, 0.16);
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const int cx = x / cell, cy = y / cell;
        double lx = (x % cell), ly = (y % cell);
        if (turn[static_cast<size_t>(cy) * cols + cx]) lx = cell - 1 - lx;
        const double r = cell / 2.0;
        const double d1 = std::fabs(std::hypot(lx, ly) - r), d2 = std::fabs(std::hypot(cell - lx, cell - ly) - r);
        put(x, y, std::min(d1, d2) < thick ? 0.0 : 0.85 + 0.15 * ((cx + cy) & 1));
      }
  } else if (style == 2) {  // moiré: two sets of rings
    const double ax = rng.range(0.2, 0.8) * w, ay = rng.range(0.1, 0.5) * h;
    const double bx = rng.range(0.2, 0.8) * w, by = rng.range(0.5, 0.9) * h;
    const double k = 6.28 / (scale / rng.range(8, 20));  // rings an eighth to a twentieth of the picture apart
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const double v = std::sin(std::hypot(x - ax, y - ay) * k) + std::sin(std::hypot(x - bx, y - by) * k);
        put(x, y, 0.5 + 0.25 * v);
      }
  } else if (style == 3) {  // Voronoi glass: cells, each its own shade, with dark leading
    const int n = 10 + rng.pick(18);
    std::vector<double> px(n), py(n), shade(n);
    for (int i = 0; i < n; ++i) {
      px[i] = rng.unit() * w;
      py[i] = rng.unit() * h;
      shade[i] = rng.range(0.35, 1.0);
    }
    const double lead = scale * 0.006 + 1;
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        double best = 1e18, second = 1e18;
        int which = 0;
        for (int i = 0; i < n; ++i) {
          const double d = (x - px[i]) * (x - px[i]) + (y - py[i]) * (y - py[i]);
          if (d < best) {
            second = best;
            best = d;
            which = i;
          } else if (d < second) {
            second = d;
          }
        }
        put(x, y, std::sqrt(second) - std::sqrt(best) < lead ? 0.0 : shade[which]);
      }
  } else if (style == 4) {  // plasma: soft clouds of overlapping waves
    double fx[4], fy[4], p[4];
    for (int i = 0; i < 4; ++i) {
      fx[i] = rng.range(-4, 4) * 6.28 / scale;
      fy[i] = rng.range(-4, 4) * 6.28 / scale;
      p[i] = rng.range(0, 6.28);
    }
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        double v = 0;
        for (int i = 0; i < 4; ++i) v += std::sin(x * fx[i] + y * fy[i] + p[i]);
        put(x, y, 0.5 + v / 8);
      }
  } else {  // a starfield with a moon: dark sky, scattered stars, a soft glow
    const double mx = rng.range(0.2, 0.8) * w, my = rng.range(0.12, 0.4) * h, mr = scale * rng.range(0.08, 0.15);
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const double d = std::hypot(x - mx, y - my);
        const double glow = d < mr ? 1.0 : std::max(0.0, 0.35 - (d - mr) / (scale * 0.9));
        put(x, y, 0.05 + glow * 0.95 + 0.1 * y / h);
      }
    const int stars = static_cast<int>(w * h / 900);
    for (int i = 0; i < stars; ++i) {
      const int x = rng.pick(w), y = rng.pick(h), r = rng.pick(6) == 0 ? 2 : 1;
      for (int dy = -r; dy <= r; ++dy)
        for (int dx = -r; dx <= r; ++dx)
          if (x + dx >= 0 && x + dx < w && y + dy >= 0 && y + dy < h && dx * dx + dy * dy <= r * r)
            g[static_cast<size_t>(y + dy) * w + x + dx] = 255;
    }
  }
}

}  // namespace cindro3
