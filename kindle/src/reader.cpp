// The reader (see reader.h).
#include "reader.h"

#include <epub/ImageProbe.h>
#include <vector>
#include <cmath>
#include <render/ImageRenderer.h>

#include <algorithm>

#include <epub/ZipCatalog.h>

#include "covers.h"

#include <cstdio>
#include <cstring>

namespace cindro3 {

namespace fb = freeink::book;
namespace ff = freeink::font;

namespace {

uint32_t fnv(uint32_t hash, const std::string& text) {
  for (unsigned char c : text) hash = (hash ^ c) * 16777619u;
  return hash;
}

bool readWhole(const std::string& path, std::vector<uint8_t>& out, size_t limit) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return false;
  std::fseek(f, 0, SEEK_END);
  const long size = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  if (size <= 0 || static_cast<size_t>(size) > limit) {
    std::fclose(f);
    return false;
  }
  out.resize(static_cast<size_t>(size));
  const bool ok = std::fread(out.data(), 1, out.size(), f) == out.size();
  std::fclose(f);
  return ok;
}

std::string fileTitle(const std::string& path) {
  std::string name = path.substr(path.rfind('/') + 1);
  return name.substr(0, name.rfind('.'));
}

}  // namespace

// --- BookFonts ---------------------------------------------------------------------------------

bool BookFonts::add(const std::string& path, uint8_t style) {
  std::unique_ptr<Face> face(new Face());
  if (!readWhole(path, face->data, 32u * 1024 * 1024)) return false;
  face->arenaMemory.resize(1024 * 1024);  // glyph and spacing caches for this face
  face->arena.init(face->arenaMemory.data(), face->arenaMemory.size());
  face->ttf.setEmSizing(true);
  if (!face->ttf.init(face->data.data(), static_cast<uint32_t>(face->data.size()), face->arena)) return false;
  if (!chain_.add(&face->ttf, style)) return false;
  fingerprint_ = fnv(fingerprint_, path + "#" + std::to_string(style));
  faces_.push_back(std::move(face));
  return true;
}

bool BookFonts::load(const FontFamily& family, const std::string& fallbackPath) {
  name_ = family.name;
  const FontFace* regular = family.regular();
  if (!regular || !add(regular->path, ff::StyleNone)) return false;
  const FontFace* bold = family.bold();
  if (bold && bold != regular) add(bold->path, ff::StyleBold);
  if (const FontFace* italic = family.italic()) add(italic->path, ff::StyleItalic);
  if (const FontFace* both = family.boldItalic()) add(both->path, ff::StyleBold | ff::StyleItalic);
  if (!fallbackPath.empty() && fallbackPath != regular->path) add(fallbackPath, ff::StyleNone);
  return true;
}

// --- Reader ------------------------------------------------------------------------------------

Reader::Reader()
    : bookMemory_(4u << 20),
      scratchMemory_(16u << 20),
      parseMemory_(2u << 20),
      chapterMemory_(2u << 20),
      pageMemory_(4u << 20),
      bookArena_(bookMemory_.data(), bookMemory_.size()),
      scratch_(scratchMemory_.data(), scratchMemory_.size()),
      parse_(parseMemory_.data(), parseMemory_.size()),
      chapterArena_(chapterMemory_.data(), chapterMemory_.size()),
      pageArena_(pageMemory_.data(), pageMemory_.size()) {
  // The "Indented" paragraph style: no gap between paragraphs, the first line indented, as printed
  // fiction and Kindle books. (Headings keep their own spacing.)
  static const char kIndented[] =
      "p, div { margin-top: 0; margin-bottom: 0; text-indent: 1.4em; }\n"
      "h1, h2, h3, h4, h5, h6 { text-indent: 0; }\n";
  indentSheetMemory_.resize(32 * 1024);
  fb::Arena arena(indentSheetMemory_.data(), indentSheetMemory_.size());
  fb::CssStylesheetBuilder builder;
  if (builder.begin(arena)) {
    builder.addText(kIndented, sizeof(kIndented) - 1);
    indentSheet_ = builder.finish();
  }
}

Reader::~Reader() { close(); }

bool Reader::loadHyphenation(const std::string& path) {
  if (!readWhole(path, hyphenData_, 8u * 1024 * 1024)) return false;
  return hyphenator_.init(hyphenData_.data(), static_cast<uint32_t>(hyphenData_.size()));
}

