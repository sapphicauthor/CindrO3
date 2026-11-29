// The AO3 Library's Sort & Filter: which fics are shown, and in what order. A port of AvesO3's
// Ao3SortFilterState.h, Ao3LibraryQuery.h and Ao3LibraryActivity's passesFilter / resortViewEntries
// (AvesO3 Picco repo: src/), on the Kindle's full index instead of AvesO3's compact records:
//
//   * Fandom (and then Relationship, or "None" for gen fics). A crossover matches any of its
//     fandoms (AvesO3 keeps only the first).
//   * Title starts / Author starts: a set of initials (0-9, A-Z, & for anything else); accented
//     Latin letters count as their base letter.
//   * Status ticks: Unread, Reading, Finished, Waiting for Chapter, New Chapter Available; WIP,
//     Completed in AO3; Favorite. Inside a group any ticked row matches; "All" needs every group
//     that has a tick, "Any" one of them.
//   * Text or tag: words (any one is enough), "quoted phrases", and -exclusions, matched without
//     case in the title, author, series, fandoms, relationships, characters and tags.
//   * Sort by Title, Author, Word Count, Date Added or Series (series parts always in order, fics
//     without a series last); Ascending or Descending.
//
// The choices are kept in /mnt/us/cindro3/ao3/view.cfg.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "ao3_library.h"
#include "settings.h"

namespace cindro3 {

// Reading statuses (AvesO3's BookStatus).
enum Ao3Status { kUnread = 0, kReading = 1, kFinished = 2, kWaiting = 3, kNewChapter = 4, kForLater = 5 };
inline const char* ao3StatusLabel(int s) {
  switch (s) {
    case kReading: return "Reading";
    case kFinished: return "Finished";
    case kWaiting: return "Waiting for Chapter";
    case kNewChapter: return "New Chapter Available";
    case kForLater: return "Marked for Later";
    default: return "Unread";
  }
}

enum class Ao3Sort { Title = 0, Author = 1, Words = 2, Added = 3, Series = 4, Updated = 5, Fandom = 6 };
inline const char* ao3SortLabel(Ao3Sort s) {
  switch (s) {
    case Ao3Sort::Author: return "Author";
    case Ao3Sort::Words: return "Word Count";
    case Ao3Sort::Added: return "Date Added";
    case Ao3Sort::Series: return "Series";
    case Ao3Sort::Updated: return "Date Updated";
    case Ao3Sort::Fandom: return "Fandom";
    default: return "Title";
  }
}
// The order a tap on "Sort By" steps through (as AvesO3's).
inline Ao3Sort ao3NextSort(Ao3Sort s) {
  switch (s) {
    case Ao3Sort::Title: return Ao3Sort::Author;
    case Ao3Sort::Author: return Ao3Sort::Words;
    case Ao3Sort::Words: return Ao3Sort::Added;
    case Ao3Sort::Added: return Ao3Sort::Updated;
    case Ao3Sort::Updated: return Ao3Sort::Series;
    case Ao3Sort::Series: return Ao3Sort::Fandom;
    default: return Ao3Sort::Title;
  }
}

constexpr uint8_t kPubWip = 0x01, kPubComplete = 0x02;
constexpr int kInitialOtherBit = 36;  // bits 0-9 digits, 10-35 A-Z, 36 '&' (anything else)

struct Ao3Filter {
  std::string fandom, relationship;
  bool relationshipNone = false;  // only fics with no relationship (gen)
  Ao3Sort sort = Ao3Sort::Title;
  bool ascending = true;
  uint64_t titleInitials = 0, authorInitials = 0;
  uint8_t statusMask = 0;       // bit n = status n (Unread .. New Chapter)
  uint8_t publicationMask = 0;  // kPubWip, kPubComplete
  bool favoriteOnly = false;
  bool combineAny = false;      // false = All, true = Any
  std::string text;
  std::string tag;              // a tag (or character / relationship) tapped on a card: exact match
  std::string character;        // AO3's Characters filter

