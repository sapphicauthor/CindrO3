// Reads the AO3 details of a fic (rating, fandom, words, chapters, summary...) out of its epub's text.
//
// A C++ port of AvesO3's Ao3Librarian scraper. It understands both kinds of AO3
// epub that AvesO3 supports:
//   * epubs downloaded from AO3 itself (the "preface" page uses <dt>Label:</dt><dd>value</dd>)
//   * Calibre + FanFicFare epubs (the "title page" uses <b>Label:</b> value<br/>)
//
// Pure string code (no engine, no files), unit-tested on a computer with the plugin's own fixtures
// (tests/test_ao3meta.cpp). Opening the epub is ao3_epub.h's job.
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace cindro3 {

// One fic's AO3 details.
struct Ao3Fic {
  std::string path;     // the epub (set by the indexer)
  std::string title, author, workId;
  char rating = '-';    // G, T, M, E, or - (not rated / unknown)
  char warning = '-';   // ! = warnings apply, B = creator chose not to warn, - = none
  std::vector<std::string> fandoms, categories, relationships, characters, tags;
  std::string series;
  int seriesPart = 0;   // 0 = not in a series / unknown
  long words = 0;
  int chapters = 0;
  int chaptersTotal = 0;  // 0 = unknown ("?")
  bool complete = false;
  std::string published, updated, summary;  // dates as YYYY-MM-DD
  std::string fandom() const { return fandoms.empty() ? std::string() : fandoms.front(); }
};

namespace ao3meta {

inline bool isSpace(unsigned char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r'; }
inline bool isDigit(unsigned char c) { return c >= '0' && c <= '9'; }
inline bool isAlpha(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
inline bool isAlnum(unsigned char c) { return isAlpha(c) || isDigit(c); }

inline std::string lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

inline std::string trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && isSpace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && isSpace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}

inline bool contains(const std::string& hay, const char* needle) { return hay.find(needle) != std::string::npos; }

inline std::string utf8(uint32_t cp) {
  std::string out;
  if (cp < 0x80) {
    out += static_cast<char>(cp);
  } else if (cp < 0x800) {
    out += static_cast<char>(0xC0 | (cp >> 6));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    out += static_cast<char>(0xE0 | (cp >> 12));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else {
    out += static_cast<char>(0xF0 | (cp >> 18));
    out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  }
  return out;
}

// Turns "&amp;", "&#8217;" and friends into the real characters (unknown ones are left as they are).
inline std::string decodeEntities(const std::string& s) {
  static const std::map<std::string, std::string> named = {
      {"amp", "&"},        {"lt", "<"},           {"gt", ">"},           {"quot", "\""},        {"apos", "'"},
      {"nbsp", " "},       {"ndash", "–"},   {"mdash", "—"},   {"hellip", "…"},  {"lsquo", "‘"},
      {"rsquo", "’"}, {"ldquo", "“"},   {"rdquo", "”"}};
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '&') {
      size_t j = i + 1;
      if (j < s.size() && s[j] == '#') ++j;
      while (j < s.size() && isAlnum(static_cast<unsigned char>(s[j]))) ++j;
      if (j < s.size() && s[j] == ';' && j > i + 1) {
        const std::string e = s.substr(i + 1, j - i - 1);
        std::string rep;
        bool ok = false;
        if (e[0] == '#') {
          long cp = -1;
          if (e.size() > 2 && (e[1] == 'x' || e[1] == 'X')) cp = std::strtol(e.c_str() + 2, nullptr, 16);
          else if (e.size() > 1) cp = std::strtol(e.c_str() + 1, nullptr, 10);
          if (cp > 0 && cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF)) {
            rep = cp == 0xA0 ? " " : utf8(static_cast<uint32_t>(cp));
            ok = true;
          }
        } else {
          auto it = named.find(lower(e));
          if (it != named.end()) {
            rep = it->second;
            ok = true;
          }
        }
        if (ok) {
          out += rep;
          i = j;
          continue;
        }
      }
    }
    out += s[i];
  }
  return out;
}

// Removes <tag ...> ... </tag> blocks (case-insensitive), replacing each with a space.
inline std::string dropBlocks(const std::string& html, const char* tag) {
  const std::string open = std::string("<") + tag, close = std::string("</") + tag + ">";
  const std::string low = lower(html);
  std::string out;
  size_t pos = 0;
  for (;;) {
    const size_t a = low.find(open, pos);
    if (a == std::string::npos) break;
    const size_t b = low.find(close, a);
    if (b == std::string::npos) break;
    out.append(html, pos, a - pos);
    out += ' ';
    pos = b + close.size();
  }
  out.append(html, pos, std::string::npos);
  return out;
}

inline bool breakingTag(const std::string& name) {
  static const char* const tags[] = {"p",  "div", "li", "ul",  "ol", "dl", "tr", "td", "th",
                                     "table", "br", "hr", "blockquote", "h1", "h2", "h3", "h4", "h5",
                                     "h6", "body", "html", "head", "section", "title"};
  for (const char* t : tags)
    if (name == t) return true;
  return false;
}

// A page of HTML as plain text, one line per block (paragraph, <br>, <dt> ...).
inline std::vector<std::string> htmlToText(std::string html) {
  // Comments, scripts and styles first.
  for (size_t a; (a = html.find("<!--")) != std::string::npos;) {
    const size_t b = html.find("-->", a + 4);
    if (b == std::string::npos) break;
    html.replace(a, b + 3 - a, " ");
  }
  html = dropBlocks(html, "script");
  html = dropBlocks(html, "style");
  // Tags: block tags (and <dt>, </dd>) end a line, inline tags become a space.
  std::string text;
  text.reserve(html.size());
  for (size_t i = 0; i < html.size(); ++i) {
    if (html[i] == '<') {
      size_t j = i + 1;
      const bool closing = j < html.size() && html[j] == '/';
      if (closing) ++j;
      if (j < html.size() && isAlpha(static_cast<unsigned char>(html[j]))) {
        size_t k = j;
        while (k < html.size() && isAlnum(static_cast<unsigned char>(html[k]))) ++k;
        const size_t end = html.find('>', k);
        if (end != std::string::npos) {
          const std::string name = lower(html.substr(j, k - j));
          const bool brk = breakingTag(name) || (!closing && name == "dt") || (closing && name == "dd");
          text += brk ? '\n' : ' ';
          i = end;
          continue;
        }
      }
    }
    text += html[i];
  }
  text = decodeEntities(text);
  std::vector<std::string> lines;
  size_t start = 0;
  while (start <= text.size()) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    std::string line;
    bool space = false;
    for (size_t i = start; i < end; ++i) {
      const unsigned char c = static_cast<unsigned char>(text[i]);
      if (isSpace(c) || c < 32 || c == 127) {
        space = true;
      } else {
        if (space) line += ' ';
        space = false;
        line += static_cast<char>(c);
      }
    }
    line = trim(line);
    // "Fluff , Angst" -> "Fluff, Angst"
    std::string tidy;
    for (size_t i = 0; i < line.size(); ++i) {
      if (line[i] == ' ' && i + 1 < line.size() && (line[i + 1] == ',' || line[i + 1] == ';')) continue;
      tidy += line[i];
    }
    if (!tidy.empty()) lines.push_back(tidy);
    start = end + 1;
  }
  return lines;
}

