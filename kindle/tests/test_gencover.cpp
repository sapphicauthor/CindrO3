// Tests the generated covers (src/gencover.h): the same book always gets the same picture.
#include "gencover.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

static int failures = 0;
#define CHECK(cond)                                       \
  do {                                                    \
    if (!(cond)) {                                        \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond); \
      ++failures;                                         \
    }                                                     \
  } while (0)

using namespace cindro3;

static Cover make(const CoverSeed& s, int w = 120, int h = 180) {
  Cover c;
  generateCover(s, w, h, &c);
  return c;
}

int main(int argc, char** argv) {
  // --pgm FILE: writes a generated 1272 x 1696 picture (for the picture-reading test).
  if (argc == 3 && std::string(argv[1]) == "--pgm") {
    CoverSeed seed;
    seed.style = 4;
    seed.detail = 77;
    const Cover c = make(seed, 1272, 1696);
    FILE* f = std::fopen(argv[2], "wb");
    if (!f) return 1;
    std::fprintf(f, "P5\n%d %d\n255\n", c.width, c.height);
    std::fwrite(c.gray.data(), 1, c.gray.size(), f);
    std::fclose(f);
    return 0;
  }
  // The same book: the same picture, whatever the case or spacing of its title.
  CHECK(make(coverSeed("Lantern Tide", "quillfeather")).gray == make(coverSeed("  lantern   TIDE ", "Quillfeather")).gray);
  // Different books, and same-titled fics with different AO3 ids, look different.
  CHECK(make(coverSeed("Lantern Tide", "quillfeather")).gray != make(coverSeed("Paper Moths", "quillfeather")).gray);
  CHECK(make(coverSeed("Home", "a", "1001")).gray != make(coverSeed("Home", "b", "1002")).gray);
  // A series shares its style (and tones); its parts differ in the details.
  const CoverSeed p1 = coverSeed("One", "x", "11", "Gears Series", 1), p2 = coverSeed("Two", "x", "12", "Gears Series", 2);
  CHECK(p1.style == p2.style && p1.detail != p2.detail);
  // Every seed draws a picture of the right size with some light and some dark, and no fractal (odd
  // seeds) is mostly solid black.
  for (uint32_t seed = 0; seed < 400; ++seed) {
    CoverSeed s;
    s.style = seed;
    s.detail = 1234 + seed * 7919;
    const Cover c = make(s, 90, 140);
    CHECK(c.width == 90 && c.height == 140 && c.gray.size() == 90u * 140u);
    uint8_t lo = 255, hi = 0;
    for (uint8_t v : c.gray) lo = std::min(lo, v), hi = std::max(hi, v);
    CHECK(hi - lo > 55);
    if (seed & 1) CHECK(std::count(c.gray.begin(), c.gray.end(), lo) < 90 * 140 * 4 / 10);
  }
  // An odd seed and the even one before it differ, and all six even styles still come up.
  CoverSeed odd, even;
  odd.style = 7, even.style = 6, odd.detail = even.detail = 5;
  CHECK(make(odd).gray != make(even).gray);
  std::vector<std::vector<uint8_t>> styles;
  for (uint32_t k = 0; k < kGeneratedStyles; ++k) {
    even.style = 2 * k;
    styles.push_back(make(even).gray);
    for (uint32_t j = 0; j < k; ++j) CHECK(styles[j] != styles[k]);
  }
  // A big picture is the same picture as a small one, not a different crop: shrunk, they nearly match.
  odd.style = 3;
  const Cover small = make(odd, 120, 180), big = make(odd, 960, 1440);
  long off = 0;
  for (int y = 0; y < 180; ++y)
    for (int x = 0; x < 120; ++x) off += std::abs(small.gray[y * 120 + x] - big.gray[y * 8 * 960 + x * 8]);
  CHECK(off / (120 * 180) < 20);
  if (failures) {
    std::printf("gencover: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("gencover: all tests passed\n");
  return 0;
}