bool Reader::open(const std::string& path, const std::string& dataDir, std::string* why) {
  close();
  if (!source_.open(path)) {
    *why = "This book can't be read.";
    return false;
  }
  path_ = path;
  id_ = bookIdFor(path);  // the same id the covers use (covers.h)
  cache_.setFolder(dataDir + "/cache/" + id_);
  plainText_ = fileExtension(path) == "txt";
  if (!plainText_) {
    bookArena_.reset();
    scratch_.reset();
    fb::BookStatus status = catalog_.open(source_, cache_, bookArena_, scratch_);
    if (status != fb::BookStatus::Ok) {
      // First time (or the file changed): build the book's index, then open it.
      bookArena_.reset();
      scratch_.reset();
      parse_.reset();
      status = fb::BookCatalog::build(source_, cache_, scratch_, &parse_);
      scratch_.reset();
      parse_.reset();
      if (status == fb::BookStatus::Ok) status = catalog_.open(source_, cache_, bookArena_, scratch_);
    }
    if (status != fb::BookStatus::Ok) {
      problem_ = fb::bookStatusName(status);
      *why = status == fb::BookStatus::Encrypted ? "This book has DRM, so it can't be opened here."
                                                  : "This book can't be opened (" + problem_ + ").";
      source_.close();
      return false;
    }
  }
  open_ = true;
  chapter_ = -1;
  page_ = 0;
  std::fprintf(stderr, "reader: opened book %s (%d chapters)\n", id_.c_str(), chapterCount());
  return true;
}

void Reader::close() {
  open_ = false;
  pagesOpen_ = false;
  chapter_ = -1;
  source_.close();
}

std::string Reader::title() const {
  if (!plainText_ && open_ && catalog_.metadata().title && catalog_.metadata().title[0]) {
    return catalog_.metadata().title;
  }
  return fileTitle(path_);
}

std::string Reader::author() const {
  return !plainText_ && open_ && catalog_.metadata().author ? catalog_.metadata().author : "";
}

int Reader::chapterCount() const { return plainText_ ? 1 : static_cast<int>(catalog_.spineCount()); }

fb::LayoutParams Reader::layoutParams() const {
  fb::LayoutParams p;
  p.pageWidth = style_.width;
  p.pageHeight = style_.height;
  p.marginLeft = style_.marginLeft;
  p.marginRight = style_.marginRight;
  p.marginTop = style_.marginTop;
  p.marginBottom = style_.marginBottom;
  p.baseSizePx = style_.textPx;
  const char* language = plainText_ ? "" : catalog_.metadata().language;
  p.language = language && language[0] ? language : "en";
  p.font = &style_.fonts->chain();
  p.defaultAlign = style_.align >= 1 && style_.align <= 4 ? static_cast<fb::TextAlign>(style_.align) : fb::TextAlign::Justify;
  p.lineSpacingPct = style_.lineSpacingPct;
  p.paragraphSpacingPct = style_.paragraphSpacingPct;
  p.embeddedStyles = style_.embeddedStyles;
  p.stylesheet = plainText_ ? nullptr : catalog_.stylesheet();
  if (!style_.bookStyle && !plainText_ && indentSheet_.ruleCount > 0) {
    p.stylesheet = &indentSheet_;  // our paragraphs instead of the book's
    p.embeddedStyles = false;      // and not the chapters' own <style> blocks either
    p.skipBlankParagraphs = true;  // and blank lines typed as empty paragraphs go too
  }
  p.hyphenator = style_.hyphenate && hyphenator_.ready() ? &hyphenator_ : nullptr;
  return p;
}

void Reader::setStyle(const PageStyle& style) {
  const bool relayout = open_ && chapter_ >= 0;
  const ReadingPosition at = relayout ? position() : ReadingPosition{};
  style_ = style;
  if (relayout) {
    chapter_ = -1;
    goTo(at);
  }
}

