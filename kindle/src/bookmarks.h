// Bookmarks for a book: a list of places the reader can jump back to.
//
// They live in the same per-book file as the reading position (DATA/books/<book id>.cfg), so they
// survive closing and reopening and reinstalling the app, exactly like everything else the user can
// change. Stored as `bookmarks=<count>` plus `bm0=chapter:character:permille`, `bm1=...`. Loading
// and saving both keep every other key in the file (the reading position, title, author), so the
// two never clobber each other.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "settings.h"

namespace cindro3 {

struct Bookmark {
  int chapter = 0;
  uint32_t character = 0;
  int permille = 0;  // how far through the book (0..1000), for the list and sorting ties
  std::string chapterTitle, words;  // the chapter's title and the page's first words (as AvesO3's)

  bool samePlace(int ch, uint32_t c) const { return chapter == ch && character == c; }
  bool operator<(const Bookmark& o) const {
    return chapter != o.chapter ? chapter < o.chapter : character < o.character;
  }
};

inline std::vector<Bookmark> loadBookmarks(const std::string& cfgPath) {
  std::vector<Bookmark> out;
  SettingsFile f;
  if (!f.load(cfgPath)) return out;
  const int n = f.getInt("bookmarks", 0);
  for (int i = 0; i < n; ++i) {
    const std::string v = f.get("bm" + std::to_string(i));
    if (v.empty()) continue;
    Bookmark b;
    char* end = nullptr;
    b.chapter = static_cast<int>(std::strtol(v.c_str(), &end, 10));
    if (end && *end == ':') b.character = static_cast<uint32_t>(std::strtoul(end + 1, &end, 10));
    if (end && *end == ':') b.permille = static_cast<int>(std::strtol(end + 1, &end, 10));
    b.chapterTitle = f.get("bmt" + std::to_string(i));
    b.words = f.get("bmw" + std::to_string(i));
    out.push_back(b);
  }
  return out;
}

inline bool saveBookmarks(const std::string& cfgPath, std::vector<Bookmark> marks) {
  std::sort(marks.begin(), marks.end());
  SettingsFile f;
  f.load(cfgPath);  // keep the reading position and the rest of the file
  const int old = f.getInt("bookmarks", 0);
  f.setInt("bookmarks", static_cast<int>(marks.size()));
  for (size_t i = 0; i < marks.size(); ++i) {
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%d:%lu:%d", marks[i].chapter, static_cast<unsigned long>(marks[i].character),
                  marks[i].permille);
    f.set("bm" + std::to_string(i), buf);
    f.set("bmt" + std::to_string(i), marks[i].chapterTitle);
    f.set("bmw" + std::to_string(i), marks[i].words);
  }
  for (size_t i = marks.size(); i < static_cast<size_t>(old); ++i) {  // clear stale ones (words too: privacy)
    f.set("bm" + std::to_string(i), "");
    f.set("bmt" + std::to_string(i), "");
    f.set("bmw" + std::to_string(i), "");
  }
  return f.save(cfgPath);
}

// Adds the place if it isn't already a bookmark, or removes it if it is. Returns true if a bookmark
// was added, false if one was removed.
inline bool toggleBookmark(std::vector<Bookmark>& marks, int chapter, uint32_t character, int permille) {
  for (size_t i = 0; i < marks.size(); ++i) {
    if (marks[i].samePlace(chapter, character)) {
      marks.erase(marks.begin() + static_cast<long>(i));
      return false;
    }
  }
  marks.push_back(Bookmark{chapter, character, permille});
  return true;
}

// The bookmark that falls on a page (characters `from` up to, not including, `to` in `chapter`), or
// -1. A bookmark keeps the first letter of the page it was made on, so after the text re-flows at
// another size it lands somewhere inside a page rather than at its start: this still finds it.
inline int bookmarkOnPage(const std::vector<Bookmark>& marks, int chapter, uint32_t from, uint32_t to) {
  for (size_t i = 0; i < marks.size(); ++i)
    if (marks[i].chapter == chapter && marks[i].character >= from && marks[i].character < to)
      return static_cast<int>(i);
  return -1;
}

inline bool isBookmarked(const std::vector<Bookmark>& marks, int chapter, uint32_t character) {
  for (const Bookmark& b : marks)
    if (b.samePlace(chapter, character)) return true;
  return false;
}

}  // namespace cindro3
