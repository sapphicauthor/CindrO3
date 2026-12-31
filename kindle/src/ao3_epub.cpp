#include "ao3_epub.h"

#include <BookStorage.h>
#include <FreeInkBook.h>
#include <epub/ZipCatalog.h>

#include "book_storage.h"

namespace cindro3 {
namespace fb = freeink::book;

Ao3EpubReader::Ao3EpubReader() : catalogMemory_(2 * 1024 * 1024), scratchMemory_(256 * 1024) {}

namespace {

// One file from inside the epub, decompressed, at most `cap` bytes. False if it isn't there or
// can't be read.
bool extract(const fb::ZipCatalog& catalog, fb::BookSource& source, fb::Arena& scratch, const std::string& name,
             size_t cap, std::string* out) {
  const fb::ZipEntry* entry = catalog.find(name.c_str());
  if (!entry) return false;
  scratch.reset();
  fb::ZipEntryReader reader;
  if (reader.open(source, *entry, scratch) != fb::BookStatus::Ok) return false;
  out->clear();
  char buf[16384];
  while (out->size() < cap) {
    const int32_t n = reader.read(buf, sizeof(buf));
    if (n <= 0) break;
    out->append(buf, static_cast<size_t>(n));
  }
  if (out->size() > cap) out->resize(cap);
  return true;
}

// Words in one page of a book (its HTML).
long pageWords(std::string html) {
  long words = 0;
  for (const std::string& line : ao3meta::htmlToText(std::move(html))) words += ao3meta::countWords(line);
  return words;
}

// Does META-INF/encryption.xml encrypt the text itself (DRM), rather than only obfuscate embedded
// fonts (IDPF or Adobe mangling, which the engine never needs to read)? The book engine's own rule
// (FreeInkBook's EncryptionScan): any EncryptionMethod beyond those two algorithms is DRM.
bool contentEncrypted(const std::string& xml) {
  for (size_t p = xml.find("EncryptionMethod"); p != std::string::npos; p = xml.find("EncryptionMethod", p + 1)) {
    const size_t lt = xml.rfind('<', p);
    if (lt == std::string::npos || p == 0 || (xml[p - 1] != '<' && xml[p - 1] != ':')) continue;
    if (lt + 1 < xml.size() && xml[lt + 1] == '/') continue;  // a closing tag
    const size_t gt = xml.find('>', p);
    if (gt == std::string::npos) return true;  // can't be read: assume the worst, as the engine does
    const std::string alg = ao3meta::attr(xml.substr(lt, gt - lt + 1), "Algorithm", true);
    if (alg != "http://www.idpf.org/2008/embedding" && alg != "http://ns.adobe.com/pdf/enc#RC") return true;
  }
  return false;
}

}  // namespace

Ao3Read Ao3EpubReader::read(const std::string& path, Ao3Fic* fic) {
  const Ao3Read quick = quickRead(path, fic);
  if (quick == Ao3Read::Ok || quick == Ao3Read::NotAo3 || quick == Ao3Read::Encrypted) return quick;
  // The quick read tripped. Before calling the book unreadable, let the book engine (the reader's
  // own way of opening books, with more memory) have a look: if it opens it, the book is fine.
  Ao3Fic second;
  const Ao3Read engine = engineRead(path, &second);
  if (engine == Ao3Read::Ok || engine == Ao3Read::NotAo3) {
    ++secondLooks;
    *fic = std::move(second);
    return engine;
  }
  return engine == Ao3Read::Encrypted ? engine : quick;
}

Ao3Read Ao3EpubReader::quickRead(const std::string& path, Ao3Fic* fic) {
  FileBookSource source;
  if (!source.open(path)) return Ao3Read::Zip;
  fb::Arena catalogArena(catalogMemory_.data(), catalogMemory_.size());
  fb::Arena scratch(scratchMemory_.data(), scratchMemory_.size());
  fb::ZipCatalog catalog;
  const fb::BookStatus status = catalog.open(source, catalogArena);
  if (status == fb::BookStatus::OutOfMemory) return Ao3Read::Memory;
  if (status != fb::BookStatus::Ok) return Ao3Read::Zip;
  if (catalog.find("META-INF/encryption.xml")) {
    std::string encryption;
    // Couldn't read the list (too big, unusual compression): not proof of DRM, so the engine's
    // own check decides (read() gives every failure but Encrypted a second look).
    if (!extract(catalog, source, scratch, "META-INF/encryption.xml", 256 * 1024, &encryption)) return Ao3Read::Zip;
    if (contentEncrypted(encryption)) return Ao3Read::Encrypted;
  }

  std::string container;
  if (!extract(catalog, source, scratch, "META-INF/container.xml", 64 * 1024, &container)) return Ao3Read::ContentsList;
  std::string opfPath;
  for (size_t p = container.find("<rootfile"); p != std::string::npos; p = container.find("<rootfile", p + 1)) {
    const size_t gt = container.find('>', p);
    if (gt == std::string::npos) break;
    opfPath = ao3meta::attr(container.substr(p, gt - p + 1), "full-path", true);
    if (!opfPath.empty()) break;
  }
  if (opfPath.empty()) return Ao3Read::ContentsList;

  std::string opf;
  if (!extract(catalog, source, scratch, opfPath, 512 * 1024, &opf)) return Ao3Read::Package;
  std::vector<std::string> pages;
  for (const std::string& page : ao3meta::spinePaths(opf, opfPath, 3)) {
    std::string html;
    if (extract(catalog, source, scratch, page, 64 * 1024, &html)) pages.push_back(std::move(html));
  }
  Ao3Fic parsed;
  if (!ao3meta::parse(opf, pages, &parsed)) {
    // Not an AO3 fic: still listed, with what its package says (title, author, description).
    Ao3Fic basics;
    ao3meta::opfBasics(opf, &basics, true);
    basics.path = path;
    // Its words and chapters, counted from the whole book (a fic's come from its AO3 page). A spine
    // file with real text (50 words or more) is a chapter; title and contents pages aren't.
    for (const std::string& page : ao3meta::spinePaths(opf, opfPath, 100000)) {
      std::string html;
      if (!extract(catalog, source, scratch, page, 16 * 1024 * 1024, &html)) continue;
      const long words = pageWords(std::move(html));
      basics.words += words;
      if (words >= 50) ++basics.chapters;
    }
    if (basics.chapters == 0 && basics.words > 0) basics.chapters = 1;
    *fic = std::move(basics);
    return Ao3Read::NotAo3;
  }
  parsed.path = path;
  *fic = std::move(parsed);
  return Ao3Read::Ok;
}

Ao3Read Ao3EpubReader::engineRead(const std::string& path, Ao3Fic* fic) {
  FileBookSource source;
  if (!source.open(path)) return Ao3Read::Zip;
  if (engineMemory_.empty()) {
    engineMemory_.resize(16 * 1024 * 1024);
    engineScratch_.resize(1024 * 1024);
  }
  fb::Book book;
  std::vector<unsigned char> bigger;  // a very big book gets more, just this once
  fb::Arena bookArena(engineMemory_.data(), engineMemory_.size());
  fb::Arena scratch(engineScratch_.data(), engineScratch_.size());
  fb::BookStatus status = book.open(source, bookArena, scratch);
  if (status == fb::BookStatus::OutOfMemory) {
    bigger.resize(96 * 1024 * 1024);
    fb::Arena bigArena(bigger.data(), bigger.size());
    scratch.reset();
    book = fb::Book();
    status = book.open(source, bigArena, scratch);
  }
  if (status == fb::BookStatus::Encrypted) return Ao3Read::Encrypted;
  if (status == fb::BookStatus::OutOfMemory) return Ao3Read::Memory;
  if (status != fb::BookStatus::Ok) return Ao3Read::Zip;

  // It opens. Its pages: the first few for the AO3 preface, all of them for words and chapters.
  std::vector<std::string> pages;
  long words = 0;
  int chapters = 0;
  for (size_t i = 0; i < book.spineCount(); ++i) {
    const fb::ManifestItem* item = book.spineItem(i);
    if (!item || !item->href) continue;
    std::string html;
    if (!extract(book.zip(), source, scratch, item->href, 16 * 1024 * 1024, &html)) continue;
    if (pages.size() < 3) pages.push_back(html.substr(0, 64 * 1024));
    const long w = pageWords(std::move(html));
    words += w;
    if (w >= 50) ++chapters;
  }
  const fb::BookMetadata& meta = book.metadata();
  Ao3Fic parsed;
  if (ao3meta::parse(std::string(), pages, &parsed)) {  // an AO3 fic after all
    if (parsed.title.empty() && meta.title) parsed.title = meta.title;
    if (parsed.author.empty() && meta.author) parsed.author = meta.author;
    parsed.path = path;
    *fic = std::move(parsed);
    return Ao3Read::Ok;
  }
  Ao3Fic basics;
  basics.path = path;
  if (meta.title) basics.title = ao3meta::trim(meta.title);
  if (meta.author) basics.author = ao3meta::trim(meta.author);
  basics.words = words;
  basics.chapters = chapters > 0 ? chapters : (words > 0 ? 1 : 0);
  *fic = std::move(basics);
  return Ao3Read::NotAo3;
}

}  // namespace cindro3