bool Reader::buildChapter(int chapter, const char* cacheName, uint32_t hash) {
  const fb::LayoutParams params = layoutParams();
  scratch_.reset();
  parse_.reset();
  pageArena_.reset();
  fb::PageCacheWriter writer;
  if (!writer.begin(cache_, cacheName, hash, pageArena_)) {
    problem_ = "can't write the page cache";
    return false;
  }
  uint32_t pages = 0, chars = 0;
  fb::BookStatus status;
  if (plainText_) {
    status = fb::ChapterLayout::layoutPlainText(source_, params, scratch_, writer, &pages, &chars);
  } else {
    fb::ZipEntry entry{};
    char href[1024];
    status = catalog_.spineEntry(static_cast<size_t>(chapter), &entry);
    if (status == fb::BookStatus::Ok) status = catalog_.spineHref(static_cast<size_t>(chapter), href, sizeof(href));
    if (status == fb::BookStatus::Ok) {
      status = fb::ChapterLayout::layout(source_, catalog_.zip(), entry, href, params, scratch_, writer, &pages, &chars,
                                         &parse_);
    }
  }
  writer.setTotalChars(chars);
  const bool finished = writer.finish();
  scratch_.reset();
  parse_.reset();
  if (status != fb::BookStatus::Ok || !finished) {
    problem_ = status != fb::BookStatus::Ok ? fb::bookStatusName(status) : "can't write the page cache";
    std::fprintf(stderr, "reader: chapter %d: %s\n", chapter, problem_.c_str());
    return false;
  }
  return true;
}

bool Reader::loadChapter(int chapter) {
  if (chapter == chapter_ && pagesOpen_) return true;
  if (!open_ || !style_.fonts || chapter < 0 || chapter >= chapterCount()) return false;
  const fb::LayoutParams params = layoutParams();
  const uint32_t hash = fb::layoutGenerationHash(params, style_.fonts->fingerprint());
  char name[64];
  if (!fb::pageCacheName(static_cast<uint16_t>(chapter), hash, name, sizeof(name))) return false;
  pagesOpen_ = false;
  chapterArena_.reset();
  fb::BookStatus status = pages_.open(cache_, name, hash, chapterArena_);
  if (status != fb::BookStatus::Ok || pages_.isPartial()) {
    if (!buildChapter(chapter, name, hash)) return false;
    chapterArena_.reset();
    status = pages_.open(cache_, name, hash, chapterArena_);
    if (status != fb::BookStatus::Ok) {
      problem_ = fb::bookStatusName(status);
      return false;
    }
  }
  chapter_ = chapter;
  pagesOpen_ = true;
  page_ = 0;
  return true;
}

int Reader::pagesInChapter() const { return pagesOpen_ ? static_cast<int>(pages_.pageCount()) : 0; }

bool Reader::goTo(ReadingPosition at) {
  if (!open_) return false;
  if (at.chapter < 0 || at.chapter >= chapterCount()) at = ReadingPosition{};
  if (!loadChapter(at.chapter)) return false;
  if (pagesInChapter() == 0) return next();  // an empty chapter: on to the next one with pages
  page_ = static_cast<int>(pages_.pageForChar(at.character));
  return true;
}

bool Reader::next() {
  if (!pagesOpen_) return false;
  if (page_ + 1 < pagesInChapter()) {
    ++page_;
    return true;
  }
  return nextChapter();
}

bool Reader::previous() {
  if (!pagesOpen_) return false;
  if (page_ > 0) {
    --page_;
    return true;
  }
  const int from = chapter_;
  for (int c = chapter_ - 1; c >= 0; --c) {
    if (loadChapter(c) && pagesInChapter() > 0) {
      page_ = pagesInChapter() - 1;
      return true;
    }
  }
  returnTo(from, 0);  // nothing before with pages (a cover page that lays out to nothing): stay put
  return false;
}

bool Reader::nextChapter() {
  const int from = chapter_, fromPage = page_;
  for (int c = from + 1; c < chapterCount(); ++c) {
    if (loadChapter(c) && pagesInChapter() > 0) return true;
  }
  returnTo(from, fromPage);  // nothing after: stay put, on the same page
  return false;
}

bool Reader::previousChapter() {
  const int from = chapter_, fromPage = page_;
  for (int c = from - 1; c >= 0; --c) {
    if (loadChapter(c) && pagesInChapter() > 0) return true;
  }
  returnTo(from, fromPage);
  return false;
}

// Back to `chapter` and `page` after looking at other chapters: reloaded if another chapter is open
// now, or if a chapter failed to lay out on the way (that leaves no chapter open at all).
void Reader::returnTo(int chapter, int page) {
  if (chapter < 0) return;
  if (chapter_ != chapter || !pagesOpen_) {
    pagesOpen_ = false;
    if (!loadChapter(chapter)) return;
  }
  const int pages = pagesInChapter();
  page_ = page < 0 ? 0 : (pages > 0 && page >= pages ? pages - 1 : page);
}