  bool filtering() const {
    return !fandom.empty() || titleInitials || authorInitials || statusMask || publicationMask || favoriteOnly ||
           !text.empty() || !tag.empty() || !character.empty();
  }
  int statusTicks() const {
    int n = favoriteOnly ? 1 : 0;
    for (int b = 0; b < 5; ++b) n += (statusMask >> b) & 1;
    return n + (publicationMask & kPubWip ? 1 : 0) + (publicationMask & kPubComplete ? 1 : 0);
  }
  void clearFandom() {
    fandom.clear();
    relationship.clear();
    relationshipNone = false;
  }
  void clearStatus() {
    statusMask = publicationMask = 0;
    favoriteOnly = combineAny = false;
  }
  void clearAll() {  // the filters, not the sort
    clearFandom();
    titleInitials = authorInitials = 0;
    clearStatus();
    text.clear();
    tag.clear();
    character.clear();
  }
  bool operator==(const Ao3Filter& o) const {
    return fandom == o.fandom && relationship == o.relationship && relationshipNone == o.relationshipNone &&
           sort == o.sort && ascending == o.ascending && titleInitials == o.titleInitials &&
           authorInitials == o.authorInitials && statusMask == o.statusMask &&
           publicationMask == o.publicationMask && favoriteOnly == o.favoriteOnly && combineAny == o.combineAny &&
           text == o.text && tag == o.tag && character == o.character;
  }
  bool operator!=(const Ao3Filter& o) const { return !(*this == o); }

  void load(const std::string& path) {
    SettingsFile f;
    *this = Ao3Filter();
    if (!f.load(path)) return;
    fandom = f.get("fandom");
    relationship = f.get("relationship");
    relationshipNone = f.get("relationship_none") == "1";
    const int s = std::atoi(f.get("sort", "0").c_str());
    sort = s >= 0 && s <= 6 ? static_cast<Ao3Sort>(s) : Ao3Sort::Title;
    ascending = f.get("ascending", "1") == "1";
    titleInitials = std::strtoull(f.get("title_initials", "0").c_str(), nullptr, 16);
    authorInitials = std::strtoull(f.get("author_initials", "0").c_str(), nullptr, 16);
    statusMask = static_cast<uint8_t>(std::atoi(f.get("status_mask", "0").c_str()) & 0x1F);
    publicationMask = static_cast<uint8_t>(std::atoi(f.get("publication_mask", "0").c_str()) & 0x03);
    favoriteOnly = f.get("favorite_only") == "1";
    combineAny = f.get("combine") == "any";
    text = f.get("text");
    tag = f.get("tag");
    character = f.get("character");
    if (fandom.empty()) {
      relationship.clear();
      relationshipNone = false;
    }
  }
  bool save(const std::string& path) const {
    SettingsFile f;
    char hex[24];
    f.set("fandom", fandom);
    f.set("relationship", relationship);
    f.set("relationship_none", relationshipNone ? "1" : "0");
    f.setInt("sort", static_cast<int>(sort));
    f.set("ascending", ascending ? "1" : "0");
    std::snprintf(hex, sizeof(hex), "%llx", static_cast<unsigned long long>(titleInitials));
    f.set("title_initials", hex);
    std::snprintf(hex, sizeof(hex), "%llx", static_cast<unsigned long long>(authorInitials));
    f.set("author_initials", hex);
    f.setInt("status_mask", statusMask);
    f.setInt("publication_mask", publicationMask);
    f.set("favorite_only", favoriteOnly ? "1" : "0");
    f.set("combine", combineAny ? "any" : "all");
    f.set("text", text);
    f.set("tag", tag);
    f.set("character", character);
    return f.save(path);
  }
};

// --- Initials (Title starts / Author starts) ---------------------------------------------------

inline int initialBit(unsigned char c) {
  if (c >= 'a' && c <= 'z') c = static_cast<unsigned char>(c - 32);
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'Z') return 10 + (c - 'A');
  if (c == 0) return -1;
  return kInitialOtherBit;
}

