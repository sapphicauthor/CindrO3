// Tests pinning books for the carousel: toggle on/off, the cap, and that pins persist.
#include "settings.h"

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