bool Reader::atEnd() const { return pagesOpen_ && chapter_ == chapterCount() - 1 && page_ + 1 >= pagesInChapter(); }

ReadingPosition Reader::position() const {
  ReadingPosition at;
  at.chapter = chapter_ < 0 ? 0 : chapter_;
  at.character = pagesOpen_ ? pages_.charStart(static_cast<uint32_t>(page_)) : 0;
  return at;
}

uint32_t Reader::pageEndCharacter() const {
  if (!pagesOpen_) return 0;
  return page_ + 1 < pagesInChapter() ? pages_.charStart(static_cast<uint32_t>(page_ + 1)) : UINT32_MAX;
}

std::string Reader::pageWords(size_t maxChars) {
  if (!pagesOpen_) return "";
  pageArena_.reset();
  fb::Page page{};
  if (pages_.readPage(static_cast<uint32_t>(page_), pageArena_, &page) != fb::BookStatus::Ok) return "";
  std::string text;
  for (uint16_t i = 0; i < page.runCount && text.size() < maxChars + 40; ++i) {
    if (!text.empty() && text.back() != ' ') text += ' ';
    text.append(page.runs[i].text, page.runs[i].len);
  }
  for (char& c : text)
    if (c == '\n' || c == '\t' || c == '\r') c = ' ';
  if (text.size() > maxChars) {  // end at a word, with an ellipsis
    size_t cut = text.rfind(' ', maxChars);
    if (cut == std::string::npos || cut < maxChars / 2) cut = maxChars;
    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;  // not mid-letter
    text = text.substr(0, cut) + "\xE2\x80\xA6";
  }
  while (!text.empty() && text.front() == ' ') text.erase(0, 1);
  return text;
}

bool Reader::follow(const Link& link) {
  if (!open_) return false;
  int chapter = chapter_;
  if (!link.target.empty()) {
    if (plainText_) return false;
    chapter = catalog_.spineIndexForHref(link.target.c_str());
    if (chapter < 0) return false;  // not in this book (a web address, say)
  }
  if (!goTo({chapter, 0})) return false;
  uint32_t at = 0;
  if (!link.fragment.empty() && pages_.charForAnchor(fb::ZipCatalog::hashPath(link.fragment.c_str()), &at))
    return goTo({chapter, at});
  return true;
}

double Reader::chapterShare() const {
  if (!open_ || plainText_) return 1;
  double all = 0;
  for (int c = 0; c < chapterCount(); ++c) all += catalog_.spineSize(static_cast<size_t>(c));
  return all > 0 ? catalog_.spineSize(static_cast<size_t>(chapter_ < 0 ? 0 : chapter_)) / all : 1;
}

bool Reader::goToFraction(double fraction) {
  if (!open_) return false;
  fraction = fraction < 0 ? 0 : fraction > 1 ? 1 : fraction;
  int chapter = 0;
  double inChapter = fraction;
  if (!plainText_) {
    double all = 0;
    for (int c = 0; c < chapterCount(); ++c) all += catalog_.spineSize(static_cast<size_t>(c));
    double before = 0;
    for (int c = 0; c < chapterCount(); ++c) {
      const double size = catalog_.spineSize(static_cast<size_t>(c));
      if (all <= 0 || before + size >= fraction * all || c == chapterCount() - 1) {
        chapter = c;
        inChapter = size > 0 ? (fraction * all - before) / size : 0;
        break;
      }
      before += size;
    }
  }
  if (!goTo({chapter, 0})) return false;
  const double chars = pages_.totalChars();
  const uint32_t at = static_cast<uint32_t>(std::max(0.0, std::min(1.0, inChapter)) * (chars > 0 ? chars - 1 : 0));
  return goTo({chapter, at});
}

double Reader::progress() const {
  if (!pagesOpen_) return 0;
  const double total = pages_.totalChars() > 0 ? pages_.totalChars() : 1;
  const double inChapter = pages_.charStart(static_cast<uint32_t>(page_)) / total;
  if (plainText_) return inChapter;
  double before = 0, all = 0;
  for (int c = 0; c < chapterCount(); ++c) {
    const double size = catalog_.spineSize(static_cast<size_t>(c));
    if (c < chapter_) before += size;
    all += size;
  }
  if (all <= 0) return 0;
  return (before + inChapter * catalog_.spineSize(static_cast<size_t>(chapter_))) / all;
}

