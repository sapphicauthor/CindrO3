// The AO3 Library's index: every epub found in the chosen folder, with its AO3 details — the native
// app's version of AvesO3's Ao3Librarian index (AvesO3 Picco repo: src/Ao3Librarian.*, Ao3CompactIndexRecord.h).
//
// Stored as /mnt/us/cindro3/ao3/index.tsv: a header row naming the columns, then one row per book,
// tab-separated (tabs, new lines and backslashes in values are escaped). Unknown columns are ignored,
// so newer versions can add some. Saved crash-safely (written to a new file, then swapped in).
//
// Every epub seen gets a row, AO3 or not, so an unchanged book (same size and modification time) is
// never read twice; books that failed are tried again next time; rows for books that are gone are
// dropped. Indexing runs a book at a time (`step()`), so the app can show progress and stay
// responsive (and fall asleep) in between. The Kindle has plenty of memory, so there's no book cap.
#pragma once

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "ao3_epub.h"
#include "book_storage.h"

namespace cindro3 {

struct Ao3Entry {
  enum Kind { Fic, Other, Failed };
  Kind kind = Other;
  Ao3Fic fic;              // fic.path is always set
  long long size = 0, mtime = 0;
  std::string failure;     // which step failed (Failed only)
  // Yours, kept across re-indexing:
  int status = 0;          // reading status (ao3_query.h's Ao3Status; 0 = Unread)
  bool favorite = false;
  long long added = 0;     // 1, 2, 3... in the order books were first indexed ("Date Added")
};

class Ao3Library {
 public:
  std::vector<Ao3Entry> entries;
  std::vector<std::string> neverIndex;  // folders (full paths) indexing skips (Settings > Library)

  // Counts from the last (or current) indexing run.
  struct Run {
    size_t total = 0, done = 0, added = 0, changed = 0, unchanged = 0, notAo3 = 0, failed = 0, removed = 0;
  };
  Run run;

  void setFolder(const std::string& dataDir) {
    dir_ = dataDir + "/ao3";
    makeFolders(dir_);
  }
  std::string indexPath() const { return dir_ + "/index.tsv"; }
  std::string failuresPath() const { return dir_ + "/failures.log"; }
  std::string viewPath() const { return dir_ + "/view.cfg"; }
  std::string laterPath() const { return dir_ + "/later.txt"; }
  // Your marks (status and favorite) for each fic, kept apart from the big index so changing a
  // status rewrites only this small file: one "path<TAB>status<TAB>favorite" line per book that
  // isn't plain unread. When it exists it's what counts (the index's own status/favorite columns
  // are only a fallback for an index from before 0.27.0).
  std::string marksPath() const { return dir_ + "/marks.tsv"; }

  // --- For Later (AvesO3's Marked for Later): a queue of up to 10 books, oldest first ---------------
  static constexpr int kLaterMax = 10;
  std::vector<std::string> later;

  void loadLater() {
    later.clear();
    if (FILE* f = std::fopen(laterPath().c_str(), "r")) {
      char buf[4096];
      while (std::fgets(buf, sizeof(buf), f)) {
        std::string line = buf;
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
        if (!line.empty() && static_cast<int>(later.size()) < kLaterMax) later.push_back(line);
      }
      std::fclose(f);
    }
  }
  bool saveLater() const {  // crash-safe, like the index
    const std::string path = laterPath(), temp = path + ".new";
    FILE* f = std::fopen(temp.c_str(), "w");
    if (!f) return false;
    bool ok = true;
    for (const std::string& p : later) ok &= std::fprintf(f, "%s\n", p.c_str()) > 0;
    ok &= std::fflush(f) == 0 && fsync(fileno(f)) == 0;
    ok &= std::fclose(f) == 0;
    if (!ok || std::rename(temp.c_str(), path.c_str()) != 0) {
      std::remove(temp.c_str());
      return false;
    }
    return true;
  }
  // 1-based place in the queue, or 0.
  int laterPosition(const std::string& path) const {
    for (size_t i = 0; i < later.size(); ++i)
      if (later[i] == path) return static_cast<int>(i) + 1;
    return 0;
  }
  // Adds a book at the back (its status becomes Marked for Later). False if it's full or already in.
  bool addLater(const std::string& path) {
    if (laterPosition(path) || static_cast<int>(later.size()) >= kLaterMax) return false;
    later.push_back(path);
    if (Ao3Entry* e = find(path)) e->status = 5;
    return true;
  }
  // Takes a book out of the queue (a Marked for Later status goes back to Unread).
  bool removeLater(const std::string& path) {
    const auto it = std::find(later.begin(), later.end(), path);
    if (it == later.end()) return false;
    later.erase(it);
    if (Ao3Entry* e = find(path))
      if (e->status == 5) e->status = 0;
    return true;
  }

