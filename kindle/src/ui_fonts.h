// Fonts for the interface, drawn at the right size for any screen.
//
// By default these are AvesO3's: Ubuntu for body text, Ubuntu Bold for titles, Noto Sans for small
// text, rendered by AvesO3 at 150 dpi as title 25 px, body 20.8 px, small 16.7 px. On the Kindle
// all of them are drawn twice that size (kTextScale), which reads comfortably at arm's length; the
// reader will have its own text sizes. Any family from
// the Kindle's fonts (font_library.h) can replace them: its regular style for body and small text, its
// bold style for titles. TTF/OTF files are drawn at run time by FreeInk's font engine (FreeInkFont,
// stb_truetype) at those sizes times the screen's scale, thresholded to crisp black and white like the
// AvesO3's 1-bit fonts.
//
// If a font can't be read or isn't usable, that slot keeps FreeInkUI's built-in Noto Sans, and the
// log says so: the app never stops because of a font.
#pragma once

#include <FreeInkUIRasterFont.h>
#include <TtfFont.h>

#include <cstdio>
#include <algorithm>
#include <list>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "font_library.h"
#include "scale.h"

namespace cindro3 {

// Turns a font's soft-edged letters into crisp black and white, like AvesO3's 1-bit fonts.
// (FreeInkUI's RasterGlyphSource does the same, but only for letters up to 64 x 64 pixels; the
// Kindle's bigger text needs more room.)
class CrispGlyphSource final : public freeink::ui::RuntimeGlyphSource {
 public:
  explicit CrispGlyphSource(freeink::font::FontChain& chain, uint8_t threshold = 128)
      : chain_(chain), threshold_(threshold) {}

  bool glyph(uint32_t codepoint, uint16_t pixelSize, Glyph* out) override {
    if (!chain_.covers(codepoint)) return false;
    freeink::font::RasterFont* face = chain_.fontFor(codepoint);
    const freeink::font::GlyphBitmap* g = face ? face->rasterize(codepoint, pixelSize) : nullptr;
    if (g == nullptr) return false;
    const size_t n = static_cast<size_t>(g->width) * g->height;
    if (scratch_.size() < n) scratch_.resize(n);
    for (size_t i = 0; i < n; ++i) scratch_[i] = g->pixels[i] >= threshold_ ? 255 : 0;
    out->coverage = scratch_.data();
    out->width = g->width;
    out->height = g->height;
    out->xoff = g->xoff;
    out->yoff = g->yoff;
    out->advance = g->advance;
    return true;
  }

  int16_t advance(uint32_t codepoint, uint16_t pixelSize) override {
    return chain_.covers(codepoint) ? chain_.advance(codepoint, pixelSize, freeink::font::StyleNone) : 0;
  }

 private:
  freeink::font::FontChain& chain_;
  uint8_t threshold_;
  std::vector<uint8_t> scratch_;
};

// One loaded font file, ready to draw.
class LoadedFont {
 public:
  bool load(const std::string& path, size_t arenaBytes) {
    path_ = path;
    if (!readFile(path, file_)) return fail("could not read");
    arenaMemory_.reset(new uint8_t[arenaBytes]);
    arena_.init(arenaMemory_.get(), arenaBytes);
    ttf_.setEmSizing(true);  // size = em, like AvesO3's ppem
    if (!ttf_.init(file_.data(), static_cast<uint32_t>(file_.size()), arena_) || !chain_.add(&ttf_)) {
      return fail("is not a usable TTF/OTF");
    }
    source_.reset(new CrispGlyphSource(chain_));
    return true;
  }

  // How big Ubuntu's letters are for their size: the average height of its "x" and "H" is 0.61 of
  // its em (measured with font_probe). Every interface font is drawn so its letters match this.
  static constexpr double kReferenceLetterSize = 0.61;

  // Points a target font slot at this font so its letters look as big as Ubuntu's at `px` (the same
  // height whichever font is chosen), with line spacing measured from its real letters.
  void use(freeink::ui::DisplayTarget& target, freeink::ui::FontId slot, uint16_t px) {
    const uint16_t size = evenSize(px);
    int16_t line = 0, ascent = 0;
    lineMetrics(size, &line, &ascent);
    target.setFont(slot, *source_, size, line, ascent);
  }

  // How big this font's letters look for its size: the average height of its "x" and "H" as a
  // fraction of the em. Fonts differ a lot: a script font's letters can be half the size of a
  // display font's at the same em. Measured once, at 100 px.
  double letterSize() {
    if (letterSize_ > 0) return letterSize_;
    const int x = inkAbove('x', 100), h = inkAbove('H', 100);
    if (x > 0 && h > 0) letterSize_ = (x + h) / 200.0;
    else if (x > 0 || h > 0) letterSize_ = (x > 0 ? x : h) / 100.0;
    else letterSize_ = kReferenceLetterSize;  // no x or H: leave the size alone
    return letterSize_;
  }