std::string Reader::chapterTitle() const {
  if (plainText_ || !pagesOpen_) return "";
  const int toc = catalog_.tocIndexForSpine(chapter_);
  if (toc < 0) return "";
  fb::BookCatalog::TocItem item;
  char title[256], fragment[8];
  if (catalog_.tocItem(static_cast<size_t>(toc), &item, title, sizeof(title), fragment, sizeof(fragment)) !=
      fb::BookStatus::Ok) {
    return "";
  }
  return title;
}

int Reader::tocCount() const {
  if (plainText_ || !open_) return 0;
  return static_cast<int>(catalog_.tocCount());
}

bool Reader::tocEntry(int index, std::string* title, int* chapter, int* depth) const {
  if (index < 0 || index >= tocCount()) return false;
  fb::BookCatalog::TocItem item;
  char titleBuf[256], fragment[8];
  if (catalog_.tocItem(static_cast<size_t>(index), &item, titleBuf, sizeof(titleBuf), fragment, sizeof(fragment)) !=
      fb::BookStatus::Ok) {
    return false;
  }
  if (title) *title = titleBuf;
  if (chapter) *chapter = item.spineIndex;
  if (depth) *depth = item.depth;
  return true;
}

void Reader::draw(uint8_t* buffer, int16_t width, int16_t height, int16_t rowBytes) {
  if (!pagesOpen_) return;
  pageArena_.reset();
  fb::Page page{};
  if (pages_.readPage(static_cast<uint32_t>(page_), pageArena_, &page) != fb::BookStatus::Ok) return;
  links_.clear();  // remembered for taps (footnotes and other links in the book)
  for (uint16_t i = 0; i < page.linkCount; ++i) {
    const fb::PageLink& l = page.links[i];
    Link link;
    link.target = l.target ? l.target : "";
    link.fragment = l.fragment ? l.fragment : "";
    link.x = l.x;
    link.y = l.y;
    link.width = static_cast<int16_t>(l.width);
    link.height = static_cast<int16_t>(l.height);
    links_.push_back(link);
  }
  pictures_.clear();  // remembered for a tap (full screen), unless they're hidden
  if (style_.images != 2) {
    for (uint16_t i = 0; i < page.imageCount; ++i) {
      const fb::PageImage& im = page.images[i];
      if (!im.href) continue;
      Picture pic;
      pic.href = im.href;
      pic.x = im.x;
      pic.y = im.y;
      pic.width = static_cast<int16_t>(im.width);
      pic.height = static_cast<int16_t>(im.height);
      pictures_.push_back(pic);
    }
  }
  fb::FrameTarget target{buffer, width, height, rowBytes, fb::FrameFormat::Mono1Sharp, fb::FrameRotation::None};
  if (plainText_ || style_.images != 0) {
    fb::PageRenderer::renderText(page, style_.fonts->chain(), target);
    if (!plainText_ && style_.images == 1) drawPicturePlaceholders(page, target);
  } else {
    scratch_.reset();
    fb::PageRenderer::render(page, style_.fonts->chain(), source_, catalog_.zip(), scratch_, target);
  }
}

// Pictures: Placeholder. Where each picture would be, an outlined frame (pixel-art thick, about a
// tenth of the text size) with "Picture" in it when there's room. The page keeps the picture's
// space either way (the layout always makes room for it).
void Reader::drawPicturePlaceholders(const fb::Page& page, const fb::FrameTarget& target) {
  const int block = std::max(2, static_cast<int>(style_.textPx) / 10);
  const auto ink = [&](int x0, int y0, int w, int h) {
    for (int y = std::max(0, y0); y < std::min<int>(target.height, y0 + h); ++y)
      for (int x = std::max(0, x0); x < std::min<int>(target.width, x0 + w); ++x)
        target.framebuffer[y * target.widthBytes + x / 8] &= static_cast<uint8_t>(~(0x80 >> (x % 8)));  // set bit = white
  };
  for (uint16_t i = 0; i < page.imageCount; ++i) {
    const fb::PageImage& im = page.images[i];
    const int x = im.x, y = im.y, w = im.width, h = im.height;
    if (w < 3 * block || h < 3 * block) {
      ink(x, y, w, h);  // too small for a frame: a solid mark
      continue;
    }
    ink(x + block, y, w - 2 * block, block);  // the frame, its corners cut by a block (pixel art)
    ink(x + block, y + h - block, w - 2 * block, block);
    ink(x, y + block, block, h - 2 * block);
    ink(x + w - block, y + block, block, h - 2 * block);
    if (h >= static_cast<int>(style_.textPx) * 2 && w >= static_cast<int>(style_.textPx) * 5) {
      fb::PageTextRun run{};
      run.text = "Picture";
      run.len = 7;
      run.sizePx = style_.textPx;
      int textW = 0;  // centred in the frame
      for (const char* c = run.text; *c; ++c) textW += style_.fonts->chain().advance(static_cast<uint8_t>(*c), run.sizePx, 0);
      run.x = static_cast<int16_t>(x + std::max(3 * block, (w - textW) / 2));
      run.baselineY = static_cast<int16_t>(y + h / 2 + static_cast<int>(style_.textPx) / 3);
      fb::Page label{};
      label.runs = &run;
      label.runCount = 1;
      fb::PageRenderer::renderText(label, style_.fonts->chain(), target);
    }
  }
}

