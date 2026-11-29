// Tests the AO3 Library's Sort & Filter (src/ao3_query.h) on made-up fics.
//   test_ao3_query TEMP_DIR
#include "ao3_query.h"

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

using namespace cindro3;

static Ao3Entry fic(const char* title, const char* author, std::vector<std::string> fandoms,
                    std::vector<std::string> rels, long words, bool complete, int status, bool fav, long long added,
                    const char* series = "", int part = 0, std::vector<std::string> tags = {}) {
  Ao3Entry e;
  e.kind = Ao3Entry::Fic;
  e.fic.title = title;
  e.fic.author = author;
  e.fic.fandoms = fandoms;
  e.fic.relationships = rels;
  e.fic.words = words;
  e.fic.complete = complete;
  e.fic.series = series;
  e.fic.seriesPart = part;
  e.fic.tags = tags;
  e.fic.path = std::string("/books/") + title + ".epub";
  e.status = status;
  e.favorite = fav;
  e.added = added;
  return e;
}

static std::vector<std::string> titles(const Ao3Library& lib, const Ao3Filter& f) {
  std::vector<std::string> out;
  for (size_t i : ao3View(lib, f)) out.push_back(lib.entries[i].fic.title);
  return out;
}

static std::string joined(const std::vector<std::string>& v) {
  std::string s;
  for (const auto& x : v) s += (s.empty() ? "" : "|") + x;
  return s;
}