  int secondLooks() const { return reader_.secondLooks; }  // see Ao3EpubReader

  size_t ficCount() const {
    return static_cast<size_t>(std::count_if(entries.begin(), entries.end(), [](const Ao3Entry& e) { return e.kind == Ao3Entry::Fic; }));
  }

  bool load() {
    entries.clear();
    FILE* f = std::fopen(indexPath().c_str(), "r");
    if (!f) return false;
    std::vector<std::string> columns;
    std::string line;
    char buf[8192];
    bool header = true;
    while (std::fgets(buf, sizeof(buf), f)) {
      line += buf;
      if (line.empty() || line.back() != '\n') continue;  // a long row: keep reading
      line.pop_back();
      const std::vector<std::string> cells = split(line);
      line.clear();
      if (header) {
        columns = cells;
        header = false;
        continue;
      }
      std::map<std::string, std::string> row;
      for (size_t i = 0; i < cells.size() && i < columns.size(); ++i) row[columns[i]] = unescape(cells[i]);
      entries.push_back(fromRow(row));
      if (entries.back().added <= 0) entries.back().added = static_cast<long long>(entries.size());  // an older index
    }
    std::fclose(f);
    nextAdded_ = 1;
    for (const Ao3Entry& e : entries) nextAdded_ = std::max(nextAdded_, e.added + 1);
    loadMarks();
    return true;
  }

  // Puts the marks file's statuses and favorites over the index's (see marksPath). Without one (an
  // index from before 0.27.0) the index's own columns stand, and the next save writes the file.
  void loadMarks() {
    FILE* f = std::fopen(marksPath().c_str(), "r");
    if (!f) return;
    std::map<std::string, std::pair<int, bool>> marks;
    std::string line;
    char buf[8192];
    while (std::fgets(buf, sizeof(buf), f)) {
      line += buf;
      if (line.empty() || line.back() != '\n') continue;
      line.pop_back();
      const std::vector<std::string> cells = split(line);
      line.clear();
      if (cells.size() >= 3) marks[unescape(cells[0])] = {std::atoi(cells[1].c_str()), cells[2] == "1"};
    }
    std::fclose(f);
    for (Ao3Entry& e : entries) {
      const auto it = marks.find(e.fic.path);
      e.status = it == marks.end() ? 0 : it->second.first;
      e.favorite = it != marks.end() && it->second.second;
      if (it != marks.end()) marks.erase(it);
    }
    keptMarks_ = marks;  // marks of books outside the AO3 Library right now (another AO3 folder, say)
  }

  // Saves just the statuses and favorites (crash-safe, like the index): what a status change needs.
  bool saveMarks() const {
    std::string out;
    for (const Ao3Entry& e : entries)
      if (e.status != 0 || e.favorite)
        out += escape(e.fic.path) + "\t" + std::to_string(e.status) + "\t" + (e.favorite ? "1" : "0") + "\n";
    for (const auto& k : keptMarks_)
      out += escape(k.first) + "\t" + std::to_string(k.second.first) + "\t" + (k.second.second ? "1" : "0") + "\n";
    const std::string path = marksPath(), temp = path + ".new";
    FILE* f = std::fopen(temp.c_str(), "w");
    if (!f) return false;
    bool ok = std::fwrite(out.data(), 1, out.size(), f) == out.size();
    ok &= std::fflush(f) == 0;
    ok &= fsync(fileno(f)) == 0;
    ok &= std::fclose(f) == 0;
    if (!ok || std::rename(temp.c_str(), path.c_str()) != 0) {
      std::remove(temp.c_str());
      return false;
    }
    return true;
  }

