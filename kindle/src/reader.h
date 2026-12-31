// The reader: opens a book, lays out its pages, turns them and draws them.
//
// Built on the FreeInk SDK's book engine (FreeInkBook), the same way it's meant to be used:
//   1. The first time a book is opened, its index (chapters, table of contents, styles) is built
//      and saved: BookCatalog, "catalog.fibc" in the book's cache folder.
//   2. Each chapter is laid out into pages once and saved (ChapterLayout + PageCache). Turning a
//      page is then just reading one small record; changing the text size or font lays the
//      chapter out again, into a new cache file, keeping the old one.
//   3. Pages are drawn straight into the screen (PageRenderer), text and pictures.
//
// The reading position is a chapter plus a character offset inside it, not a page number, so it
// lands on the right page even after the text size changes.
//
// .epub and .txt books. The cache lives in DATA/cache/<book id>/ (book_storage.h).
#pragma once

#include <BookCatalog.h>
#include <cache/PageCache.h>
#include <css/Css.h>
#include <layout/ChapterLayout.h>
#include <render/PageRenderer.h>
#include <text/Hyphenator.h>

#include <memory>
#include <string>
#include <vector>

#include "book_storage.h"
#include "font_library.h"

namespace cindro3 {

// A font family for books: regular, bold, italic and bold italic (each only if it exists; the
// engine makes bold from regular when there's no bold face), plus CindrO3's Noto Sans for any
// character the family doesn't have.
class BookFonts {
 public:
  bool load(const FontFamily& family, const std::string& fallbackPath);
  freeink::font::FontChain& chain() { return chain_; }
  uint32_t fingerprint() const { return fingerprint_; }  // changes when the fonts change
  const std::string& name() const { return name_; }

 private:
  struct Face {
    std::vector<uint8_t> data;
    std::vector<uint8_t> arenaMemory;
    freeink::font::Arena arena;
    freeink::font::TtfFont ttf;
  };
  bool add(const std::string& path, uint8_t style);

  std::vector<std::unique_ptr<Face>> faces_;
  freeink::font::FontChain chain_;
  uint32_t fingerprint_ = 2166136261u;
  std::string name_;
};

struct ReadingPosition {
  int chapter = 0;          // spine index (reading order)
  uint32_t character = 0;   // character offset inside the chapter
};

// How pages are laid out: the page size, margins, text size and font.
struct PageStyle {
  int16_t width = 0, height = 0;                  // the whole screen
  int16_t marginLeft = 0, marginRight = 0, marginTop = 0, marginBottom = 0;
  uint16_t textPx = 40;
  uint16_t lineSpacingPct = 100;  // line height (100 = the book engine's normal, as CrossPoint)
  uint8_t align = 4;              // body text where the book doesn't say: 1 left, 2 right, 3 center, 4 justify
  // The book's own formatting (true), or printed-book paragraphs (false: the book's CSS is set
  // aside for no gaps between paragraphs and an indented first line, as Kindle books).
  bool bookStyle = true;
  bool hyphenate = true;  // break long words at line ends (when hyphenation patterns are loaded)
  uint16_t paragraphSpacingPct = 100;  // space between paragraphs (100 = the book's own, 0 = none)
  bool embeddedStyles = true;          // the chapters' own <style> blocks
  uint8_t images = 0;                  // pictures: 0 show, 1 an outlined placeholder, 2 hidden (space kept)
  BookFonts* fonts = nullptr;
};

class Reader {
 public:
  Reader();
  ~Reader();

  // Word-breaking patterns for hyphenation (a .fibh file, made from TeX's patterns by the SDK's
  // tools/hyphc.py). Without them, lines just don't hyphenate.
  bool loadHyphenation(const std::string& path);

  // Opens a book. `dataDir` holds the cache. On failure `why` gets a short reason to show.
  bool open(const std::string& path, const std::string& dataDir, std::string* why);
  void close();
  bool isOpen() const { return open_; }

  const std::string& path() const { return path_; }
  const std::string& bookId() const { return id_; }
  std::string title() const;
  std::string author() const;