bool Reader::drawPictureFull(size_t index, uint8_t* buffer, int16_t width, int16_t height, int16_t rowBytes) {
  if (!open_ || plainText_ || index >= pictures_.size()) return false;
  const Picture& pic = pictures_[index];
  for (int y = 0; y < height; ++y)
    for (int b = 0; b < rowBytes; ++b) buffer[y * rowBytes + b] = 0xFF;  // white
  const fb::ZipEntry* entry = catalog_.zip().find(pic.href.c_str());
  if (!entry) return false;
  // The picture at its own size, in grey (the book engine can shrink a picture but not enlarge it),
  // capped at about 4 million pixels; then enlarged here to fill the screen.
  fb::ImageInfo info;
  scratch_.reset();
  if (fb::probeImage(source_, *entry, scratch_, &info) != fb::BookStatus::Ok || info.width == 0 || info.height == 0)
    return false;
  double shrink = std::sqrt(4.0e6 / (static_cast<double>(info.width) * info.height));
  if (shrink > 1) shrink = 1;
  fb::PageImage image{};
  image.href = pic.href.c_str();
  image.width = static_cast<uint16_t>(std::max(1.0, info.width * shrink));
  image.height = static_cast<uint16_t>(std::max(1.0, info.height * shrink));
  struct Gray {
    std::vector<uint8_t> px;
    uint16_t w = 0, h = 0;
  } gray;
  gray.w = image.width;
  gray.h = image.height;
  gray.px.assign(static_cast<size_t>(gray.w) * gray.h, 0xFF);
  const auto row = [](void* user, uint16_t y, const uint8_t* g, uint16_t w) {
    Gray& out = *static_cast<Gray*>(user);
    if (y < out.h) std::copy(g, g + std::min(w, out.w), out.px.begin() + static_cast<long>(y) * out.w);
    return true;
  };
  scratch_.reset();
  if (fb::ImageRenderer::render(source_, catalog_.zip(), image, scratch_, row, &gray) != fb::BookStatus::Ok) return false;
  // As big as fits, keeping its shape, with a small white margin; nearest-neighbour (crisp, like
  // pixel art), then the engine's ordered dither for the 1-bit screen.
  const double scale = std::min((width * 0.94) / gray.w, (height * 0.94) / gray.h);
  const int outW = std::max(1, static_cast<int>(gray.w * scale)), outH = std::max(1, static_cast<int>(gray.h * scale));
  const int x0 = (width - outW) / 2, y0 = (height - outH) / 2;
  std::vector<uint8_t> line(static_cast<size_t>(outW)), bits(static_cast<size_t>((outW + 7) / 8));
  for (int y = 0; y < outH; ++y) {
    const int sy = std::min<int>(gray.h - 1, static_cast<int>(y / scale));
    for (int x = 0; x < outW; ++x) line[x] = gray.px[static_cast<size_t>(sy) * gray.w + std::min<int>(gray.w - 1, static_cast<int>(x / scale))];
    fb::ditherRowOrdered(line.data(), static_cast<uint16_t>(outW), static_cast<uint16_t>(y), bits.data());
    uint8_t* dst = buffer + (y0 + y) * rowBytes;
    for (int x = 0; x < outW; ++x)
      if (bits[x / 8] & (0x80 >> (x % 8))) dst[(x0 + x) / 8] &= static_cast<uint8_t>(~(0x80 >> ((x0 + x) % 8)));  // 1 = black
  }
  return true;
}

}  // namespace cindro3
