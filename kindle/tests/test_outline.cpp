// Tests the Raincloud outline compositor (src/outline.h) on a small 1-bit picture.
#include "outline.h"

#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond)                                       \
  do {                                                    \
    if (!(cond)) {                                        \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond); \
      ++failures;                                         \
    }                                                     \
  } while (0)

constexpr int W = 40, H = 30, RB = (W + 7) / 8;

static void set(std::vector<uint8_t>& b, int x, int y, bool white) {
  uint8_t& byte = b[static_cast<size_t>(y) * RB + x / 8];
  const uint8_t bit = static_cast<uint8_t>(0x80 >> (x % 8));
  byte = white ? static_cast<uint8_t>(byte | bit) : static_cast<uint8_t>(byte & ~bit);
}
static bool white(const std::vector<uint8_t>& b, int x, int y) { return (b[static_cast<size_t>(y) * RB + x / 8] >> (7 - x % 8)) & 1; }

int main() {
  std::vector<uint8_t> background(RB * H, 0x00);  // an all-black "picture", so its effect is plain to see
  std::vector<uint8_t> ui(RB * H, 0xFF);          // UI drawn on white:
  set(ui, 8, 15, false);                          //  a single black dot
  for (int i = 20; i <= 30; ++i) {                //  and a hollow 11 x 11 box
    set(ui, i, 10, false);
    set(ui, i, 20, false);
    set(ui, 20, i - 10, false);
    set(ui, 30, i - 10, false);
  }
  cindro3::composeOutlined(ui.data(), background.data(), W, H, RB, 2);

  CHECK(!white(ui, 8, 15));                       // the UI itself stays black
  CHECK(white(ui, 9, 15) && white(ui, 10, 15));   // a 2 px white outline around it
  CHECK(white(ui, 8, 13) && white(ui, 9, 14));
  CHECK(!white(ui, 11, 15) && !white(ui, 8, 12)); // beyond the outline: the picture (black)
  CHECK(!white(ui, 0, 0) && !white(ui, 39, 29));  // open space far away: the picture
  CHECK(white(ui, 25, 15));                       // inside the box: enclosed, stays white
  CHECK(!white(ui, 20, 10) && !white(ui, 30, 20));// the box's own lines stay black
  CHECK(white(ui, 18, 15) && !white(ui, 17, 15)); // the box's outer outline, then the picture

  // A 4 px border is at least 4 px in every direction, diagonals included, and no wider than ~4.5.
  {
    std::vector<uint8_t> bg(RB * H, 0x00), u(RB * H, 0xFF);
    set(u, 20, 15, false);
    cindro3::composeOutlined(u.data(), bg.data(), W, H, RB, 4);
    CHECK(white(u, 24, 15) && white(u, 16, 15) && white(u, 20, 11) && white(u, 20, 19));  // 4 px straight
    CHECK(white(u, 23, 18) && white(u, 17, 12));   // (3,3) diagonal: 4.2 px
    CHECK(!white(u, 25, 15) && !white(u, 20, 10)); // 5 px: the picture again
    CHECK(!white(u, 24, 19));                      // (4,4) diagonal: 5.7 px, outside
  }

  // A plain white background leaves the UI on white unchanged.
  std::vector<uint8_t> plain(RB * H, 0xFF), ui2(RB * H, 0xFF);
  set(ui2, 5, 5, false);
  const std::vector<uint8_t> before = ui2;
  cindro3::composeOutlined(ui2.data(), plain.data(), W, H, RB, 3);
  CHECK(ui2 == before);

  if (failures == 0) std::printf("outline: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
