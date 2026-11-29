#include "picture_file.h"

#include <dirent.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

extern "C" {
#include <pngle.h>
#include <tjpgd.h>
}

namespace cindro3 {
namespace {

std::string lowerExt(const std::string& name) {
  const size_t dot = name.rfind('.');
  if (dot == std::string::npos) return "";
  std::string e = name.substr(dot + 1);
  for (char& c : e) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
  return e;
}

bool readWhole(const std::string& path, std::vector<uint8_t>* out) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return false;
  std::fseek(f, 0, SEEK_END);
  const long size = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  if (size <= 0 || size > 64L * 1024 * 1024) {
    std::fclose(f);
    return false;
  }
  out->resize(static_cast<size_t>(size));
  const bool ok = std::fread(out->data(), 1, out->size(), f) == out->size();
  std::fclose(f);
  return ok;
}

// The size to decode to: the picture shrunk to just cover minW x minH, never enlarged.
void targetSize(uint32_t w, uint32_t h, int minW, int minH, uint32_t* tw, uint32_t* th) {
  const double s = std::min(1.0, std::max(static_cast<double>(minW) / w, static_cast<double>(minH) / h));
  *tw = std::max<uint32_t>(1, static_cast<uint32_t>(w * s + 0.5));
  *th = std::max<uint32_t>(1, static_cast<uint32_t>(h * s + 0.5));
}

struct Decode {
  Cover* out = nullptr;
  uint32_t w = 0, h = 0;  // the picture's own size (or, for JPEG, the decoded size at its scale)
  const std::vector<uint8_t>* data = nullptr;
  size_t pos = 0;
  int minW = 0, minH = 0;
};

void put(Decode& d, uint32_t x, uint32_t y, uint8_t gray) {
  Cover& c = *d.out;
  const uint32_t tx = static_cast<uint32_t>(static_cast<uint64_t>(x) * c.width / d.w);
  const uint32_t ty = static_cast<uint32_t>(static_cast<uint64_t>(y) * c.height / d.h);
  if (tx < c.width && ty < c.height) c.gray[static_cast<size_t>(ty) * c.width + tx] = gray;
}

// --- PNG (pngle) ---
void pngInit(pngle_t* p, uint32_t w, uint32_t h) {
  Decode& d = *static_cast<Decode*>(pngle_get_user_data(p));
  d.w = w;
  d.h = h;
  uint32_t tw, th;
  targetSize(w, h, d.minW, d.minH, &tw, &th);
  d.out->width = static_cast<uint16_t>(std::min<uint32_t>(tw, 65535));
  d.out->height = static_cast<uint16_t>(std::min<uint32_t>(th, 65535));
  d.out->gray.assign(static_cast<size_t>(d.out->width) * d.out->height, 255);
}

void pngDraw(pngle_t* p, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t rgba[4]) {
  Decode& d = *static_cast<Decode*>(pngle_get_user_data(p));
  if (d.out->gray.empty()) return;
  const uint32_t lum = (rgba[0] * 30u + rgba[1] * 59u + rgba[2] * 11u) / 100u;
  const uint8_t gray = static_cast<uint8_t>((lum * rgba[3] + 255u * (255u - rgba[3])) / 255u);  // on white
  for (uint32_t dy = 0; dy < h; ++dy)
    for (uint32_t dx = 0; dx < w; ++dx) put(d, x + dx, y + dy, gray);
}

bool loadPng(const std::vector<uint8_t>& data, Decode& d) {
  pngle_t* p = pngle_new();
  if (!p) return false;
  pngle_set_user_data(p, &d);
  pngle_set_init_callback(p, pngInit);
  pngle_set_draw_callback(p, pngDraw);
  size_t at = 0;
  bool ok = true;
  while (at < data.size()) {
    const int used = pngle_feed(p, data.data() + at, std::min<size_t>(16384, data.size() - at));
    if (used < 0) {
      ok = false;
      break;
    }
    if (used == 0) break;
    at += static_cast<size_t>(used);
  }
  pngle_destroy(p);
  return ok && !d.out->gray.empty();
}

// --- JPEG (TJpgDec, 8-bit gray output) ---
size_t jpgIn(JDEC* jd, uint8_t* buf, size_t n) {
  Decode& d = *static_cast<Decode*>(jd->device);
  const size_t left = d.data->size() - d.pos;
  if (n > left) n = left;
  if (buf) std::memcpy(buf, d.data->data() + d.pos, n);
  d.pos += n;
  return n;
}

int jpgOut(JDEC* jd, void* bitmap, JRECT* r) {
  Decode& d = *static_cast<Decode*>(jd->device);
  const uint8_t* px = static_cast<const uint8_t*>(bitmap);
  for (uint32_t y = r->top; y <= r->bottom; ++y)
    for (uint32_t x = r->left; x <= r->right; ++x) put(d, x, y, *px++);
  return 1;
}

bool loadJpeg(const std::vector<uint8_t>& data, Decode& d) {
  std::vector<uint8_t> pool(16384);
  JDEC jd;
  d.data = &data;
  d.pos = 0;
  if (jd_prepare(&jd, jpgIn, pool.data(), pool.size(), &d) != JDR_OK) return false;
  uint32_t tw, th;
  targetSize(jd.width, jd.height, d.minW, d.minH, &tw, &th);
  // Decode at the smallest of 1/1, 1/2, 1/4, 1/8 that's still at least the target size.
  uint8_t scale = 0;
  while (scale < 3 && (jd.width >> (scale + 1)) >= tw && (jd.height >> (scale + 1)) >= th) ++scale;
  d.w = std::max<uint32_t>(1, (jd.width + (1u << scale) - 1) >> scale);
  d.h = std::max<uint32_t>(1, (jd.height + (1u << scale) - 1) >> scale);
  d.out->width = static_cast<uint16_t>(tw);
  d.out->height = static_cast<uint16_t>(th);
  d.out->gray.assign(static_cast<size_t>(tw) * th, 255);
  return jd_decomp(&jd, jpgOut, scale) == JDR_OK;
}

}  // namespace

bool loadPicture(const std::string& path, int minW, int minH, Cover* out) {
  std::vector<uint8_t> data;
  if (!readWhole(path, &data)) return false;
  Decode d;
  d.out = out;
  d.minW = minW;
  d.minH = minH;
  out->gray.clear();
  const std::string ext = lowerExt(path);
  if (ext == "png") return loadPng(data, d);
  if (ext == "jpg" || ext == "jpeg") return loadJpeg(data, d);
  return false;
}

std::vector<std::string> picturesIn(const std::vector<std::string>& folders) {
  std::vector<std::string> out;
  for (const std::string& folder : folders) {
    DIR* dir = opendir(folder.c_str());
    if (!dir) continue;
    while (dirent* e = readdir(dir)) {
      const std::string name = e->d_name;
      if (name.empty() || name[0] == '.') continue;
      const std::string ext = lowerExt(name);
      if (ext == "png" || ext == "jpg" || ext == "jpeg") out.push_back(folder + "/" + name);
    }
    closedir(dir);
  }
  std::sort(out.begin(), out.end());
  return out;
}

}  // namespace cindro3
