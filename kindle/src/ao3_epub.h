// Opens an epub with the book engine's own zip reader (FreeInkBook's ZipCatalog) and reads its AO3
// details with ao3_meta.h — the native-app version of the plugin's cindro3_ao3meta.readEpub().
//
// Like the plugin it reads META-INF/container.xml, the OPF package file and up to 3 pages of the
// spine (some epubs put a cover page before the AO3 preface), each page capped at 64 KB.
//
// A book is only called unreadable when the book engine itself (the reader's own way of opening a
// book) can't open it either: when the quick read above trips on something, the engine gets a
// second look. Embedded fonts that are merely obfuscated (common in publishers' and Calibre's
// epubs) are fine, as in the engine; only encrypted text (DRM) is refused.
#pragma once

#include <string>
#include <vector>

#include "ao3_meta.h"

namespace cindro3 {

// How reading a book went. Anything but Ok / NotAo3 is a failure, named after the step that failed
// (for the Failed Books list and the failures log — never book contents).
enum class Ao3Read { Ok, NotAo3, Zip, Encrypted, ContentsList, Package, Memory };

inline const char* ao3ReadStep(Ao3Read r) {
  switch (r) {
    case Ao3Read::Ok: return "ok";
    case Ao3Read::NotAo3: return "not an AO3 fic";
    case Ao3Read::Zip: return "can't be opened (not a zip file)";
    case Ao3Read::Encrypted: return "DRM-protected";
    case Ao3Read::ContentsList: return "can't be opened (no contents list)";
    case Ao3Read::Package: return "can't be opened (package file)";
    case Ao3Read::Memory: return "too big to open";
  }
  return "?";
}

// Reuses its working memory from book to book, so indexing a big folder doesn't churn the heap.
class Ao3EpubReader {
 public:
  Ao3EpubReader();
  Ao3Read read(const std::string& path, Ao3Fic* fic);
  int secondLooks = 0;  // books the quick read tripped on that the book engine then opened

 private:
  Ao3Read quickRead(const std::string& path, Ao3Fic* fic);   // our own zip / OPF / pages read
  Ao3Read engineRead(const std::string& path, Ao3Fic* fic);  // the book engine's Book::open
  std::vector<unsigned char> catalogMemory_, scratchMemory_;
  std::vector<unsigned char> engineMemory_, engineScratch_;  // made the first time they're needed
};

}  // namespace cindro3
