// The screen. FreeInkUI draws into a 1-bit framebuffer (MSB first, set bit = white), exactly as in
// AvesO3. A Panel shows that buffer: on the Kindle through FBInk (panel_kindle.cpp), on a
// computer by saving it as a picture (panel_file.cpp), so the same app code runs in both places.
#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace cindro3 {

enum class Refresh : uint8_t {
  Fast,  // quick partial update (may leave ghosting)
  Full,  // full flashing update (clears ghosting)
};

class Panel {
 public:
  virtual ~Panel() = default;

  int width() const { return width_; }
  int height() const { return height_; }
  int dpi() const { return dpi_; }
  int rowBytes() const { return (width_ + 7) / 8; }
  uint8_t* buffer() { return buffer_.get(); }

  // Copies the 1-bit buffer to the screen and refreshes it.
  virtual void present(Refresh refresh) = 0;

  // One line about the screen hardware for the log (model, platform, size, pixel format): how a log
  // from a Kindle we've never seen says what it ran on. Never anything that identifies the owner.
  virtual std::string describe() const { return std::string(); }
  // FBInk's name for the Kindle model ("PaperWhite 5", ...; hardware.h), "" when unknown.
  virtual std::string model() const { return std::string(); }

  // Night mode: show everything inverted (white text on black). Applied when presenting, so the
  // drawing code never needs to know.
  void setInverted(bool inverted) { inverted_ = inverted; }
  bool inverted() const { return inverted_; }

  // How the touchscreen's axes relate to the screen (FBInk knows this per device).
  struct TouchQuirks {
    bool swapAxes = false;  // handle first
    bool mirrorX = false;   // after the swap
    bool mirrorY = false;
  };
  TouchQuirks touchQuirks() const { return quirks_; }

 protected:
  TouchQuirks quirks_;
  bool inverted_ = false;

  void allocate(int width, int height, int dpi) {
    width_ = width;
    height_ = height;
    dpi_ = dpi;
    buffer_.reset(new uint8_t[static_cast<size_t>(rowBytes()) * height_]);
  }

 private:
  int width_ = 0, height_ = 0, dpi_ = 0;
  std::unique_ptr<uint8_t[]> buffer_;
};

// The Kindle's screen through FBInk. Returns nullptr (and an explanation) if it can't be opened.
std::unique_ptr<Panel> openKindlePanel(std::string* error);

// A pretend screen that saves every frame as a PGM picture (for testing on a computer).
std::unique_ptr<Panel> openFilePanel(int width, int height, int dpi, const std::string& outPrefix);

}  // namespace cindro3