  bool save() const {
    static const char* const kColumns[] = {"kind", "path", "size", "mtime", "failure", "status", "favorite",
                                           "title", "author", "work_id", "rating", "warning", "fandoms",
                                           "categories", "relationships", "characters", "tags", "series",
                                           "series_part", "words", "chapters", "chapters_total", "complete",
                                           "published", "updated", "summary", "added"};
    const std::string path = indexPath(), temp = path + ".new";
    FILE* f = std::fopen(temp.c_str(), "w");
    if (!f) return false;
    std::string out;
    for (size_t i = 0; i < sizeof(kColumns) / sizeof(kColumns[0]); ++i) out += (i ? "\t" : "") + std::string(kColumns[i]);
    out += '\n';
    for (const Ao3Entry& e : entries) {
      const Ao3Fic& b = e.fic;
      const std::string cells[] = {
          e.kind == Ao3Entry::Fic ? "fic" : e.kind == Ao3Entry::Failed ? "failed" : "other",
          b.path, std::to_string(e.size), std::to_string(e.mtime), e.failure, std::to_string(e.status),
          e.favorite ? "1" : "0", b.title, b.author, b.workId, std::string(1, b.rating), std::string(1, b.warning),
          list(b.fandoms), list(b.categories), list(b.relationships), list(b.characters), list(b.tags), b.series,
          std::to_string(b.seriesPart), std::to_string(b.words), std::to_string(b.chapters),
          std::to_string(b.chaptersTotal), b.complete ? "1" : "0", b.published, b.updated, b.summary,
          std::to_string(e.added)};
      for (size_t i = 0; i < sizeof(cells) / sizeof(cells[0]); ++i) out += (i ? "\t" : "") + escape(cells[i]);
      out += '\n';
    }
    bool ok = std::fwrite(out.data(), 1, out.size(), f) == out.size();
    ok &= std::fflush(f) == 0;
    ok &= fsync(fileno(f)) == 0;
    ok &= std::fclose(f) == 0;
    if (!ok || std::rename(temp.c_str(), path.c_str()) != 0) {
      std::remove(temp.c_str());
      return false;
    }
    return saveMarks();  // the index and the marks always agree after a full save
  }

  // Starts indexing `folder` (and everything under it): lists its epubs, drops rows for books that
  // are gone, and resets the counts.
  // With `wholeDevice`, `folder` is the Kindle's drive (/mnt/us): every folder in it is searched
  // except the system ones at its top (isSystemFolder).
  void begin(const std::string& folder, bool wholeDevice = false) {
    run = Run();
    queue_.clear();
    collect(folder, 0, wholeDevice);
    std::sort(queue_.begin(), queue_.end());
    const size_t before = entries.size();
    for (const Ao3Entry& e : entries)  // books no longer looked at keep their marks, for if they come back
      if ((e.status != 0 || e.favorite) && !std::binary_search(queue_.begin(), queue_.end(), e.fic.path))
        keptMarks_[e.fic.path] = {e.status, e.favorite};
    entries.erase(std::remove_if(entries.begin(), entries.end(),
                                 [&](const Ao3Entry& e) {
                                   return !std::binary_search(queue_.begin(), queue_.end(), e.fic.path);
                                 }),
                  entries.end());
    run.removed = before - entries.size();
    run.total = queue_.size();
    next_ = 0;
  }

  bool busy() const { return next_ < queue_.size(); }
  // Stops a run early (what's indexed so far is kept).
  void stop() { next_ = queue_.size(); }

