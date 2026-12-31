// Book covers (see covers.h).
#include "covers.h"

#include <BookCatalog.h>
#include <epub/ImageProbe.h>
#include <render/ImageRenderer.h>

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "book_storage.h"
#include "settings.h"

namespace cindro3 {

namespace fb = freeink::book;

namespace {

uint32_t fnv(uint32_t hash, const std::string& text) {
  for (unsigned char c : text) hash = (hash ^ c) * 16777619u;
  return hash;
}

// Hands the cover picture to the image decoder whatever name it asks for.
class OneEntryZip final : public fb::ZipCatalog {
 public:
  explicit OneEntryZip(const fb::ZipEntry& entry) : entry_(entry) {}
  const fb::ZipEntry* find(const char*) const override { return &entry_; }
  const fb::ZipEntry* findByHash(uint32_t) const override { return &entry_; }

 private:
  fb::ZipEntry entry_;
};

struct RowSink {
  Cover* cover;
};

bool takeRow(void* user, uint16_t y, const uint8_t* gray, uint16_t width) {
  Cover& c = *static_cast<RowSink*>(user)->cover;
  if (y < c.height) std::memcpy(&c.gray[static_cast<size_t>(y) * c.width], gray, std::min(width, c.width));
  return true;
}

// Copies `from` into `out` at w x h (its own size or bigger), each pixel blended from the four nearest,
// so a small cover looks soft rather than blocky.
void enlarge(const Cover& from, uint16_t w, uint16_t h, Cover* out) {
  out->width = w;
  out->height = h;
  if (from.width == w && from.height == h) {
    out->gray = from.gray;
    return;
  }
  out->gray.resize(static_cast<size_t>(w) * h);
  const auto place = [](int at, int size, int fromSize, int* i, int* part) {  // 1/256ths of a pixel
    const int v = std::max(0, static_cast<int>((2LL * at + 1) * fromSize * 128 / size) - 128);
    *i = std::min(v >> 8, fromSize - 1);
    *part = v & 255;
  };
  std::vector<int> xi(w), xp(w);
  for (int x = 0; x < w; ++x) place(x, w, from.width, &xi[static_cast<size_t>(x)], &xp[static_cast<size_t>(x)]);
  for (int y = 0; y < h; ++y) {
    int yi = 0, yp = 0;
    place(y, h, from.height, &yi, &yp);
    const uint8_t* a = &from.gray[static_cast<size_t>(yi) * from.width];
    const uint8_t* b = &from.gray[static_cast<size_t>(std::min(yi + 1, from.height - 1)) * from.width];
    uint8_t* to = &out->gray[static_cast<size_t>(y) * w];
    for (int x = 0; x < w; ++x) {
      const int l = xi[static_cast<size_t>(x)], r = std::min(l + 1, from.width - 1), p = xp[static_cast<size_t>(x)];
      const int top = a[l] * (256 - p) + a[r] * p, bottom = b[l] * (256 - p) + b[r] * p;
      to[x] = static_cast<uint8_t>((top * (256 - yp) + bottom * yp + 32768) >> 16);
    }
  }
}

bool readPgm(const std::string& path, Cover* out) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return false;
  int w = 0, h = 0, max = 0;
  const bool ok = std::fscanf(f, "P5 %d %d %d", &w, &h, &max) == 3 && w > 0 && h > 0 && w < 4096 && h < 4096 &&
                  std::fgetc(f) != EOF;
  if (ok) {
    out->width = static_cast<uint16_t>(w);
    out->height = static_cast<uint16_t>(h);
    out->gray.resize(static_cast<size_t>(w) * h);
  }
  const bool read = ok && std::fread(out->gray.data(), 1, out->gray.size(), f) == out->gray.size();
  std::fclose(f);
  return read;
}

void writePgm(const std::string& path, const Cover& c) {
  const std::string temp = path + ".tmp";
  FILE* f = std::fopen(temp.c_str(), "wb");
  if (!f) return;
  std::fprintf(f, "P5\n%d %d\n255\n", c.width, c.height);
  const bool ok = std::fwrite(c.gray.data(), 1, c.gray.size(), f) == c.gray.size();
  if (std::fclose(f) == 0 && ok) std::rename(temp.c_str(), path.c_str());
}

}  // namespace

std::string bookIdFor(const std::string& path) {
  struct stat st;
  const uint64_t size = stat(path.c_str(), &st) == 0 ? static_cast<uint64_t>(st.st_size) : 0;
  char id[16];
  std::snprintf(id, sizeof(id), "%08x", fnv(fnv(2166136261u, path), std::to_string(size)));
  return id;
}

std::string fileExtension(const std::string& path) {
  const size_t dot = path.rfind('.'), slash = path.rfind('/');
  if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
  std::string ext = path.substr(dot + 1);
  for (char& c : ext) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  return ext;
}

