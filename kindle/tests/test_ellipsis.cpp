// Tests that text cut off with "…" ends with something you can see in every font: three periods, or
// an em dash if the font has no period (FreeInkUIDisplayTarget.h, one of CindrO3's SDK changes).
#include <FreeInkUIDisplayTarget.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace ui = freeink::ui;

static int failures = 0;
#define CHECK(x) \
  do { \
    if (!(x)) { \
      ++failures; \
      std::printf("FAIL line %d: %s\n", __LINE__, #x); \
    } \
  } while (0)

// A made-up font drawn at run time, like every font CindrO3 uses: letters are 12-pixel blocks, a
// period is a 4-pixel block, a dash is a 20-pixel bar. Periods and dashes can be left out.
class FakeFont final : public ui::RuntimeGlyphSource {
 public:
  FakeFont(bool period, bool dash) : period_(period), dash_(dash), ink_(20 * 20, 255) {}
  bool glyph(uint32_t cp, uint16_t, Glyph* out) override {
    const int w = widthOf(cp);
    if (!w) return false;
    out->coverage = ink_.data();
    out->width = static_cast<uint16_t>(w);
    out->height = static_cast<uint16_t>(w > 12 ? 2 : w);
    out->xoff = 0;
    out->yoff = static_cast<int16_t>(-out->height);
    out->advance = static_cast<int16_t>(w + 2);
    return true;
  }
  int16_t advance(uint32_t cp, uint16_t) override {
    const int w = widthOf(cp);
    return static_cast<int16_t>(w ? w + 2 : 0);
  }

 private:
  int widthOf(uint32_t cp) const {
    if (cp == '.') return period_ ? 4 : 0;
    if (cp == 0x2014) return dash_ ? 20 : 0;
    return (cp >= 'a' && cp <= 'z') || cp == ' ' ? 12 : 0;
  }
  bool period_, dash_;
  std::vector<uint8_t> ink_;
};

static const int kW = 400, kH = 60;

static std::vector<uint8_t> draw(FakeFont& font, const char* text, int width, int* measured) {
  std::vector<uint8_t> fb(kW / 8 * kH, 0xFF);
  ui::DisplayTarget t(fb.data(), kW, kH, kW / 8, ui::Orientation::LandscapeCounterClockwise);
  t.setFont(ui::FONT_SLOT_BODY, font, 20, 24, 18);
  ui::TextStyle style;
  style.font = ui::FONT_SLOT_BODY;
  style.maxLines = 1;
  *measured = t.measureText(ui::FONT_SLOT_BODY, text, style).width;
  t.text(ui::Rect{0, 0, static_cast<int16_t>(width), kH}, text, style);
  return fb;
}

int main() {
  const std::string dots = "\xE2\x80\xA6", dash = "\xE2\x80\x94";
  int a = 0, b = 0;

  FakeFont both(true, true);
  CHECK(draw(both, ("abc" + dots).c_str(), kW, &a) == draw(both, "abc...", kW, &b));
  CHECK(a == b && a == 3 * 14 + 3 * 6);

  FakeFont dashOnly(false, true);
  CHECK(draw(dashOnly, ("abc" + dots).c_str(), kW, &a) == draw(dashOnly, ("abc" + dash).c_str(), kW, &b));
  CHECK(a == b && a == 3 * 14 + 22);

  FakeFont neither(false, false);  // no boxes for missing letters, just the text
  CHECK(draw(neither, ("abc" + dots).c_str(), kW, &a) == draw(neither, "abc", kW, &b));
  CHECK(a == b);

  // A line too long for its place is cut to leave room for the three periods.
  CHECK(draw(both, "abcdefghijkl", 100, &a) == draw(both, "abcde...", 100, &b));
  CHECK(a > 100 && b <= 100);

  if (failures) return std::printf("%d ellipsis tests failed\n", failures), 1;
  std::printf("ellipsis: cut-off text ends with three periods, or a dash in a font without them\n");
  return 0;
}