  // Indexes the next book. False when there's nothing left.
  bool step() {
    if (!busy()) return false;
    const std::string& path = queue_[next_++];
    ++run.done;
    struct stat st;
    if (stat(path.c_str(), &st) != 0) return busy();
    Ao3Entry* old = find(path);
    // (Other books from before word counts were kept are read once more to get them.)
    const bool needsCounts = old && old->kind == Ao3Entry::Other && old->fic.words == 0;
    // Books the indexer couldn't read are tried again each time; ones the reader couldn't open, only
    // when their file changes.
    const bool retry = old && old->kind == Ao3Entry::Failed && old->failure.compare(0, 8, "reader: ") != 0;
    if (!force_ && !needsCounts && old && !retry && old->size == static_cast<long long>(st.st_size) &&
        old->mtime == static_cast<long long>(st.st_mtime)) {
      ++run.unchanged;
      return busy();
    }
    Ao3Entry e;
    e.size = static_cast<long long>(st.st_size);
    e.mtime = static_cast<long long>(st.st_mtime);
    e.fic.path = path;
    if (old) {  // keep what's yours
      e.status = old->status;
      e.favorite = old->favorite;
      e.added = old->added;
    } else {
      e.added = nextAdded_++;
      const auto kept = keptMarks_.find(path);  // back in the AO3 Library: its marks come back too
      if (kept != keptMarks_.end()) {
        e.status = kept->second.first;
        e.favorite = kept->second.second;
        keptMarks_.erase(kept);
      }
    }
    const bool txt = bookFormat(path) == "TXT";
    const Ao3Read r = txt ? Ao3Read::NotAo3 : reader_.read(path, &e.fic);  // plain text has no details to read
    e.fic.path = path;
    if (e.fic.title.empty()) e.fic.title = fileTitle(path);  // listed by its file name
    if (txt) txtCounts(path, &e.fic.words, &e.fic.chapters);
    if (r == Ao3Read::Ok) {
      e.kind = Ao3Entry::Fic;
      ++(old ? run.changed : run.added);
    } else if (r == Ao3Read::NotAo3) {
      e.kind = Ao3Entry::Other;
      ++run.notAo3;
    } else {
      e.kind = Ao3Entry::Failed;
      e.failure = ao3ReadStep(r);
      ++run.failed;
      logFailure(path, e.failure);
    }
    if (old) *old = e;
    else entries.push_back(e);
    return busy();
  }

  // Reads one book again now, changed or not (its menu's "Reindex Book"). True if it's a fic.
  // A pass may be under way (left part-done when its screen was left): the book is read on its own
  // and the pass is put back exactly as it was, so it carries on later.
  bool reindex(const std::string& path) {
    std::vector<std::string> pausedQueue;
    pausedQueue.swap(queue_);
    const size_t pausedNext = next_;
    const Run pausedRun = run;
    queue_ = {path};
    next_ = 0;
    run = Run();
    run.total = 1;
    force_ = true;
    step();
    force_ = false;
    queue_.swap(pausedQueue);
    next_ = pausedNext;
    run = pausedRun;
    const Ao3Entry* e = find(path);
    return e && e->kind == Ao3Entry::Fic;
  }

  // The books that couldn't be read in the last run (path, step), for the Failed Books list.
  std::vector<const Ao3Entry*> failed() const {
    std::vector<const Ao3Entry*> out;
    for (const Ao3Entry& e : entries)
      if (e.kind == Ao3Entry::Failed) out.push_back(&e);
    return out;
  }

  Ao3Entry* find(const std::string& path) {
    for (Ao3Entry& e : entries)
      if (e.fic.path == path) return &e;
    return nullptr;
  }

  // Folders at the top of the Kindle's drive that hold the system, apps and their data, not books:
  // the Kindle's own, other readers', the jailbreak's and KPM's packages, and CindrO3's data.
  static bool isSystemFolder(const std::string& name) {
    static const char* const kSystem[] = {"system", "koreader", "extensions", "kmc", "kpm", "cindro3", "aveso3",
                                          "mrpackages", "libkh", "linkss", "linkfonts", "usbnet", "fonts",
                                          "screensaver", "updates"};
    const std::string n = ao3meta::lower(name);
    for (const char* s : kSystem)
      if (n == s) return true;
    return false;
  }

