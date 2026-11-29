// Tests bookmark storage: they persist, sort, toggle, and never clobber the reading position
// that shares the same per-book file.
#include "bookmarks.h"

#include <cstdint>
#include <cstdio>
#include <string>

static int failures = 0;
#define CHECK(cond)                                       \
  do {                                                    \
    if (!(cond)) {                                        \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond); \
      ++failures;                                         \
    }                                                     \
  } while (0)

int main(int argc, char** argv) {
  const std::string cfg = argc > 1 ? argv[1] : "out/test-bookmarks.cfg";
  std::remove(cfg.c_str());

  // Seed a reading position + metadata, as the reader would.
  {
    cindro3::SettingsFile f;
    f.setInt("chapter", 3);
    f.set("character", "1234");
    f.set("title", "A Book");
    CHECK(f.save(cfg));
  }

  CHECK(cindro3::loadBookmarks(cfg).empty());

  std::vector<cindro3::Bookmark> marks = cindro3::loadBookmarks(cfg);
  {  // A bookmark is on a page anywhere from its first letter up to the next page's (re-flowed text).
    std::vector<cindro3::Bookmark> m = {{2, 500, 300}, {4, 0, 600}};
    CHECK(cindro3::bookmarkOnPage(m, 2, 480, 900) == 0);   // inside the page
    CHECK(cindro3::bookmarkOnPage(m, 2, 500, 501) == 0);   // at its first letter
    CHECK(cindro3::bookmarkOnPage(m, 2, 501, 900) == -1);  // the page after
    CHECK(cindro3::bookmarkOnPage(m, 2, 100, 500) == -1);  // ends just before it
    CHECK(cindro3::bookmarkOnPage(m, 3, 0, 900) == -1);    // another chapter
    CHECK(cindro3::bookmarkOnPage(m, 4, 0, UINT32_MAX) == 1);
  }
  CHECK(cindro3::toggleBookmark(marks, 5, 10, 700));    // add (returns true)
  CHECK(cindro3::toggleBookmark(marks, 3, 1234, 420));  // add a second, earlier one
  CHECK(marks.size() == 2);
  CHECK(cindro3::saveBookmarks(cfg, marks));

  // Reload: both are there, sorted by chapter then character.
  std::vector<cindro3::Bookmark> r = cindro3::loadBookmarks(cfg);
  CHECK(r.size() == 2);
  CHECK(r[0].chapter == 3 && r[0].character == 1234u && r[0].permille == 420);
  CHECK(r[1].chapter == 5 && r[1].character == 10u);
  CHECK(cindro3::isBookmarked(r, 3, 1234) && !cindro3::isBookmarked(r, 3, 9999));

  // Toggle the first one off, save, reload: only the second remains.
  CHECK(!cindro3::toggleBookmark(r, 3, 1234, 420));  // remove (returns false)
  CHECK(r.size() == 1);
  CHECK(cindro3::saveBookmarks(cfg, r));
  std::vector<cindro3::Bookmark> r2 = cindro3::loadBookmarks(cfg);
  CHECK(r2.size() == 1 && r2[0].chapter == 5);

  // The reading position and metadata must have survived every bookmark save.
  {
    cindro3::SettingsFile f;
    CHECK(f.load(cfg));
    CHECK(f.getInt("chapter", -1) == 3);
    CHECK(f.get("character") == "1234");
    CHECK(f.get("title") == "A Book");
  }

  if (failures == 0) std::printf("bookmarks: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