  // A new page style lays the current chapter out again, keeping the position.
  void setStyle(const PageStyle& style);

  // Goes to the page holding `position`. Returns false if the book couldn't be laid out.
  bool goTo(ReadingPosition position);
  // Jumps to a place in the whole book, 0..1 (the reader menu's progress track).
  bool goToFraction(double fraction);
  bool next();      // false at the end of the book
  bool previous();  // false at the start
  bool nextChapter();
  bool previousChapter();

  ReadingPosition position() const;
  // Where the next page starts (this page holds characters position().character up to this), in
  // the same chapter; UINT32_MAX on a chapter's last page.
  uint32_t pageEndCharacter() const;
  int page() const { return page_; }  // in this chapter, from 0
  int pagesInChapter() const;
  double progress() const;            // 0..1 through the whole book
  double chapterShare() const;        // how much of the book this chapter is (0..1), for estimates
  std::string chapterTitle() const;
  bool atEnd() const;

  // Table of contents. `tocCount` is 0 for a plain-text book or one without a TOC. `tocEntry` fills
  // the title, the chapter (spine index) to jump to, and the nesting depth (0 = top level).
  int tocCount() const;
  bool tocEntry(int index, std::string* title, int* chapter, int* depth) const;

  // The links on the page last drawn (an <a href> in the book: footnotes, notes, the contents
  // page...), in page pixels. `target` is the chapter's file ("" = this chapter), `fragment` the
  // anchor id.
  struct Link {
    std::string target, fragment;
    int16_t x = 0, y = 0, width = 0, height = 0;
  };
  const std::vector<Link>& links() const { return links_; }
  // The pictures on the current page (where they were drawn), for a tap to see one full screen.
  struct Picture {
    std::string href;
    int16_t x = 0, y = 0, width = 0, height = 0;
  };
  const std::vector<Picture>& pictures() const { return pictures_; }
  // Draws picture `index` of the current page as big as fits a `width` x `height` screen, centred on
  // white. False if there's no such picture or it can't be drawn.
  bool drawPictureFull(size_t index, uint8_t* buffer, int16_t width, int16_t height, int16_t rowBytes);
  // The first words on the current page (about `maxChars` long, ending at a word), for a bookmark.
  std::string pageWords(size_t maxChars);
  // Goes where a link points (inside this book). False if it points outside the book.
  bool follow(const Link& link);

  // Draws the current page into a 1-bit screen buffer (set bit = white).
  void draw(uint8_t* buffer, int16_t width, int16_t height, int16_t rowBytes);

  // The last problem, for the log ("" when fine).
  const std::string& problem() const { return problem_; }

 private:
  void drawPicturePlaceholders(const freeink::book::Page& page, const freeink::book::FrameTarget& target);
  std::vector<Link> links_;
  std::vector<Picture> pictures_;
  std::vector<uint8_t> indentSheetMemory_;
  freeink::book::CssStylesheet indentSheet_;  // the "Indented" paragraph style (see PageStyle::bookStyle)
  bool loadChapter(int chapter);
  void returnTo(int chapter, int page);
  bool buildChapter(int chapter, const char* cacheName, uint32_t hash);
  freeink::book::LayoutParams layoutParams() const;
  int chapterCount() const;

  bool open_ = false;
  bool plainText_ = false;
  std::string path_, id_, problem_;
  PageStyle style_;

  FileBookSource source_;
  FolderCacheStorage cache_;
  freeink::book::BookCatalog catalog_;
  freeink::book::Hyphenator hyphenator_;
  std::vector<uint8_t> hyphenData_;

  // Working memory (the book engine never allocates by itself). The Kindle has plenty.
  std::vector<uint8_t> bookMemory_, scratchMemory_, parseMemory_, chapterMemory_, pageMemory_;
  freeink::book::Arena bookArena_, scratch_, parse_, chapterArena_, pageArena_;

  int chapter_ = -1;  // loaded chapter
  int page_ = 0;
  freeink::book::PageCacheReader pages_;
  bool pagesOpen_ = false;
};

}  // namespace cindro3