  // "EPUB", "TXT"... from the file name (shown on books that aren't AO3 fics).
  static std::string bookFormat(const std::string& path) {
    const size_t dot = path.rfind('.'), slash = path.rfind('/');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
    std::string ext = path.substr(dot + 1);
    for (char& c : ext) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return ext;
  }
  // A text file's words, and its chapters: lines that start with "Chapter" (else one).
  static void txtCounts(const std::string& path, long* words, int* chapters) {
    *words = 0;
    *chapters = 0;
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return;
    char buf[8192];
    std::string line;
    const auto endLine = [&]() {
      *words += ao3meta::countWords(line);
      const std::string t = ao3meta::lower(ao3meta::trim(line));
      if (t.size() < 80 && t.compare(0, 8, "chapter ") == 0) ++*chapters;
      line.clear();
    };
    while (std::fgets(buf, sizeof(buf), f)) {
      line += buf;
      if (!line.empty() && line.back() == '\n') endLine();
    }
    endLine();
    std::fclose(f);
    if (*chapters == 0 && *words > 0) *chapters = 1;
  }

  // The file name without its folder and extension ("Plain Book").
  static std::string fileTitle(const std::string& path) {
    const size_t slash = path.rfind('/');
    std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    const size_t dot = name.rfind('.');
    return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
  }

  // The reader couldn't open this book: it's taken out of the AO3 Library (kept in the index as
  // failed, so it isn't listed, and only read again if the file changes) and noted in the
  // failures log. The file itself stays where it is. (Call save() afterwards.)
  void noteUnopenable(const std::string& path, const std::string& why) {
    Ao3Entry* e = find(path);
    if (!e) {
      entries.emplace_back();
      e = &entries.back();
      e->fic.path = path;
      e->fic.title = fileTitle(path);
      e->added = nextAdded_++;
    }
    struct stat st;
    if (stat(path.c_str(), &st) == 0) {
      e->size = static_cast<long long>(st.st_size);
      e->mtime = static_cast<long long>(st.st_mtime);
    }
    e->kind = Ao3Entry::Failed;
    e->failure = "reader: " + why;
    logFailure(path, e->failure);
  }