bool loadCover(const std::string& bookPath, const std::string& dataDir, uint16_t maxWidth, uint16_t height,
               Cover* out) {
  const std::string id = bookIdFor(bookPath);
  const std::string folder = dataDir + "/cache/" + id;
  const std::string info = dataDir + "/books/" + id + ".cfg";
  SettingsFile meta;
  meta.load(info);
  out->title = meta.get("title");
  out->author = meta.get("author");
  char name[64];
  std::snprintf(name, sizeof(name), "/art-%dx%d.pgm", maxWidth, height);
  if (readPgm(folder + name, out)) return true;
  if (meta.get("no_cover") == "1") return false;  // looked before: there isn't one

  // Open the book's index (built and saved the first time, and shared with the reader).
  if (fileExtension(bookPath) != "epub") return false;
  FileBookSource source;
  if (!source.open(bookPath)) return false;
  FolderCacheStorage cache;
  cache.setFolder(folder);
  std::vector<uint8_t> bookMem(2u << 20), scratchMem(8u << 20), parseMem(1u << 20);
  fb::Arena bookArena(bookMem.data(), bookMem.size()), scratch(scratchMem.data(), scratchMem.size()),
      parse(parseMem.data(), parseMem.size());
  fb::BookCatalog catalog;
  fb::BookStatus status = catalog.open(source, cache, bookArena, scratch);
  if (status != fb::BookStatus::Ok) {
    bookArena.reset();
    scratch.reset();
    status = fb::BookCatalog::build(source, cache, scratch, &parse);
    scratch.reset();
    if (status == fb::BookStatus::Ok) status = catalog.open(source, cache, bookArena, scratch);
  }
  if (status != fb::BookStatus::Ok) return false;

  // Remember the title and author for the carousel.
  const char* title = catalog.metadata().title;
  const char* author = catalog.metadata().author;
  out->title = title && title[0] ? title : out->title;
  out->author = author && author[0] ? author : out->author;
  meta.set("title", out->title);
  meta.set("author", out->author);
  meta.set("source", bookPath);  // whose record this is, so deleting the book finds it (main.cpp)

  fb::ZipEntry entry{};
  fb::ImageInfo image;
  scratch.reset();
  if (!catalog.coverEntry(&entry) || fb::probeImage(source, entry, scratch, &image) != fb::BookStatus::Ok ||
      image.kind == fb::ImageInfo::Kind::Unknown || image.width == 0 || image.height == 0) {
    meta.set("no_cover", "1");
    makeFolders(dataDir + "/books");
    meta.save(info);
    return false;
  }
  // Before 0.32.7 a cover smaller than the space only filled its corner, and was kept like that
  // (cover-WxH.pgm): those go.
  if (DIR* dir = opendir(folder.c_str())) {
    std::vector<std::string> old;
    while (const dirent* f = readdir(dir))
      if (std::strncmp(f->d_name, "cover-", 6) == 0 && fileExtension(f->d_name) == "pgm") old.push_back(f->d_name);
    closedir(dir);
    for (const std::string& f : old) std::remove((folder + "/" + f).c_str());
  }
  // Fit the shape inside maxWidth x height.
  uint32_t w = static_cast<uint32_t>(image.width) * height / image.height, h = height;
  if (w > maxWidth) {
    w = maxWidth;
    h = static_cast<uint32_t>(image.height) * maxWidth / image.width;
  }
  w = w ? w : 1;
  h = h ? h : 1;
  // The book engine shrinks a picture but can't enlarge one, so it draws a small cover at its own size
  // and enlarge() does the rest.
  Cover drawnAt;
  drawnAt.width = static_cast<uint16_t>(std::min<uint32_t>(w, image.width));
  drawnAt.height = static_cast<uint16_t>(std::min<uint32_t>(h, image.height));
  drawnAt.gray.assign(static_cast<size_t>(drawnAt.width) * drawnAt.height, 255);
  OneEntryZip zip(entry);
  fb::PageImage placed{"cover", 0, 0, drawnAt.width, drawnAt.height};
  RowSink sink{&drawnAt};
  scratch.reset();
  const fb::BookStatus drawn = fb::ImageRenderer::render(source, zip, placed, scratch, takeRow, &sink);
  if (drawn != fb::BookStatus::Ok) {
    // A picture the renderer can't draw won't draw next time either: remember that, so the book
    // isn't opened and decoded again at every start. Only for failures that last (memory or a read
    // failing while the Kindle is busy can pass).
    if (drawn == fb::BookStatus::Unsupported || drawn == fb::BookStatus::ParseError ||
        drawn == fb::BookStatus::NotFound) {
      meta.set("no_cover", "1");
      makeFolders(dataDir + "/books");
      meta.save(info);
    }
    return false;
  }
  enlarge(drawnAt, static_cast<uint16_t>(w), static_cast<uint16_t>(h), out);
  writePgm(folder + name, *out);
  makeFolders(dataDir + "/books");
  meta.save(info);
  return true;
}

void drawGray(uint8_t* buffer, int bufferWidth, int bufferHeight, int rowBytes, const Cover& cover, int x, int y, int left,
              int right) {
  left = std::max(left, 0);
  right = std::min(right, bufferWidth);
  // 4 x 4 ordered (Bayer) dither: even grays become a fine, steady pattern on e-ink.
  static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  for (int row = 0; row < cover.height; ++row) {
    const int sy = y + row;
    if (sy < 0 || sy >= bufferHeight) continue;
    uint8_t* line = buffer + static_cast<size_t>(sy) * rowBytes;
    const uint8_t* gray = &cover.gray[static_cast<size_t>(row) * cover.width];
    for (int col = 0; col < cover.width; ++col) {
      const int sx = x + col;
      if (sx < left || sx >= right) continue;
      // Thresholds 8, 24 .. 248: pure white (255) is always white and pure black (0) always black.
      const bool white = gray[col] > bayer[sy & 3][sx & 3] * 16 + 8;
      const uint8_t bit = static_cast<uint8_t>(0x80 >> (sx & 7));
      if (white) line[sx >> 3] |= bit;
      else line[sx >> 3] &= static_cast<uint8_t>(~bit);
    }
  }
}

}  // namespace cindro3