int main(int argc, char** argv) {
  if (argc != 2) {
    std::fprintf(stderr, "usage: %s TEMP_DIR\n", argv[0]);
    return 2;
  }
  const std::string dir = argv[1];
  Ao3Library lib;
  lib.entries = {
      fic("Lantern Tide", "quillfeather", {"Original Work"}, {}, 4200, true, kFinished, true, 3, "", 0,
          {"Fluff", "Found Family"}),
      fic("The Long Road Home", "wanderwren", {"Clockwork Saga"}, {"Ada/Brass"}, 120000, true, kReading, false, 1,
          "Gears", 1, {"Slow Burn"}),
      fic("Under the Clocktower", "mothlight", {"Clockwork Saga", "Original Work"}, {"Ada/Brass", "Cog & Spring"},
          23456, false, kWaiting, false, 2, "Gears", 2, {"Angst", "Hurt/Comfort"}),
      fic("\xC3\x89toile", "Zed", {"Clockwork Saga"}, {}, 900, false, kForLater, true, 4),
  };
  Ao3Entry other;
  other.kind = Ao3Entry::Other;
  other.fic.title = "Plain Book";
  lib.entries.push_back(other);

  Ao3Filter f;
  // Default: every book (fics, and the plain book listed with them) by title. As on AvesO3, a title starting with an
  // accented letter sorts after Z (the byte order); "Title starts" still files it under E.
  CHECK(joined(titles(lib, f)) == "Lantern Tide|Plain Book|The Long Road Home|Under the Clocktower|\xC3\x89toile");
  f.ascending = false;
  CHECK(titles(lib, f).front() == "\xC3\x89toile");
  f.ascending = true;

  // Sorts.
  f.sort = Ao3Sort::Words;
  CHECK(joined(titles(lib, f)) == "Plain Book|\xC3\x89toile|Lantern Tide|Under the Clocktower|The Long Road Home");
  f.sort = Ao3Sort::Added;
  CHECK(joined(titles(lib, f)) == "Plain Book|The Long Road Home|Under the Clocktower|Lantern Tide|\xC3\x89toile");
  f.sort = Ao3Sort::Author;
  CHECK(titles(lib, f)[1] == "Under the Clocktower");  // mothlight (the plain book has no author: first)
  f.sort = Ao3Sort::Series;
  f.ascending = false;  // parts stay in order; no-series still last
  CHECK(joined(titles(lib, f)).find("The Long Road Home|Under the Clocktower") == 0);
  f = Ao3Filter();

  // Fandom: a crossover counts in both; relationship; None (gen).
  f.fandom = "original work";
  CHECK(joined(titles(lib, f)) == "Lantern Tide|Under the Clocktower");
  f.fandom = "Clockwork Saga";
  f.relationship = "Cog & Spring";
  CHECK(joined(titles(lib, f)) == "Under the Clocktower");
  f.relationship.clear();
  f.relationshipNone = true;
  CHECK(joined(titles(lib, f)) == "\xC3\x89toile");
  f = Ao3Filter();

  // Initials: É counts as E; & for anything else.
  f.titleInitials = uint64_t{1} << (10 + ('E' - 'A'));
  CHECK(joined(titles(lib, f)) == "\xC3\x89toile");
  f.titleInitials = (uint64_t{1} << (10 + ('L' - 'A'))) | (uint64_t{1} << (10 + ('U' - 'A')));
  CHECK(joined(titles(lib, f)) == "Lantern Tide|Under the Clocktower");
  CHECK(formatInitialMask(f.titleInitials) == "L U");
  CHECK(formatInitialMask(0) == "Any");
  f = Ao3Filter();
  f.authorInitials = uint64_t{1} << (10 + ('Z' - 'A'));
  CHECK(joined(titles(lib, f)) == "\xC3\x89toile");
  f = Ao3Filter();

  // Status ticks: within a group any; All across groups; Any across groups. For Later = Unread.
  f.statusMask = (1u << kReading) | (1u << kWaiting);
  CHECK(joined(titles(lib, f)) == "The Long Road Home|Under the Clocktower");
  f.publicationMask = kPubComplete;  // All: reading/waiting AND complete
  CHECK(joined(titles(lib, f)) == "The Long Road Home");
  f.combineAny = true;  // Any: reading/waiting OR complete
  CHECK(joined(titles(lib, f)) == "Lantern Tide|The Long Road Home|Under the Clocktower");
  f = Ao3Filter();
  f.statusMask = 1u << kUnread;
  CHECK(joined(titles(lib, f)) == "Plain Book|\xC3\x89toile");
  f.publicationMask = kPubWip;  // All: other books are never WIP...
  CHECK(joined(titles(lib, f)) == "\xC3\x89toile");
  f.combineAny = true;          // ...but with Any, Unread is enough
  CHECK(joined(titles(lib, f)) == "Plain Book|Under the Clocktower|\xC3\x89toile");
  f = Ao3Filter();
  f.favoriteOnly = true;
  f.publicationMask = kPubWip;
  CHECK(joined(titles(lib, f)) == "\xC3\x89toile");
  CHECK(f.statusTicks() == 2);
  f = Ao3Filter();

  // Text or tag: words (either), "phrases", -exclusions; tags, relationships, series, author.
  f.text = sanitizeTextQuery("  angst   fluff ");
  CHECK(f.text == "angst fluff");
  CHECK(joined(titles(lib, f)) == "Lantern Tide|Under the Clocktower");
  f.text = "\"found family\"";
  CHECK(joined(titles(lib, f)) == "Lantern Tide");
  f.text = "\"family found\"";
  CHECK(titles(lib, f).empty());
  f.text = "gears -angst";
  CHECK(joined(titles(lib, f)) == "The Long Road Home");
  f.text = "-\"slow burn\"";
  CHECK(titles(lib, f).size() == 4);
  f.text = "hurt/comfort";  // a slash inside a tag is part of it
  CHECK(joined(titles(lib, f)) == "Under the Clocktower");
  f.text = "cog";
  CHECK(joined(titles(lib, f)) == "Under the Clocktower");
  {
    const auto t = parseSearchTokens("slow-burn -angst \"red castle\" -");
    CHECK(t.size() == 3 && t[0].text == "slow-burn" && !t[0].exclude && t[1].exclude && t[2].text == "red castle");
  }
  f = Ao3Filter();

  // Sort by Fandom (first fandom; books without one last); filter by Character.
  lib.entries[1].fic.characters = {"Ada", "Brass"};
  lib.entries[2].fic.characters = {"Ada"};
  f.sort = Ao3Sort::Fandom;
  CHECK(joined(titles(lib, f)) ==
        "The Long Road Home|Under the Clocktower|\xC3\x89toile|Lantern Tide|Plain Book");
  f = Ao3Filter();
  f.character = "brass";
  CHECK(joined(titles(lib, f)) == "The Long Road Home");
  f.character = "Ada";
  CHECK(joined(titles(lib, f)) == "The Long Road Home|Under the Clocktower");
  {
    const auto chars = ao3Characters(lib, "Original Work");
    CHECK(chars.size() == 1 && chars[0].name == "Ada" && chars[0].count == 1);
    CHECK(ao3Characters(lib, "").size() == 2);
  }
  CHECK(std::string(ao3SortChoiceLabel(f)) == "Title A\xE2\x80\x93Z");
  f = Ao3Filter();

  // Fandom and relationship lists with counts.
  {
    const auto fandoms = ao3Fandoms(lib);
    CHECK(fandoms.size() == 2 && fandoms[0].name == "Clockwork Saga" && fandoms[0].count == 3 &&
          fandoms[1].count == 2);
    int gen = 0;
    const auto rels = ao3Relationships(lib, "Clockwork Saga", gen);
    CHECK(rels.size() == 2 && rels[0].name == "Ada/Brass" && rels[0].count == 2 && gen == 1);
  }

  // The choices are saved and come back.
  f.fandom = "Clockwork Saga";
  f.relationship = "Ada/Brass";
  f.sort = Ao3Sort::Series;
  f.ascending = false;
  f.titleInitials = (uint64_t{1} << kInitialOtherBit) | 1;
  f.statusMask = 0x15;
  f.publicationMask = kPubWip;
  f.favoriteOnly = true;
  f.combineAny = true;
  f.text = "\"slow burn\" -angst";
  f.character = "Ada";
  f.tag = "Fluff";
  f.sort = Ao3Sort::Fandom;
  CHECK(f.save(dir + "/view.cfg"));
  Ao3Filter g;
  g.load(dir + "/view.cfg");
  CHECK(g == f);
  CHECK(f.filtering());
  f.clearAll();
  CHECK(!f.filtering() && f.sort == Ao3Sort::Fandom);  // Clear all keeps the sort

  // A text file's words and "Chapter ..." lines.
  {
    const std::string txt = dir + "/story.txt";
    FILE* out = std::fopen(txt.c_str(), "w");
    std::fputs("My Story\n\nChapter 1\nIt was a dark - and stormy night.\n\nCHAPTER TWO\nThe end.", out);
    std::fclose(out);
    long words = 0;
    int chapters = 0;
    Ao3Library::txtCounts(txt, &words, &chapters);
    if (words != 15 || chapters != 2) std::printf("txt: %ld words, %d chapters\n", words, chapters);
    CHECK(words == 15 && chapters == 2);  // the lone "-" isn't a word; the last line has no new line
  }

  if (failures) {
    std::printf("ao3 query: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("ao3 query: all tests passed\n");
  return 0;
}