  // Forget a book (deleted for good): its row, and its lines in the failures log, so no trace of it
  // stays in the AO3 Library's files. (Call save() afterwards for the index.)
  void forget(const std::string& path) {
    keptMarks_.erase(path);  // deleted: no marks kept for it either
    entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const Ao3Entry& e) { return e.fic.path == path; }),
                  entries.end());
    for (const std::string& log : {failuresPath(), failuresPath() + ".1"}) scrubLog(log, path);
    loadLater();  // and out of the For Later queue
    if (removeLater(path)) saveLater();
  }

 private:
  std::string dir_;
  std::map<std::string, std::pair<int, bool>> keptMarks_;  // marks of books not in the library right now
  std::vector<std::string> queue_;
  size_t next_ = 0;
  long long nextAdded_ = 1;
  bool force_ = false;
  Ao3EpubReader reader_;

  void collect(const std::string& folder, int depth, bool wholeDevice) {
    if (depth > 8) return;
    DIR* d = opendir(folder.c_str());
    if (!d) return;
    while (dirent* entry = readdir(d)) {
      const std::string name = entry->d_name;
      if (name.empty() || name[0] == '.') continue;  // hidden, incl. macOS's "._" copies
      const std::string path = folder + "/" + name;
      struct stat st;
      if (stat(path.c_str(), &st) != 0) continue;
      if (S_ISDIR(st.st_mode)) {
        if (name.size() > 4 && name.compare(name.size() - 4, 4, ".sdr") == 0) continue;  // a reader's notes folder
        if (name == "System Volume Information" || name == "$RECYCLE.BIN") continue;  // left by Windows
        if (wholeDevice && depth == 0 && isSystemFolder(name)) continue;
        if (std::find(neverIndex.begin(), neverIndex.end(), path) != neverIndex.end()) continue;  // Never Index
        collect(path, depth + 1, wholeDevice);
      } else if (bookFormat(name) == "EPUB" || bookFormat(name) == "TXT") {  // what the File Browser lists
        queue_.push_back(path);
      }
    }
    closedir(d);
  }

  // One line per failed book (the step that failed), moved to failures.log.1 past 32 KB.
  void logFailure(const std::string& path, const std::string& step) const {
    struct stat st;
    if (stat(failuresPath().c_str(), &st) == 0 && st.st_size > 32 * 1024) {
      std::rename(failuresPath().c_str(), (failuresPath() + ".1").c_str());
    }
    if (FILE* f = std::fopen(failuresPath().c_str(), "a")) {
      std::fprintf(f, "%s\t%s\n", path.c_str(), step.c_str());
      std::fclose(f);
    }
  }

  // Rewrites a failures log without `path`'s lines (crash-safely, like the index).
  static void scrubLog(const std::string& log, const std::string& path) {
    FILE* in = std::fopen(log.c_str(), "r");
    if (!in) return;
    std::string kept, line;
    bool dropped = false;
    char buf[4096];
    while (std::fgets(buf, sizeof(buf), in)) {
      line += buf;
      if (line.empty() || (line.back() != '\n' && !std::feof(in))) continue;
      if (line.compare(0, path.size() + 1, path + "\t") == 0) dropped = true;
      else kept += line;
      line.clear();
    }
    std::fclose(in);
    if (!dropped) return;
    const std::string temp = log + ".new";
    FILE* out = std::fopen(temp.c_str(), "w");
    if (!out) return;
    bool ok = std::fwrite(kept.data(), 1, kept.size(), out) == kept.size();
    ok &= std::fflush(out) == 0 && fsync(fileno(out)) == 0;
    ok &= std::fclose(out) == 0;
    if (!ok || std::rename(temp.c_str(), log.c_str()) != 0) std::remove(temp.c_str());
  }

  static std::string list(const std::vector<std::string>& v) { return ao3meta::join(v, ", "); }

  static std::string escape(const std::string& s) {
    std::string out;
    for (char c : s) {
      if (c == '\\') out += "\\\\";
      else if (c == '\t') out += "\\t";
      else if (c == '\n') out += "\\n";
      else if (c != '\r') out += c;
    }
    return out;
  }
  static std::string unescape(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
      if (s[i] == '\\' && i + 1 < s.size()) {
        const char n = s[++i];
        out += n == 't' ? '\t' : n == 'n' ? '\n' : n;
      } else {
        out += s[i];
      }
    }
    return out;
  }
  static std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= line.size()) {
      size_t end = line.find('\t', start);
      if (end == std::string::npos) end = line.size();
      out.push_back(line.substr(start, end - start));
      start = end + 1;
    }
    return out;
  }
  static Ao3Entry fromRow(const std::map<std::string, std::string>& row) {
    const auto get = [&](const char* k) {
      auto it = row.find(k);
      return it == row.end() ? std::string() : it->second;
    };
    Ao3Entry e;
    const std::string kind = get("kind");
    e.kind = kind == "fic" ? Ao3Entry::Fic : kind == "failed" ? Ao3Entry::Failed : Ao3Entry::Other;
    Ao3Fic& b = e.fic;
    b.path = get("path");
    e.size = std::atoll(get("size").c_str());
    e.mtime = std::atoll(get("mtime").c_str());
    e.failure = get("failure");
    e.status = std::atoi(get("status").c_str());
    e.favorite = get("favorite") == "1";
    b.title = get("title");
    b.author = get("author");
    b.workId = get("work_id");
    const std::string rating = get("rating"), warning = get("warning");
    b.rating = rating.empty() ? '-' : rating[0];
    b.warning = warning.empty() ? '-' : warning[0];
    b.fandoms = ao3meta::splitList(get("fandoms"));
    b.categories = ao3meta::splitList(get("categories"));
    b.relationships = ao3meta::splitList(get("relationships"));
    b.characters = ao3meta::splitList(get("characters"));
    b.tags = ao3meta::splitList(get("tags"));
    b.series = get("series");
    b.seriesPart = std::atoi(get("series_part").c_str());
    b.words = std::atol(get("words").c_str());
    b.chapters = std::atoi(get("chapters").c_str());
    b.chaptersTotal = std::atoi(get("chapters_total").c_str());
    b.complete = get("complete") == "1";
    b.published = get("published");
    b.updated = get("updated");
    b.summary = get("summary");
    e.added = std::atoll(get("added").c_str());
    return e;
  }
};

}  // namespace cindro3