// Accented Latin letters fold onto A-Z; anything else stays on '&'.
inline char foldLatin(uint32_t cp) {
  if ((cp >= 0xC0 && cp <= 0xC6) || (cp >= 0xE0 && cp <= 0xE6) || (cp >= 0x100 && cp <= 0x105)) return 'A';
  if (cp == 0xC7 || cp == 0xE7 || (cp >= 0x106 && cp <= 0x10D)) return 'C';
  if (cp == 0xD0 || cp == 0xF0 || (cp >= 0x10E && cp <= 0x111)) return 'D';
  if ((cp >= 0xC8 && cp <= 0xCB) || (cp >= 0xE8 && cp <= 0xEB) || (cp >= 0x112 && cp <= 0x11B)) return 'E';
  if (cp >= 0x11C && cp <= 0x123) return 'G';
  if ((cp >= 0xCC && cp <= 0xCF) || (cp >= 0xEC && cp <= 0xEF) || (cp >= 0x128 && cp <= 0x133)) return 'I';
  if (cp >= 0x139 && cp <= 0x142) return 'L';
  if (cp == 0xD1 || cp == 0xF1 || (cp >= 0x143 && cp <= 0x148)) return 'N';
  if ((cp >= 0xD2 && cp <= 0xD6) || cp == 0xD8 || (cp >= 0xF2 && cp <= 0xF6) || cp == 0xF8 ||
      (cp >= 0x14C && cp <= 0x153))
    return 'O';
  if (cp >= 0x154 && cp <= 0x159) return 'R';
  if (cp == 0xDF || (cp >= 0x15A && cp <= 0x161)) return 'S';
  if (cp >= 0x162 && cp <= 0x167) return 'T';
  if ((cp >= 0xD9 && cp <= 0xDC) || (cp >= 0xF9 && cp <= 0xFC) || (cp >= 0x168 && cp <= 0x173)) return 'U';
  if (cp == 0xDD || cp == 0xFD || cp == 0xFF || cp == 0x178 || cp == 0x176 || cp == 0x177) return 'Y';
  if (cp >= 0x179 && cp <= 0x17E) return 'Z';
  return 0;
}

inline int initialBitOf(const std::string& s) {
  if (s.empty()) return -1;
  const unsigned char c0 = static_cast<unsigned char>(s[0]);
  if (c0 < 0x80) return initialBit(c0);
  if ((c0 & 0xE0) == 0xC0 && s.size() > 1 && (static_cast<unsigned char>(s[1]) & 0xC0) == 0x80) {
    const uint32_t cp = (uint32_t(c0 & 0x1F) << 6) | (static_cast<unsigned char>(s[1]) & 0x3F);
    const char base = foldLatin(cp);
    if (base >= 'A' && base <= 'Z') return 10 + (base - 'A');
  }
  return kInitialOtherBit;
}

inline bool initialPasses(uint64_t mask, const std::string& s) {
  if (mask == 0) return true;
  const int bit = initialBitOf(s);
  return bit >= 0 && (mask & (uint64_t{1} << bit)) != 0;
}

// "Any", or the chosen initials ("A C 7 &"), shortened past 18 letters.
inline std::string formatInitialMask(uint64_t mask) {
  if (mask == 0) return "Any";
  std::string out;
  const auto push = [&](char c) {
    if (!out.empty()) out += ' ';
    out += c;
  };
  for (int d = 0; d <= 9; ++d)
    if (mask & (uint64_t{1} << d)) push(static_cast<char>('0' + d));
  for (int l = 0; l < 26; ++l)
    if (mask & (uint64_t{1} << (10 + l))) push(static_cast<char>('A' + l));
  if (mask & (uint64_t{1} << kInitialOtherBit)) push('&');
  if (out.size() > 18) out = out.substr(0, 15) + "..";
  return out;
}

// --- Text or tag search ------------------------------------------------------------------------

