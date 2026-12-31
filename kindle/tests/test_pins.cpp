// Tests pinning books for the carousel: toggle on/off, the cap, and that pins persist.
#include "settings.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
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
  const std::string cfg = argc > 1 ? argv[1] : "out/test-pins.cfg";
  std::remove(cfg.c_str());

  {
    cindro3::Settings s;
    s.load(cfg);
    CHECK(!s.isPinned("/b/one.epub"));
    CHECK(s.togglePin("/b/one.epub"));   // pin -> true
    CHECK(s.togglePin("/b/two.epub"));   // pin a second
    CHECK(s.isPinned("/b/one.epub") && s.isPinned("/b/two.epub"));
    CHECK(!s.togglePin("/b/one.epub"));  // unpin -> false
    CHECK(!s.isPinned("/b/one.epub") && s.isPinned("/b/two.epub"));
    CHECK(s.save());
  }
  {  // Pins come back after reopening.
    cindro3::Settings s;
    s.load(cfg);
    CHECK(s.pinned.size() == 1 && s.isPinned("/b/two.epub"));
  }
  {  // The cap: no more than kMaxPinned pins, and a full list doesn't grow.
    cindro3::Settings s;
    s.load(cfg);
    s.pinned.clear();
    for (size_t i = 0; i < cindro3::Settings::kMaxPinned; ++i) s.togglePin("/b/" + std::to_string(i) + ".epub");
    CHECK(s.pinned.size() == cindro3::Settings::kMaxPinned);
    CHECK(!s.togglePin("/b/overflow.epub"));  // full: stays unpinned
    CHECK(s.pinned.size() == cindro3::Settings::kMaxPinned && !s.isPinned("/b/overflow.epub"));
  }

  {  // The carousel: five books in all, and opening another pushes the oldest off the end.
    using Books = std::vector<std::string>;
    cindro3::Settings s;
    const auto there = [](const std::string& b) { return b != "gone"; };
    bool asked = false;
    const auto newest = [&] { asked = true; return Books{"n1", "b", "n2", "n3", "n4", "n5", "n6"}; };
    for (const char* b : {"a", "b"}) s.touchRecent(b);
    CHECK((s.carouselBooks(there, newest) == Books{"b", "a", "n1", "n2", "n3"}));  // the newest fill up
    asked = false;
    for (const char* b : {"c", "d", "e"}) s.touchRecent(b);
    CHECK((s.carouselBooks(there, newest) == Books{"e", "d", "c", "b", "a"}) && !asked);  // only opened ones
    s.touchRecent("f");
    CHECK((s.carouselBooks(there, newest) == Books{"f", "e", "d", "c", "b"}));  // a, the oldest, is off
    s.touchRecent("b");
    CHECK((s.carouselBooks(there, newest) == Books{"b", "f", "e", "d", "c"}));  // read again: to the front
    s.recent.erase(std::find(s.recent.begin(), s.recent.end(), "e"));  // deleted, or taken off Recents
    CHECK((s.carouselBooks(there, newest) == Books{"b", "f", "d", "c", "a"}));  // a, pushed off before, is back
    s.touchRecent("e");
    for (const char* b : {"c", "d", "e", "f", "b"}) s.touchRecent(b);
    s.touchRecent("gone");
    CHECK((s.carouselBooks(there, newest) == Books{"b", "f", "e", "d", "c"}));  // a missing file has no place
    s.togglePin("a");
    CHECK((s.carouselBooks(there, newest) == Books{"a", "b", "f", "e", "d"}));  // a pin is one of the five
    s.touchRecent("g");
    s.touchRecent("h");
    CHECK((s.carouselBooks(there, newest) == Books{"a", "h", "g", "b", "f"}));  // and doesn't cycle out
    for (const char* b : {"p2", "p3", "p4", "p5"}) s.togglePin(b);
    CHECK((s.carouselBooks(there, newest) == Books{"a", "p2", "p3", "p4", "p5"}));  // five pins fill it
    CHECK(!s.togglePin("p6") && !s.isPinned("p6"));
    s.pinned = {"1", "2", "3", "4", "5", "6", "7"};  // pinned before 0.32.5, when 12 could be
    s.path = cfg;
    CHECK(s.save());
    cindro3::Settings again;
    again.load(cfg);
    CHECK(again.pinned.size() == 7 && (again.carouselBooks(there, newest) == Books{"1", "2", "3", "4", "5"}));
    again.togglePin("2");
    CHECK((again.carouselBooks(there, newest) == Books{"1", "3", "4", "5", "6"}));  // the next one comes up
  }

  {  // The rename (0.24.0): the old aveso3 data folder becomes cindro3, whole, once, never over one.
    const std::string oldDir = "out/test-move-aveso3", newDir = "out/test-move-cindro3";
    std::system(("rm -rf " + oldDir + " " + newDir).c_str());
    CHECK(!cindro3::moveOldDataFolder(oldDir, newDir));  // nothing to move
    mkdir(oldDir.c_str(), 0755);
    mkdir((oldDir + "/ao3").c_str(), 0755);
    if (FILE* f = std::fopen((oldDir + "/ao3/index.tsv").c_str(), "w")) {
      std::fputs("kept\n", f);
      std::fclose(f);
    }
    CHECK(cindro3::moveOldDataFolder(oldDir, newDir));
    struct stat st;
    CHECK(stat(oldDir.c_str(), &st) != 0);                              // nothing left behind
    CHECK(stat((newDir + "/ao3/index.tsv").c_str(), &st) == 0);         // everything came along
    mkdir(oldDir.c_str(), 0755);
    CHECK(!cindro3::moveOldDataFolder(oldDir, newDir));                 // never over an existing one
    CHECK(stat((newDir + "/ao3/index.tsv").c_str(), &st) == 0);
    std::system(("rm -rf " + oldDir + " " + newDir).c_str());
  }

  {  // A value with a line break (a chapter title spread over two lines) stays one value.
    const std::string f = cfg + ".lines";
    cindro3::SettingsFile w;
    w.set("bmt0", "Chapter 3:\n      The Storm=Calm");
    CHECK(w.save(f));
    cindro3::SettingsFile r;
    CHECK(r.load(f));
    CHECK(r.get("bmt0") == "Chapter 3:       The Storm=Calm");
    CHECK(r.get("      The Storm").empty());  // no stray key made of the second line
    std::remove(f.c_str());
  }

  if (failures == 0) std::printf("pins: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