  // The em size that makes this font's letters as big as Ubuntu's at `px`. Kept between half and
  // two and a half times `px`, so an unusual font can't go tiny or huge.
  uint16_t evenSize(uint16_t px) {
    double factor = kReferenceLetterSize / letterSize();
    factor = std::max(0.5, std::min(2.5, factor));
    return static_cast<uint16_t>(std::max(6.0, px * factor + 0.5));
  }

  // Line spacing from the real letters (tallest of "Hdlbkf" above the line, deepest of "gpyjq"
  // below it) rather than the font's own numbers, which some fonts set very large or very small.
  // The gap between lines is a fifth of the letters' height, like Ubuntu's own spacing.
  void lineMetrics(uint16_t size, int16_t* line, int16_t* ascent) {
    int top = 0, bottom = 0;
    for (const char* c = "Hdlbkf"; *c; ++c) top = std::max(top, inkAbove(static_cast<uint32_t>(*c), size));
    for (const char* c = "gpyjq"; *c; ++c) bottom = std::max(bottom, inkBelow(static_cast<uint32_t>(*c), size));
    if (top <= 0) {  // a font without these letters: its own numbers
      *line = chain_.lineHeight(size);
      *ascent = chain_.ascent(size);
      return;
    }
    if (bottom <= 0) bottom = top / 4;
    const int ink = top + bottom;
    *line = static_cast<int16_t>(ink + ink / 5);
    *ascent = static_cast<int16_t>(top + ink / 10);
  }

  const std::string& path() const { return path_; }
  freeink::font::FontChain& chain() { return chain_; }  // for tests (font_probe.cpp)

 private:
  // How far a letter's ink reaches above / below the baseline, in pixels at `size` (0 if missing).
  int inkAbove(uint32_t c, uint16_t size) {
    const freeink::font::GlyphBitmap* g = chain_.covers(c) ? chain_.fontFor(c)->rasterize(c, size) : nullptr;
    return g && g->height ? -g->yoff : 0;
  }
  int inkBelow(uint32_t c, uint16_t size) {
    const freeink::font::GlyphBitmap* g = chain_.covers(c) ? chain_.fontFor(c)->rasterize(c, size) : nullptr;
    return g && g->height ? g->yoff + g->height : 0;
  }

 public:

 private:
  bool fail(const char* why) {
    std::fprintf(stderr, "font: %s %s, using the built-in font\n", path_.c_str(), why);
    return false;
  }

  static bool readFile(const std::string& path, std::vector<uint8_t>& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (size <= 0 || size > 32L * 1024 * 1024) {  // 32 MB is far beyond any reasonable font
      std::fclose(f);
      return false;
    }
    out.resize(static_cast<size_t>(size));
    const bool ok = std::fread(out.data(), 1, out.size(), f) == out.size();
    std::fclose(f);
    return ok;
  }

  std::string path_;
  double letterSize_ = 0;
  std::vector<uint8_t> file_;  // the font bytes (borrowed by the font engine)
  std::unique_ptr<uint8_t[]> arenaMemory_;
  freeink::font::Arena arena_;
  freeink::font::TtfFont ttf_;
  freeink::font::FontChain chain_;
  std::unique_ptr<CrispGlyphSource> source_;
};

class UiFonts {
 public:
  // AvesO3's sizes, in design pixels.
  static constexpr double kSmallPx = 16.7, kBodyPx = 20.8, kTitlePx = 25.0;
  // Interface text on the Kindle is drawn bigger than AvesO3's (menus, tips, buttons; not the
  // reader): Settings > Display > Interface text size picks how much. Large (2x) is the default;
  // smaller sizes fit more on a screen (more fics on an AO3 Library page).
  static constexpr int kTextSizeCount = 5, kDefaultTextSize = 3;
  static const char* textSizeName(int i) {
    static const char* const names[kTextSizeCount] = {"Smallest", "Small", "Medium", "Large", "Largest"};
    return names[clampSize(i)];
  }
  static double textScaleFor(int i) {
    static const double scales[kTextSizeCount] = {1.3, 1.5, 1.7, 2.0, 2.3};
    return scales[clampSize(i)];
  }
  static int clampSize(int i) { return i < 0 ? 0 : i >= kTextSizeCount ? kTextSizeCount - 1 : i; }
  static double& textScale() {  // the scale in use (fonts are installed at it)
    static double scale = 2.0;
    return scale;
  }
  static int& textSize() {  // the size chosen; set it, then install the font again
    static int size = kDefaultTextSize;
    return size;
  }

  static uint16_t px(double designPx) {
    const int16_t v = P(designPx * textScale());
    return static_cast<uint16_t>(v < 6 ? 6 : v);
  }

