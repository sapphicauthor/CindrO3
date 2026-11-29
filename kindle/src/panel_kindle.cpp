// The Kindle screen, through FBInk (https://github.com/NiLuJe/FBInk, GPL-3.0-or-later).
// FBInk knows the Paperwhite 6's MediaTek display driver ("hwtcon"), so it does the refreshes.
#include "panel.h"

extern "C" {
#include <fbink.h>
}

#include <unistd.h>

#include <cstring>

namespace cindro3 {
namespace {

class KindlePanel final : public Panel {
 public:
  bool open(std::string* error) {
    fd_ = fbink_open();
    if (fd_ < 0) {
      *error = "fbink_open failed (no /dev/fb0?)";
      return false;
    }
    std::memset(&cfg_, 0, sizeof(cfg_));
    cfg_.is_quiet = true;
    if (fbink_init(fd_, &cfg_) < 0) {
      *error = "fbink_init failed";
      return false;
    }
    fbink_get_state(&cfg_, &state_);
    // Black-and-white Kindles use 8-bit gray; colour ones (Colorsoft) may use 16, 24 or 32-bit pixels.
    if (state_.bpp != 8 && state_.bpp != 16 && state_.bpp != 24 && state_.bpp != 32) {
      *error = "unsupported framebuffer: " + std::to_string(state_.bpp) + " bits per pixel";
      return false;
    }
    size_t size = 0;
    fb_ = fbink_get_fb_pointer(fd_, &size);
    if (!fb_) {
      *error = "could not map the framebuffer";
      return false;
    }
    fbSize_ = size;
    quirks_.swapAxes = state_.touch_swap_axes;
    quirks_.mirrorX = state_.touch_mirror_x;
    quirks_.mirrorY = state_.touch_mirror_y;
    allocate(static_cast<int>(state_.screen_width), static_cast<int>(state_.screen_height),
             state_.screen_dpi ? state_.screen_dpi : 300);
    return true;
  }

  ~KindlePanel() override {
    if (fd_ >= 0) fbink_close(fd_);
  }

  void present(Refresh refresh) override {
    // 1 bit per pixel (set = white) -> 8-bit gray. Some Kindles store gray inverted.
    const bool flip = state_.inverted_grayscale != inverted();  // the panel's quirk, then night mode
    const uint8_t white = flip ? 0x00 : 0xFF;
    const uint8_t black = flip ? 0xFF : 0x00;
    const int w = width(), h = height(), rb = rowBytes();
    const uint32_t stride = state_.scanline_stride;
    const int bytes = static_cast<int>(state_.bpp / 8);
    const uint8_t* src = buffer();
    for (int y = 0; y < h; ++y) {
      uint8_t* dst = fb_ + static_cast<size_t>(y) * stride;
      if (static_cast<size_t>(y) * stride + static_cast<size_t>(w) * bytes > fbSize_) break;
      const uint8_t* row = src + static_cast<size_t>(y) * rb;
      for (int x = 0; x < w; ++x) {
        const uint8_t v = (row[x >> 3] & (0x80 >> (x & 7))) ? white : black;
        switch (bytes) {
          case 1: dst[x] = v; break;
          case 2: dst[2 * x] = dst[2 * x + 1] = v; break;  // RGB565: all ones or all zeros
          case 3: dst[3 * x] = dst[3 * x + 1] = dst[3 * x + 2] = v; break;
          default:  // 32-bit: gray in the colour bytes, the fourth (alpha/padding) opaque
            dst[4 * x] = dst[4 * x + 1] = dst[4 * x + 2] = v;
            dst[4 * x + 3] = 0xFF;
        }
      }
    }
    FBInkConfig cfg = cfg_;
    if (refresh == Refresh::Full) {
      cfg.wfm_mode = WFM_GC16;
      cfg.is_flashing = true;
    } else {
      cfg.wfm_mode = WFM_AUTO;
      cfg.is_flashing = false;
    }
    fbink_refresh(fd_, 0, 0, 0, 0, &cfg);  // 0,0,0,0 = the whole screen
  }

 private:
  int fd_ = -1;
  FBInkConfig cfg_{};
  FBInkState state_{};
  unsigned char* fb_ = nullptr;
  size_t fbSize_ = 0;
};

}  // namespace

std::unique_ptr<Panel> openKindlePanel(std::string* error) {
  std::unique_ptr<KindlePanel> panel(new KindlePanel());
  if (!panel->open(error)) return nullptr;
  return panel;
}

}  // namespace cindro3
