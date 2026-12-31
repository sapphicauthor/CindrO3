// Reader tests, on the test books from ./build.sh books (never real books):
//   - every page can be reached going forward, and the same pages going backward
//   - the reading position survives a text size change (same text, different page number)
//   - reopening a book uses its saved pages and lands on the same page
//   - a page is drawn (saved as a picture for a look)
//
//   out/test_reader BOOKS_DIR FONT_DIR HYPHENATION OUT_DIR
#include <cstdio>
#include <cstring>
#include <string>

#include "../src/reader.h"
#include "../src/covers.h"

namespace {

int failures = 0;
#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      ++failures;                                                       \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);       \
    }                                                                   \
  } while (0)

cindro3::PageStyle style(cindro3::BookFonts& fonts, uint16_t px) {
  cindro3::PageStyle s;
  s.width = 1272;
  s.height = 1696;
  s.marginLeft = s.marginRight = 64;
  s.marginTop = 60;
  s.marginBottom = 110;
  s.textPx = px;
  s.fonts = &fonts;
  return s;
}

void savePicture(const std::string& path, const std::vector<uint8_t>& buffer, int w, int h) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return;
  std::fprintf(f, "P5\n%d %d\n255\n", w, h);
  const int rowBytes = (w + 7) / 8;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      std::fputc((buffer[y * rowBytes + x / 8] >> (7 - x % 8)) & 1 ? 255 : 0, f);
    }
  }
  std::fclose(f);
}

void testBook(const std::string& path, cindro3::BookFonts& fonts, const std::string& hyphenation,
              const std::string& outDir) {
  const std::string name = path.substr(path.rfind('/') + 1);
  cindro3::Reader reader;
  CHECK(reader.loadHyphenation(hyphenation));
  std::string why;
  CHECK(reader.open(path, outDir + "/reader-data", &why));
  if (!reader.isOpen()) {
    std::printf("%s: %s\n", name.c_str(), why.c_str());
    return;
  }
  reader.setStyle(style(fonts, 46));
  CHECK(reader.goTo({}));

  // Forward to the end, then back to the start.
  int forward = 1;
  while (reader.next()) ++forward;
  CHECK(reader.atEnd());
  CHECK(reader.progress() > 0.9);
  int backward = 1;
  while (reader.previous()) ++backward;
  CHECK(forward == backward);
  CHECK(reader.position().chapter == 0 || reader.pagesInChapter() > 0);

  // A page in the middle: the position survives a bigger text size.
  for (int i = 0; i < forward / 2; ++i) reader.next();
  const cindro3::ReadingPosition middle = reader.position();
  const int pageBefore = reader.page();
  reader.setStyle(style(fonts, 64));
  const cindro3::ReadingPosition after = reader.position();
  CHECK(after.chapter == middle.chapter);
  CHECK(after.character <= middle.character);
  if (reader.next()) {  // the next page starts after the remembered place (or it's a new chapter)
    CHECK(reader.position().chapter != middle.chapter || reader.position().character > middle.character);
    reader.previous();
  }

  // Table of contents: entries point at real chapters, with a reachable title.
  const int tocN = reader.tocCount();
  for (int i = 0; i < tocN; ++i) {
    std::string title;
    int chapter = -1, depth = -1;
    CHECK(reader.tocEntry(i, &title, &chapter, &depth));
    CHECK(chapter >= -1);  // -1 = a TOC entry whose target isn't a chapter
    CHECK(depth >= 0);
  }
  CHECK(!reader.tocEntry(tocN, nullptr, nullptr, nullptr));  // out of range

  // Draw it.
  std::vector<uint8_t> screen(static_cast<size_t>((1272 + 7) / 8) * 1696, 0xFF);
  reader.draw(screen.data(), 1272, 1696, (1272 + 7) / 8);
  size_t ink = 0;
  for (uint8_t b : screen) ink += static_cast<size_t>(8 - __builtin_popcount(b));
  CHECK(ink > 1000);
  savePicture(outDir + "/reader-" + name + ".pgm", screen, 1272, 1696);

  // Reopen: the saved pages are used, and the same place comes back.
  cindro3::Reader again;
  again.loadHyphenation(hyphenation);  // the same settings, so the same pages
  CHECK(again.open(path, outDir + "/reader-data", &why));
  again.setStyle(style(fonts, 64));
  CHECK(again.goTo(after));
  CHECK(again.position().chapter == after.chapter && again.position().character == after.character);
  if (again.position().character != after.character) {
    std::printf("  reopened at %d/%u (page %d of %d), wanted %d/%u (page %d of %d)\n", again.position().chapter,
                again.position().character, again.page(), again.pagesInChapter(), after.chapter, after.character,
                reader.page(), reader.pagesInChapter());
  }

  std::printf("reader: %s: %d pages, \"%s\", middle page %d -> %d at a bigger size%s\n", name.c_str(), forward,
              reader.chapterTitle().c_str(), pageBefore + 1, reader.page() + 1,
              reader.problem().empty() ? "" : (" (" + reader.problem() + ")").c_str());
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 5) {
    std::fprintf(stderr, "usage: %s BOOKS_DIR FONT_DIR HYPHENATION OUT_DIR\n", argv[0]);
    return 2;
  }
  const std::string books = argv[1], fontDir = argv[2], hyphenation = argv[3], out = argv[4];
  cindro3::FontFamily ubuntu;
  ubuntu.name = "Ubuntu";
  ubuntu.faces.push_back({fontDir + "/Ubuntu-Regular.ttf", "Regular", false, false, false});
  ubuntu.faces.push_back({fontDir + "/Ubuntu-Bold.ttf", "Bold", true, false, false});
  cindro3::BookFonts fonts;
  CHECK(fonts.load(ubuntu, fontDir + "/NotoSans-Regular.ttf"));
  for (const char* book : {"minimal.epub", "omnibus.epub", "notes.txt"}) testBook(books + "/" + book, fonts, hyphenation, out);

  {  // Covers and pictures: pure white stays white and pure black stays black (no dither dots).
    cindro3::Cover c;
    c.width = 8;
    c.height = 4;
    c.gray.assign(32, 255);
    uint8_t buffer[4] = {0, 0, 0, 0};  // 8 x 4, one byte a row
    cindro3::drawGray(buffer, 8, 4, 1, c, 0, 0);
    CHECK(buffer[0] == 0xFF && buffer[1] == 0xFF && buffer[2] == 0xFF && buffer[3] == 0xFF);
    c.gray.assign(32, 0);
    cindro3::drawGray(buffer, 8, 4, 1, c, 0, 0);
    CHECK(buffer[0] == 0 && buffer[1] == 0 && buffer[2] == 0 && buffer[3] == 0);
  }
  // A book's type ignores the case of its extension (the File Browser lists Story.Txt too).
  CHECK(cindro3::fileExtension("/b/Story.Txt") == "txt");
  CHECK(cindro3::fileExtension("/b/Fic.EPUB") == "epub");
  CHECK(cindro3::fileExtension("/b.d/noext").empty());
  std::printf(failures ? "reader: %d checks FAILED\n" : "reader: all tests passed\n", failures);
  return failures ? 1 : 0;
}