// Keeps quotes (they mark a phrase); spaces outside quotes are trimmed and squeezed.
inline std::string sanitizeTextQuery(const std::string& q) {
  std::string out;
  bool space = true, inQuote = false;
  for (char c : q) {
    if (c == '\n' || c == '\t' || c == '\r') c = ' ';
    if (c == '"') {
      inQuote = !inQuote;
      space = false;
      out += c;
    } else if (c == ' ' && !inQuote) {
      if (!space) out += ' ';
      space = true;
    } else {
      space = false;
      out += c;
    }
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

struct SearchToken {
  std::string text;  // lower case
  bool exclude = false;
};

// "river castle" is two words, either is enough; "red castle" in quotes is one phrase; a minus
// before a word or phrase rejects a fic that has it (a hyphen inside a word is not a minus).
inline std::vector<SearchToken> parseSearchTokens(const std::string& q) {
  std::vector<SearchToken> out;
  size_t p = 0;
  const auto alnum = [](char c) { return ao3meta::isAlnum(static_cast<unsigned char>(c)) || (c & 0x80); };
  while (p < q.size()) {
    while (p < q.size() && q[p] == ' ') ++p;
    if (p >= q.size()) break;
    bool exclude = false;
    if (q[p] == '-' && p + 1 < q.size() && (q[p + 1] == '"' || alnum(q[p + 1]))) {
      exclude = true;
      ++p;
    }
    bool phrase = false;
    if (p < q.size() && q[p] == '"') {
      phrase = true;
      ++p;
    }
    const size_t start = p;
    while (p < q.size() && (phrase ? q[p] != '"' : q[p] != ' ')) ++p;
    std::string text = q.substr(start, p - start);
    if (p < q.size() && q[p] == '"') ++p;
    if (text.empty() || text == "-") continue;
    out.push_back({ao3meta::lower(text), exclude});
  }
  return out;
}

// --- Matching and sorting ----------------------------------------------------------------------

inline bool sameText(const std::string& a, const std::string& b) { return ao3meta::lower(a) == ao3meta::lower(b); }

inline bool ao3Passes(const Ao3Entry& e, const Ao3Filter& f, const std::vector<SearchToken>& tokens) {
  const Ao3Fic& b = e.fic;
  const bool fic = e.kind == Ao3Entry::Fic;
  if (!fic && !f.fandom.empty()) return false;  // no fandom to match
  if (!f.fandom.empty()) {
    if (std::none_of(b.fandoms.begin(), b.fandoms.end(), [&](const std::string& x) { return sameText(x, f.fandom); }))
      return false;
    if (f.relationshipNone) {
      if (!b.relationships.empty()) return false;
    } else if (!f.relationship.empty()) {
      if (std::none_of(b.relationships.begin(), b.relationships.end(),
                       [&](const std::string& x) { return sameText(x, f.relationship); }))
        return false;
    }
  }
  if (!f.tag.empty()) {
    const auto has = [&](const std::vector<std::string>& list) {
      return std::any_of(list.begin(), list.end(), [&](const std::string& x) { return sameText(x, f.tag); });
    };
    if (!has(b.tags) && !has(b.characters) && !has(b.relationships)) return false;
  }
  if (!f.character.empty() && std::none_of(b.characters.begin(), b.characters.end(),
                                           [&](const std::string& x) { return sameText(x, f.character); }))
    return false;
  if (!initialPasses(f.titleInitials, b.title)) return false;
  if (!initialPasses(f.authorInitials, b.author)) return false;

  const bool statusOn = f.statusMask != 0, pubOn = f.publicationMask != 0, favOn = f.favoriteOnly;
  if (statusOn || pubOn || favOn) {
    int status = e.status;
    if (status == kForLater || status < 0 || status > 5) status = kUnread;  // Marked for Later counts as Unread
    const bool statusHit = statusOn && (f.statusMask & (1u << status)) != 0;
    // Only AO3 fics are WIP or Completed; other books are neither.
    const bool pubHit = fic && (((f.publicationMask & kPubWip) && !b.complete) || ((f.publicationMask & kPubComplete) && b.complete));
    const bool favHit = favOn && e.favorite;
    if (f.combineAny) {
      if (!statusHit && !pubHit && !favHit) return false;
    } else if ((statusOn && !statusHit) || (pubOn && !pubHit) || (favOn && !favHit)) {
      return false;
    }
  }

  if (!tokens.empty()) {
    std::string hay = b.title + '\n' + b.author + '\n' + b.series;
    for (const auto* list : {&b.fandoms, &b.relationships, &b.characters, &b.tags})
      for (const std::string& s : *list) hay += '\n' + s;
    hay = ao3meta::lower(hay);
    bool hasInclude = false, included = false;
    for (const SearchToken& t : tokens) {
      const bool found = hay.find(t.text) != std::string::npos;
      if (t.exclude && found) return false;
      if (!t.exclude) {
        hasInclude = true;
        included = included || found;
      }
    }
    if (hasInclude && !included) return false;
  }
  return true;
}

// What to show (indexes into lib.entries), filtered and sorted: the AO3 fics and, listed with them,
// every other book the indexer found (with whatever details it could find). AO3-only filters
// (fandom, WIP / Completed) leave those out; the rest apply to every book.
inline std::vector<size_t> ao3View(const Ao3Library& lib, const Ao3Filter& f) {
  const std::vector<SearchToken> tokens = parseSearchTokens(f.text);
  std::vector<size_t> rows;
  for (size_t i = 0; i < lib.entries.size(); ++i)
    if (lib.entries[i].kind != Ao3Entry::Failed && ao3Passes(lib.entries[i], f, tokens)) rows.push_back(i);  // not unopenable ones
  // Sort keys, worked out once.
  std::vector<std::string> title(lib.entries.size()), author(lib.entries.size()), series(lib.entries.size()),
      fandom(lib.entries.size());
  for (size_t i : rows) {
    fandom[i] = ao3meta::lower(lib.entries[i].fic.fandom());
    title[i] = ao3meta::lower(lib.entries[i].fic.title);
    author[i] = ao3meta::lower(lib.entries[i].fic.author);
    series[i] = ao3meta::lower(lib.entries[i].fic.series);
  }
  const bool up = f.ascending;
  std::stable_sort(rows.begin(), rows.end(), [&](size_t a, size_t b) {
    const Ao3Entry& x = lib.entries[a];
    const Ao3Entry& y = lib.entries[b];
    switch (f.sort) {
      case Ao3Sort::Author:
        if (author[a] != author[b]) return up ? author[a] < author[b] : author[a] > author[b];
        break;
      case Ao3Sort::Words:
        if (x.fic.words != y.fic.words) return up ? x.fic.words < y.fic.words : x.fic.words > y.fic.words;
        break;
      case Ao3Sort::Added:
        if (x.added != y.added) return up ? x.added < y.added : x.added > y.added;
        break;
      case Ao3Sort::Fandom: {  // by (first) fandom, then title; books without one last
        const bool xf = !fandom[a].empty(), yf = !fandom[b].empty();
        if (xf != yf) return xf;
        if (fandom[a] != fandom[b]) return up ? fandom[a] < fandom[b] : fandom[a] > fandom[b];
        break;
      }
      case Ao3Sort::Updated: {  // AO3's updated date (else published), newest first when descending
        const std::string& xu = x.fic.updated.empty() ? x.fic.published : x.fic.updated;
        const std::string& yu = y.fic.updated.empty() ? y.fic.published : y.fic.updated;
        if (xu.empty() != yu.empty()) return !xu.empty();  // books without a date go last
        if (xu != yu) return up ? xu < yu : xu > yu;
        break;
      }
      case Ao3Sort::Series: {
        const bool xs = !series[a].empty(), ys = !series[b].empty();
        if (xs != ys) return xs;  // fics without a series go last
        if (series[a] != series[b]) return up ? series[a] < series[b] : series[a] > series[b];
        if (x.fic.seriesPart != y.fic.seriesPart) return x.fic.seriesPart < y.fic.seriesPart;  // parts in order
        break;
      }
      case Ao3Sort::Title:
        if (title[a] != title[b]) return up ? title[a] < title[b] : title[a] > title[b];
        return a < b;
    }
    return title[a] < title[b];  // ties: by title
  });
  return rows;
}

// The library's quick Sort drop-down: each choice is a sort and an order.
struct Ao3SortChoice {
  const char* label;
  Ao3Sort sort;
  bool ascending;
};
inline const std::vector<Ao3SortChoice>& ao3SortChoices() {
  static const std::vector<Ao3SortChoice> choices = {
      {"Title A\xE2\x80\x93Z", Ao3Sort::Title, true},     {"Title Z\xE2\x80\x93" "A", Ao3Sort::Title, false},
      {"Author A\xE2\x80\x93Z", Ao3Sort::Author, true},   {"Author Z\xE2\x80\x93" "A", Ao3Sort::Author, false},
      {"Shortest First", Ao3Sort::Words, true},           {"Longest First", Ao3Sort::Words, false},
      {"Recently Updated", Ao3Sort::Updated, false},     {"Newest Added", Ao3Sort::Added, false},
      {"Oldest Added", Ao3Sort::Added, true},            {"Series", Ao3Sort::Series, true},
      {"Fandom A\xE2\x80\x93Z", Ao3Sort::Fandom, true},
  };
  return choices;
}
// The drop-down's name for the current sort ("" if Sort & Filter set one it doesn't list).
inline const char* ao3SortChoiceLabel(const Ao3Filter& f) {
  for (const Ao3SortChoice& c : ao3SortChoices())
    if (c.sort == f.sort && c.ascending == f.ascending) return c.label;
  return "";
}

// Every fandom (or, for one fandom, every relationship) with how many fics have it, by name.
struct Ao3Count {
  std::string name;
  int count = 0;
};
inline std::vector<Ao3Count> ao3Fandoms(const Ao3Library& lib) {
  std::map<std::string, Ao3Count> m;  // keyed by lower case, so "Marvel" and "marvel" are one
  for (const Ao3Entry& e : lib.entries) {
    if (e.kind != Ao3Entry::Fic) continue;
    for (const std::string& f : e.fic.fandoms) {
      Ao3Count& c = m[ao3meta::lower(f)];
      if (c.name.empty()) c.name = f;
      ++c.count;
    }
  }
  std::vector<Ao3Count> out;
  for (auto& kv : m) out.push_back(kv.second);
  return out;
}
// Every character (in `fandom`, or in all fics when it's empty), with how many fics have them.
inline std::vector<Ao3Count> ao3Characters(const Ao3Library& lib, const std::string& fandom) {
  std::map<std::string, Ao3Count> m;
  for (const Ao3Entry& e : lib.entries) {
    if (e.kind != Ao3Entry::Fic) continue;
    if (!fandom.empty() && std::none_of(e.fic.fandoms.begin(), e.fic.fandoms.end(),
                                        [&](const std::string& x) { return sameText(x, fandom); }))
      continue;
    for (const std::string& c : e.fic.characters) {
      Ao3Count& n = m[ao3meta::lower(c)];
      if (n.name.empty()) n.name = c;
      ++n.count;
    }
  }
  std::vector<Ao3Count> out;
  for (auto& kv : m) out.push_back(kv.second);
  return out;
}
// `gen` is how many fics in the fandom have no relationship (offered as "None").
inline std::vector<Ao3Count> ao3Relationships(const Ao3Library& lib, const std::string& fandom, int& gen) {
  std::map<std::string, Ao3Count> m;
  gen = 0;
  for (const Ao3Entry& e : lib.entries) {
    if (e.kind != Ao3Entry::Fic) continue;
    if (std::none_of(e.fic.fandoms.begin(), e.fic.fandoms.end(), [&](const std::string& x) { return sameText(x, fandom); }))
      continue;
    if (e.fic.relationships.empty()) ++gen;
    for (const std::string& r : e.fic.relationships) {
      Ao3Count& c = m[ao3meta::lower(r)];
      if (c.name.empty()) c.name = r;
      ++c.count;
    }
  }
  std::vector<Ao3Count> out;
  for (auto& kv : m) out.push_back(kv.second);
  return out;
}

}  // namespace cindro3
