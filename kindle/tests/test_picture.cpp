// Tests reading pictures (src/picture_file.*): PNG and JPEG, shrunk to cover the asked size.
//   test_picture PNG JPEG
#include "picture_file.h"

#include <algorithm>
#include <cstdio>

static int failures = 0;
#define CHECK(cond)                                       \
  do {                                                    \
    if (!(cond)) {                                        \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond); \
      ++failures;                                         \
    }                                                     \
  } while (0)

int main(int argc, char** argv) {
  if (argc != 3) return 2;
  for (int i = 1; i <= 2; ++i) {
    cindro3::Cover c;
    CHECK(cindro3::loadPicture(argv[i], 300, 400, &c));
    // A 1272 x 1696 picture shrunk to just cover 300 x 400 keeps its shape: 300 x 400.
    CHECK(c.width == 300 && c.height == 400 && c.gray.size() == 300u * 400u);
    uint8_t lo = 255, hi = 0;
    for (uint8_t v : c.gray) lo = std::min(lo, v), hi = std::max(hi, v);
    CHECK(hi - lo > 100);  // it has the picture's light and dark
  }
  cindro3::Cover none;
  CHECK(!cindro3::loadPicture("/nonexistent.png", 10, 10, &none));
  CHECK(cindro3::picturesIn({"/nonexistent"}).empty());
  if (failures) {
    std::printf("picture: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("picture: PNG and JPEG read\n");
  return 0;
}
