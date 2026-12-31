// A pretend screen for testing on a computer: every present() saves the frame as a PGM picture
// (<prefix>-001.pgm, -002.pgm ...). Any image viewer, or `sips -s format png`, can open it.
// CINDRO3_NO_FRAMES=1 saves none (for runs that only measure: layout_check.h).
#include "panel.h"

#include <cstdio>
#include <cstdlib>

namespace cindro3 {
namespace {

class FilePanel final : public Panel {
 public:
  FilePanel(int width, int height, int dpi, std::string prefix) : prefix_(std::move(prefix)) {
    allocate(width, height, dpi);
  }

  void present(Refresh refresh) override {
    char name[32];
    std::snprintf(name, sizeof(name), "-%03d.pgm", ++frame_);
    const std::string path = prefix_ + name;
    if (std::getenv("CINDRO3_NO_FRAMES")) return;
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P5\n# refresh=%s\n%d %d\n255\n", refresh == Refresh::Full ? "full" : "fast", width(),
                 height());
    const uint8_t* src = buffer();
    for (int y = 0; y < height(); ++y) {
      const uint8_t* row = src + static_cast<size_t>(y) * rowBytes();
      for (int x = 0; x < width(); ++x) {
        const bool white = (row[x >> 3] & (0x80 >> (x & 7))) != 0;
        std::fputc(white != inverted() ? 255 : 0, f);
      }
    }
    std::fclose(f);
    std::printf("frame %d (%s refresh) -> %s\n", frame_, refresh == Refresh::Full ? "full" : "fast", path.c_str());
  }

 private:
  std::string prefix_;
  int frame_ = 0;
};

}  // namespace

std::unique_ptr<Panel> openFilePanel(int width, int height, int dpi, const std::string& outPrefix) {
  return std::unique_ptr<Panel>(new FilePanel(width, height, dpi, outPrefix));
}

}  // namespace cindro3