// Labels that start a "Label: value" line, longest first ("Fandoms" before "Fandom").
inline const std::vector<std::string>& labels() {
  static std::vector<std::string> l = [] {
    std::vector<std::string> v = {"Rating",        "Archive Warnings", "Archive Warning", "Warnings",   "Warning",
                                  "Category",      "Categories",       "Fandoms",         "Fandom",     "Relationships",
                                  "Relationship",  "Characters",       "Character",       "Additional Tags",
                                  "Genre",         "Language",         "Series",          "Stats",      "Status",
                                  "Summary",       "Published",        "Updated",         "Completed",  "Words",
                                  "Chapters",      "Title",            "Author",          "Publisher",  "Packaged",
                                  "Collections",   "Notes",            "Comments",        "Kudos",      "Hits",
                                  "Bookmarks"};
    std::stable_sort(v.begin(), v.end(), [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
    return v;
  }();
  return l;
}

// If the line starts with a known label and a colon: the label and the rest of the line.
inline bool matchLabel(const std::string& line, std::string* label, std::string* value) {
  const std::string low = lower(line);
  for (const std::string& l : labels()) {
    const std::string ll = lower(l);
    if (low.compare(0, ll.size(), ll) != 0) continue;
    size_t i = ll.size();
    while (i < line.size() && isSpace(static_cast<unsigned char>(line[i]))) ++i;
    if (i >= line.size() || line[i] != ':') continue;
    ++i;
    while (i < line.size() && isSpace(static_cast<unsigned char>(line[i]))) ++i;
    if (label) *label = l;
    if (value) *value = line.substr(i);
    return true;
  }
  return false;
}

inline std::string canonical(const std::string& label) {
  if (label == "Archive Warnings" || label == "Archive Warning" || label == "Warnings") return "Warning";
  if (label == "Categories") return "Category";
  if (label == "Fandoms") return "Fandom";
  if (label == "Relationships") return "Relationship";
  if (label == "Characters") return "Character";
  return label;
}

// Every "Label: value" pair. A label alone on its line takes its value from the next line (unless
// that's another label). The first value wins. "Summary" keeps all following lines up to the next label.
inline std::map<std::string, std::string> collectFields(const std::vector<std::string>& lines) {
  std::map<std::string, std::string> fields;
  std::string pending;
  for (size_t i = 0; i < lines.size(); ++i) {
    std::string label, value;
    if (matchLabel(lines[i], &label, &value)) {
      label = canonical(label);
      if (label == "Summary") {
        std::vector<std::string> parts;
        if (!value.empty()) parts.push_back(value);
        size_t j = i + 1;
        while (j < lines.size() && !matchLabel(lines[j], nullptr, nullptr)) parts.push_back(lines[j++]);
        if (!fields.count("Summary") && !parts.empty()) {
          std::string s;
          for (size_t k = 0; k < parts.size(); ++k) s += (k ? "\n" : "") + parts[k];
          fields["Summary"] = s;
        }
        i = j - 1;
        pending.clear();
      } else if (value.empty()) {
        pending = label;
      } else {
        pending.clear();
        if (!fields.count(label)) fields[label] = value;
      }
    } else if (!pending.empty()) {
      if (!fields.count(pending)) fields[pending] = lines[i];
      pending.clear();
    }
  }
  return fields;
}

// A comma separated tag list (AO3 tags can never contain commas).
inline std::vector<std::string> splitList(std::string s) {
  std::vector<std::string> out;
  if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);  // FanFicFare quoting
  size_t start = 0;
  while (start <= s.size()) {
    size_t end = s.find(',', start);
    if (end == std::string::npos) end = s.size();
    const std::string item = trim(s.substr(start, end - start));
    if (!item.empty()) out.push_back(item);
    start = end + 1;
  }
  return out;
}

inline char mapRating(const std::string& s) {
  const std::string l = lower(s);
  if (contains(l, "general")) return 'G';
  if (contains(l, "teen")) return 'T';
  if (contains(l, "mature")) return 'M';
  if (contains(l, "explicit")) return 'E';
  return '-';
}

inline char mapWarning(const std::string& s, bool present) {
  if (!present) return '-';
  const std::string l = lower(s);
  if (contains(l, "creator chose not to use") || contains(l, "choose not to use archive warnings")) return 'B';
  if (contains(l, "no archive warnings apply")) return '-';
  return s.size() > 3 ? '!' : '-';
}

// "Harry Potter/Draco Malfoy (Original Character)" -> "Harry Potter/Draco Malfoy"
inline std::string cleanRelationship(const std::string& rel) {
  std::string out;
  for (size_t i = 0; i < rel.size(); ++i) {
    if (rel[i] == '(') {
      int depth = 0;
      size_t j = i;
      for (; j < rel.size(); ++j) {
        if (rel[j] == '(') ++depth;
        else if (rel[j] == ')' && --depth == 0) break;
      }
      if (j < rel.size()) {  // balanced: drop it and the spaces before it
        while (!out.empty() && isSpace(static_cast<unsigned char>(out.back()))) out.pop_back();
        i = j;
        continue;
      }
    }
    out += rel[i];
  }
  std::string tidy;
  bool space = false;
  for (char c : out) {
    if (isSpace(static_cast<unsigned char>(c))) {
      space = true;
      continue;
    }
    if (space && !tidy.empty()) tidy += ' ';
    space = false;
    tidy += c;
  }
  return trim(tidy);
}

inline void parseSeries(const std::string& value, std::string* name, int* part) {
  name->clear();
  *part = 0;
  if (value.empty()) return;
  // Native AO3: "Part 2 of Series Title" (only the first series is kept).
  if ((value[0] == 'P' || value[0] == 'p') && lower(value).compare(0, 4, "part") == 0) {
    size_t i = 4, s0;
    while (i < value.size() && isSpace(static_cast<unsigned char>(value[i]))) ++i;
    s0 = i;
    while (i < value.size() && isDigit(static_cast<unsigned char>(value[i]))) ++i;
    if (i > s0 && i < value.size() && isSpace(static_cast<unsigned char>(value[i]))) {
      const int n = std::atoi(value.substr(s0, i - s0).c_str());
      while (i < value.size() && isSpace(static_cast<unsigned char>(value[i]))) ++i;
      if (value.compare(i, 2, "of") == 0 && i + 2 < value.size() && isSpace(static_cast<unsigned char>(value[i + 2]))) {
        std::string rest = trim(value.substr(i + 2));
        if (!rest.empty()) {
          // ", Part 3 of Another Series" and after: dropped.
          const std::string lr = lower(rest);
          for (size_t c = lr.find(','); c != std::string::npos; c = lr.find(',', c + 1)) {
            size_t k = c + 1;
            while (k < lr.size() && isSpace(static_cast<unsigned char>(lr[k]))) ++k;
            if (lr.compare(k, 4, "part") == 0) {
              rest = rest.substr(0, c);
              break;
            }
          }
          *name = trim(rest);
          *part = n;
          return;
        }
      }
    }
  }
  // FanFicFare: "Series Title [2]"
  const std::string t = trim(value);
  if (!t.empty() && t.back() == ']') {
    const size_t open = t.rfind('[');
    if (open != std::string::npos && open + 1 < t.size() - 1) {
      const std::string digits = t.substr(open + 1, t.size() - open - 2);
      if (!digits.empty() && std::all_of(digits.begin(), digits.end(), [](char c) { return isDigit(static_cast<unsigned char>(c)); })) {
        *name = trim(t.substr(0, open));
        *part = std::atoi(digits.c_str());
        return;
      }
    }
  }
  *name = t;
}

inline std::string join(const std::vector<std::string>& v, const char* sep) {
  std::string s;
  for (size_t i = 0; i < v.size(); ++i) s += (i ? sep : "") + v[i];
  return s;
}

// The native AO3 summary: the <blockquote> after a "Summary" heading.
inline std::string extractNativeSummary(const std::string& html) {
  size_t mark = std::string::npos;
  for (size_t p = html.find('>'); p != std::string::npos; p = html.find('>', p + 1)) {
    size_t i = p + 1;
    while (i < html.size() && isSpace(static_cast<unsigned char>(html[i]))) ++i;
    if (html.compare(i, 7, "Summary") != 0) continue;
    i += 7;
    while (i < html.size() && isSpace(static_cast<unsigned char>(html[i]))) ++i;
    if (i < html.size() && html[i] == '<') {
      mark = p;
      break;
    }
  }
  if (mark == std::string::npos) return "";
  const size_t bq = html.find("<blockquote", mark);
  if (bq == std::string::npos) return "";
  const size_t gt = html.find('>', bq);
  if (gt == std::string::npos) return "";
  const size_t end = html.find("</blockquote>", gt);
  if (end == std::string::npos) return "";
  return join(htmlToText(html.substr(gt + 1, end - gt - 1)), "\n");
}

// "archiveofourown.org/works/123456" -> "123456"
inline std::string findWorkId(const std::string& s) {
  for (size_t p = s.find("archiveofourown."); p != std::string::npos; p = s.find("archiveofourown.", p + 1)) {
    size_t i = p + 16;
    const size_t tld = i;
    while (i < s.size() && isAlpha(static_cast<unsigned char>(s[i]))) ++i;
    if (i == tld || s.compare(i, 7, "/works/") != 0) continue;
    i += 7;
    const size_t d = i;
    while (i < s.size() && isDigit(static_cast<unsigned char>(s[i]))) ++i;
    if (i > d) return s.substr(d, i - d);
  }
  return "";
}

// Inner text of every <tag ...>...</tag> (first `max` of them).
inline std::vector<std::string> elements(const std::string& xml, const char* tag, size_t max = 64) {
  std::vector<std::string> out;
  const std::string open = std::string("<") + tag, close = std::string("</") + tag + ">";
  for (size_t p = xml.find(open); p != std::string::npos && out.size() < max; p = xml.find(open, p + 1)) {
    const size_t after = p + open.size();
    if (after < xml.size() && !(xml[after] == '>' || isSpace(static_cast<unsigned char>(xml[after])))) continue;
    const size_t gt = xml.find('>', p);
    if (gt == std::string::npos) break;
    const size_t end = xml.find(close, gt);
    if (end == std::string::npos) break;
    out.push_back(xml.substr(gt + 1, end - gt - 1));
  }
  return out;
}

inline std::string stripTags(const std::string& s) {
  std::string out;
  bool in = false;
  for (char c : s) {
    if (c == '<') in = true;
    else if (c == '>') in = false;
    else if (!in) out += c;
  }
  return out;
}

// Finds "Label:" followed by spaces, returning where the value starts (npos if absent).
inline size_t after(const std::string& text, const char* label) {
  const size_t p = text.find(label);
  if (p == std::string::npos) return p;
  size_t i = p + std::char_traits<char>::length(label);
  while (i < text.size() && isSpace(static_cast<unsigned char>(text[i]))) ++i;
  return i;
}

inline std::string dateAfter(const std::string& text, const char* label) {
  for (size_t p = text.find(label); p != std::string::npos; p = text.find(label, p + 1)) {
    size_t i = p + std::char_traits<char>::length(label);
    while (i < text.size() && isSpace(static_cast<unsigned char>(text[i]))) ++i;
    if (i + 10 > text.size()) continue;
    const std::string d = text.substr(i, 10);
    bool ok = true;
    for (int k = 0; k < 10; ++k) ok &= (k == 4 || k == 7) ? d[k] == '-' : isDigit(static_cast<unsigned char>(d[k]));
    if (ok) return d;
  }
  return "";
}

// Words in plain text: runs of non-space characters with at least one letter or digit (so a lone
// "-" or "*" isn't a word), as a word processor counts them.
inline long countWords(const std::string& text) {
  long n = 0;
  bool inWord = false, hasAlnum = false;
  for (size_t i = 0; i <= text.size(); ++i) {
    const unsigned char c = i < text.size() ? static_cast<unsigned char>(text[i]) : ' ';
    if (isSpace(c)) {
      if (inWord && hasAlnum) ++n;
      inWord = hasAlnum = false;
    } else {
      inWord = true;
      hasAlnum = hasAlnum || isAlnum(c) || c >= 0x80;
    }
  }
  return n;
}

// What any EPUB's package (OPF) says about itself: title, authors, and (for books that aren't AO3
// fics, which are listed with just this) its description and subjects.
inline void opfBasics(const std::string& opf, Ao3Fic* b, bool descriptionToo = false) {
  const auto titles = elements(opf, "dc:title", 1);
  if (!titles.empty()) b->title = trim(decodeEntities(stripTags(titles[0])));
  std::vector<std::string> authors;
  for (const std::string& a : elements(opf, "dc:creator")) {
    const std::string t = trim(decodeEntities(stripTags(a)));
    if (!t.empty()) authors.push_back(t);
  }
  b->author = join(authors, ", ");
  if (!descriptionToo) return;
  const auto desc = elements(opf, "dc:description", 1);
  if (!desc.empty()) b->summary = trim(decodeEntities(stripTags(decodeEntities(desc[0]))));
  for (const std::string& s : elements(opf, "dc:subject")) {
    const std::string t = trim(decodeEntities(stripTags(s)));
    if (!t.empty()) b->tags.push_back(t);
  }
}

// Builds the fic from the OPF text and the first few pages of HTML. False if it isn't an AO3 fic.
inline bool parse(const std::string& opf, const std::vector<std::string>& pages, Ao3Fic* fic) {
  Ao3Fic b;
  // The OPF: title, authors, work id.
  opfBasics(opf, &b);
  b.workId = findWorkId(opf);
  // The pages, as text lines and "Label: value" fields.
  std::vector<std::string> lines;
  std::string htmlAll;
  for (size_t i = 0; i < pages.size(); ++i) {
    htmlAll += (i ? "\n" : "") + pages[i];
    for (std::string& l : htmlToText(pages[i])) lines.push_back(l);
  }
  const auto fields = collectFields(lines);
  const auto field = [&](const char* k) {
    auto it = fields.find(k);
    return it == fields.end() ? std::string() : it->second;
  };
  const std::string text = join(lines, "\n");
  if (b.workId.empty()) b.workId = findWorkId(htmlAll);
  b.rating = mapRating(field("Rating"));
  b.warning = mapWarning(field("Warning"), fields.count("Warning") > 0);
  // Native AO3 has "Fandom:" (and its "Category:" means M/M, F/F...); FanFicFare puts the fandom in
  // "Category:".
  if (fields.count("Fandom")) {
    b.fandoms = splitList(field("Fandom"));
    b.categories = splitList(field("Category"));
  } else {
    b.fandoms = splitList(field("Category"));
  }
  for (const std::string& r : splitList(field("Relationship"))) {
    const std::string c = cleanRelationship(r);
    if (!c.empty()) b.relationships.push_back(c);
  }
  b.characters = splitList(field("Character"));
  b.tags = splitList(fields.count("Additional Tags") ? field("Additional Tags") : field("Genre"));  // Genre: FanFicFare
  parseSeries(field("Series"), &b.series, &b.seriesPart);
  // AO3's "Stats:" line holds several labels at once, so these are searched anywhere.
  if (size_t i = after(text, "Words:"); i != std::string::npos) {
    std::string d;
    while (i < text.size() && (isDigit(static_cast<unsigned char>(text[i])) || text[i] == ',' || text[i] == '.')) {
      if (isDigit(static_cast<unsigned char>(text[i]))) d += text[i];
      ++i;
    }
    b.words = d.empty() ? 0 : std::atol(d.c_str());
  }
  b.published = dateAfter(text, "Published:");
  b.updated = dateAfter(text, "Updated:");
  if (b.updated.empty()) b.updated = dateAfter(text, "Completed:");
  if (b.updated.empty()) b.updated = b.published;
  const bool inProgress = contains(text, "In-Progress");
  bool chaptersSlash = false;
  if (size_t i = after(text, "Chapters:"); i != std::string::npos) {
    size_t d = i;
    while (i < text.size() && isDigit(static_cast<unsigned char>(text[i]))) ++i;
    if (i > d) {
      b.chapters = std::atoi(text.substr(d, i - d).c_str());
      size_t k = i;
      while (k < text.size() && isSpace(static_cast<unsigned char>(text[k]))) ++k;
      if (k < text.size() && text[k] == '/') {
        ++k;
        while (k < text.size() && isSpace(static_cast<unsigned char>(text[k]))) ++k;
        size_t t = k;
        while (t < text.size() && (isDigit(static_cast<unsigned char>(text[t])) || text[t] == '?')) ++t;
        if (t > k) {
          chaptersSlash = true;
          const std::string total = text.substr(k, t - k);
          b.chaptersTotal = total.find('?') == std::string::npos ? std::atoi(total.c_str()) : 0;
          b.complete = b.chaptersTotal > 0 && b.chapters == b.chaptersTotal;
        }
      }
    }
  }
  if (!chaptersSlash) {
    const std::string status = lower(field("Status"));
    // A Status field decides on its own: "Completed" counts, "Incomplete" doesn't (it contains
    // "complete" too). Without one, a fic is finished unless the text says In-Progress.
    b.complete = status.empty() ? !inProgress : contains(status, "complete") && !contains(status, "incomplete");
  }
  std::string summary = extractNativeSummary(htmlAll);
  if (summary.empty()) summary = field("Summary");
  if (summary.size() > 2000) {
    size_t cut = 2000;
    while (cut > 0 && (static_cast<unsigned char>(summary[cut]) & 0xC0) == 0x80) --cut;  // keep UTF-8 whole
    summary = summary.substr(0, cut) + "…";
  }
  b.summary = summary;
  if (b.words == 0 && b.workId.empty()) return false;
  *fic = b;
  return true;
}

// Resolves "../Text/page.xhtml" against the OPF's folder (and decodes %20).
inline std::string resolvePath(const std::string& baseDir, std::string href) {
  if (const size_t h = href.find('#'); h != std::string::npos) href.resize(h);
  std::string dec;
  for (size_t i = 0; i < href.size(); ++i) {
    if (href[i] == '%' && i + 2 < href.size() && std::isxdigit(static_cast<unsigned char>(href[i + 1])) &&
        std::isxdigit(static_cast<unsigned char>(href[i + 2]))) {
      dec += static_cast<char>(std::strtol(href.substr(i + 1, 2).c_str(), nullptr, 16));
      i += 2;
    } else {
      dec += href[i];
    }
  }
  std::vector<std::string> parts;
  const std::string all = baseDir + dec;
  size_t start = 0;
  while (start <= all.size()) {
    size_t end = all.find('/', start);
    if (end == std::string::npos) end = all.size();
    const std::string p = all.substr(start, end - start);
    if (p == "..") {
      if (!parts.empty()) parts.pop_back();
    } else if (!p.empty() && p != ".") {
      parts.push_back(p);
    }
    start = end + 1;
  }
  return join(parts, "/");
}

// The value of attribute `name` in a tag ("..." or '...'); empty if absent. `spaceBefore`: the
// attribute name must follow whitespace (so "id" doesn't match "data-id").
inline std::string attr(const std::string& tag, const char* name, bool spaceBefore) {
  const size_t n = std::char_traits<char>::length(name);
  for (size_t p = tag.find(name); p != std::string::npos; p = tag.find(name, p + 1)) {
    if (spaceBefore && (p == 0 || !isSpace(static_cast<unsigned char>(tag[p - 1])))) continue;
    size_t i = p + n;
    while (i < tag.size() && isSpace(static_cast<unsigned char>(tag[i]))) ++i;
    if (i >= tag.size() || tag[i] != '=') continue;
    ++i;
    while (i < tag.size() && isSpace(static_cast<unsigned char>(tag[i]))) ++i;
    if (i >= tag.size() || (tag[i] != '"' && tag[i] != '\'')) continue;
    const char q = tag[i];
    const size_t e = tag.find(q, i + 1);
    if (e == std::string::npos) return "";
    return tag.substr(i + 1, e - i - 1);
  }
  return "";
}

// The first `count` pages of the spine (reading order), as paths inside the epub.
inline std::vector<std::string> spinePaths(const std::string& opf, const std::string& opfPath, size_t count) {
  const size_t slash = opfPath.rfind('/');
  const std::string baseDir = slash == std::string::npos ? "" : opfPath.substr(0, slash + 1);
  std::map<std::string, std::string> manifest;
  const auto tags = [&](const char* open) {
    std::vector<std::string> out;
    const size_t n = std::char_traits<char>::length(open);
    for (size_t p = opf.find(open); p != std::string::npos; p = opf.find(open, p + 1)) {
      if (p + n >= opf.size() || !isSpace(static_cast<unsigned char>(opf[p + n]))) continue;
      const size_t gt = opf.find('>', p);
      if (gt == std::string::npos) break;
      out.push_back(opf.substr(p, gt - p + 1));
    }
    return out;
  };
  for (const std::string& item : tags("<item")) {
    const std::string id = attr(item, "id", true), href = attr(item, "href", false);
    if (!id.empty() && !href.empty()) manifest[id] = href;
  }
  std::vector<std::string> paths;
  for (const std::string& ref : tags("<itemref")) {
    const std::string idref = attr(ref, "idref", false);
    auto it = manifest.find(idref);
    if (it == manifest.end()) continue;
    paths.push_back(resolvePath(baseDir, it->second));
    if (paths.size() >= count) break;
  }
  return paths;
}

}  // namespace ao3meta
}  // namespace cindro3