  // CindrO3's own interface font, from the app's fonts/ folder: Pixelify Sans (SIL OFL; a
  // choice, 2026-11-25, to go with the pixel-art icons) — regular for small and body text, bold for
  // titles, like any family you pick. (Ubuntu and Noto Sans, AvesO3's fonts, are still bundled and
  // in the font list.)
  bool installDefault(freeink::ui::DisplayTarget& target, const std::string& dir) {
    return installAtSize(target, dir + "/PixelifySans-Regular.ttf", dir + "/PixelifySans-Bold.ttf");
  }

  // A family from the Kindle's fonts: regular for body and small text, bold for titles.
  bool installFamily(freeink::ui::DisplayTarget& target, const FontFamily& family) {
    const FontFace* regular = family.regular();
    const FontFace* bold = family.bold();
    if (!regular) return false;
    return installAtSize(target, regular->path, bold ? bold->path : regular->path);
  }

  // The small interface font at its plain (not doubled) size, through `slot`: the reader's status
  // line, which belongs to the reader's sizes rather than the interface's.
  void useSmallPlain(freeink::ui::DisplayTarget& target, freeink::ui::FontId slot, double designPx) {
    if (small_) small_->use(target, slot, static_cast<uint16_t>(std::max<int>(6, P(designPx))));
  }
  // The bold title face at another size, through `slot` (the AO3 Library's titles: bold, at the
  // small text's size).
  void useBoldAt(freeink::ui::DisplayTarget& target, freeink::ui::FontId slot, double designPx) {
    if (title_) title_->use(target, slot, static_cast<uint16_t>(std::max<int>(6, P(designPx))));
  }

  // For lists of fonts: draws in `family`'s regular face through `slot`. Keeps the last few fonts
  // loaded, so paging back and forth is quick. Returns false if the family can't be drawn.
  bool usePreview(freeink::ui::DisplayTarget& target, freeink::ui::FontId slot, const FontFamily& family,
                  double designPx) {
    const FontFace* face = family.regular();
    if (!face) return false;
    for (auto it = previews_.begin(); it != previews_.end(); ++it) {
      if ((*it)->path() == face->path) {
        previews_.splice(previews_.begin(), previews_, it);  // most recently used first
        (*previews_.begin())->use(target, slot, px(designPx));
        return true;
      }
    }
    if (broken_.count(face->path)) return false;  // tried before: don't read (and log) it on every redraw
    std::unique_ptr<LoadedFont> font(new LoadedFont());
    if (!font->load(face->path, 256 * 1024)) {
      broken_.insert(face->path);
      return false;
    }
    font->use(target, slot, px(designPx));
    previews_.push_front(std::move(font));
    while (previews_.size() > kPreviewCache) previews_.pop_back();
    return true;
  }

 private:
  // The three interface slots at the chosen text size, or as near it as this screen's width has room
  // for: a wide font (Open Dyslexic) at the largest size would cut off the names of settings on the
  // narrower Kindles. CindrO3's own font never needs it.
  static constexpr const char* kSample = "Interface Text Size, Bluetooth: Off";
  static constexpr double kSampleRoom = 1.14;  // of the screen's width: just over what CindrO3's own font takes
  bool installAtSize(freeink::ui::DisplayTarget& target, const std::string& regular, const std::string& bold) {
    const double before = textScale();
    const auto install = [&] {
      bool ok = slot(target, small_, regular, freeink::ui::FONT_SLOT_SMALL, kSmallPx);
      ok &= slot(target, body_, regular, freeink::ui::FONT_SLOT_BODY, kBodyPx);
      ok &= slot(target, title_, bold, freeink::ui::FONT_SLOT_TITLE, kTitlePx);
      return ok;
    };
    textScale() = textScaleFor(textSize());
    if (!install()) {
      textScale() = before;
      return false;
    }
    freeink::ui::TextStyle style;
    style.font = freeink::ui::FONT_SLOT_BODY;
    const double room = std::min(target.logicalWidth(), target.logicalHeight()) * kSampleRoom;
    const int width = target.measureText(style.font, kSample, style).width;
    if (width <= room) return true;
    textScale() *= room / width;
    return install();
  }

  static constexpr size_t kPreviewCache = 32;  // more than one page of the Fonts list

  static bool slot(freeink::ui::DisplayTarget& target, std::unique_ptr<LoadedFont>& holder, const std::string& path,
                   freeink::ui::FontId id, double designPx) {
    std::unique_ptr<LoadedFont> font(new LoadedFont());
    if (!font->load(path, 256 * 1024)) return false;  // the old font (if any) stays in place
    font->use(target, id, px(designPx));
    holder = std::move(font);
    return true;
  }

  std::unique_ptr<LoadedFont> small_, body_, title_;
  std::list<std::unique_ptr<LoadedFont>> previews_;
  std::set<std::string> broken_;
};

}  // namespace cindro3
