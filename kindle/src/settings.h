// Everything you can change in the app, remembered between launches.
//
// The rule: anything that can be changed is the same after closing and reopening. Settings the
// Kindle keeps itself (brightness, warmth, Wi-Fi, Bluetooth, Airplane Mode) are read back from the
// Kindle at start-up; everything else is saved here the moment it changes.
//
// Where: /mnt/us/cindro3/settings.cfg on the Kindle (the "cindro3" folder you see over USB), outside
// the app's install folder, so reinstalling or updating the app never loses it. Bookmarks and
// reading positions will live in the same folder. On a computer (tests): OUT_PREFIX-settings.cfg.
//
// The file is plain text, one "key=value" per line, so it can be read (and fixed) by hand. Keys this
// version doesn't know (from a newer version) are kept as they are. Saving writes a new file and
// then swaps it in, so a crash or power-off in the middle of a save can't leave a broken file.
#pragma once

#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace cindro3 {

// A small key=value file.
class SettingsFile {
 public:
  bool load(const std::string& path) {
    items_.clear();
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return false;
    char line[2048];
    while (std::fgets(line, sizeof(line), f)) {
      line[std::strcspn(line, "\r\n")] = 0;
      const char* eq = std::strchr(line, '=');
      if (!eq || eq == line || line[0] == '#') continue;
      set(std::string(line, static_cast<size_t>(eq - line)), eq + 1);
    }
    std::fclose(f);
    return true;
  }

  // Writes "path.new", flushes it to the disk, then renames it over "path" (one step on Linux).
  bool save(const std::string& path) const {
    const std::string temp = path + ".new";
    FILE* f = std::fopen(temp.c_str(), "w");
    if (!f) return false;
    bool ok = true;
    for (const auto& item : items_) ok &= std::fprintf(f, "%s=%s\n", item.first.c_str(), item.second.c_str()) > 0;
    ok &= std::fflush(f) == 0;
    ok &= fsync(fileno(f)) == 0;
    ok &= std::fclose(f) == 0;
    if (!ok || std::rename(temp.c_str(), path.c_str()) != 0) {
      std::fprintf(stderr, "settings: could not save %s\n", path.c_str());
      std::remove(temp.c_str());
      return false;
    }
    return true;
  }

  void erase(const std::string& key) {
    items_.erase(std::remove_if(items_.begin(), items_.end(), [&](const std::pair<std::string, std::string>& item) {
                   return item.first == key;
                 }),
                 items_.end());
  }

  std::string get(const std::string& key, const std::string& fallback = "") const {
    for (const auto& item : items_) {
      if (item.first == key) return item.second;
    }
    return fallback;
  }
  int getInt(const std::string& key, int fallback) const {
    const std::string v = get(key);
    return v.empty() ? fallback : std::atoi(v.c_str());
  }

  // A value is one line in the file: a line break in it (a chapter title spread over two lines in
  // the book's contents, say) becomes a space, or reading the file back would cut it short.
  void set(const std::string& key, const std::string& rawValue) {
    std::string value = rawValue;
    for (char& c : value) {
      if (c == '\n' || c == '\r') c = ' ';
    }
    for (auto& item : items_) {
      if (item.first == key) {
        item.second = value;
        return;
      }
    }
    items_.emplace_back(key, value);
  }
  void setInt(const std::string& key, int value) { set(key, std::to_string(value)); }

 private:
  std::vector<std::pair<std::string, std::string>> items_;  // in file order
};

// The app's settings. To remember something new: add a field, and one line each in load() and
// save() below.
struct Settings {
  bool nightMode = false;
  std::string uiFont;     // font family for the interface; empty = CindrO3's own (Ubuntu)
  int uiTextSize = 3;     // interface text size: 0 Smallest .. 4 Largest (UiFonts; 3 = Large, 2x)
  int lightLevel = 0;     // brightness to come back to when the Backlight is switched on (0 = unknown)
  std::string screen;     // the screen that was open: "home", "fonts", "library" or "reader"
  int fontsPage = 0;      // the page of the Fonts list
  std::string readerFont;  // font family for books; empty = the default (Bookerly, if the Kindle has it)
  int readerSizePt = 11;   // text size for books, in points
  // The reader menu's Text and More panels (indexes into main.cpp's tables).
  int readerLineSpacing = 2;  // 0 Compact .. 4 Extra Wide (2 Normal)
  int readerMargins = 2;      // 0 Narrow .. 4 Extra Wide (2 Normal)
  int readerAlign = 0;        // 0 Justify, 1 Left, 2 Center, 3 Right
  int readerOrientation = 0;  // 0 Portrait, 1 Landscape (clockwise), 2 Upside down, 3 Landscape (counter-clockwise)
  int readerBookStyle = 1;  // paragraphs: 1 the book's own formatting, 0 indented with no gaps (printed-book style)
  int readerHyphenation = 1;  // break long words at line ends (1 on, 0 off)
  int readerParaSpacing = 1;  // space between paragraphs: 0 None, 1 Normal (the book's), 2 Extra
  int readerEmbedded = 1;     // the chapters' own <style> blocks: 1 on, 0 off
  int readerImages = 0;       // pictures in books: 0 Show, 1 Placeholder (an outlined frame), 2 Hide
  // The reader's status line (Settings > Reader > Status bar; AvesO3's Customise Status Bar).
  int sbTitle = 1;          // 0 book, 1 chapter, 2 hide
  int sbChapterPages = 1;   // "3 / 12": 1 show, 0 hide
  int sbBookPercent = 1;    // "34%"
  int sbTimeLeft = 0;       // 0 off, 1 in the chapter, 2 in the book
  int sbProgressBar = 2;    // 0 book, 1 chapter, 2 hide
  int sbBarThickness = 1;   // 0 thin, 1 medium, 2 thick
  int sbBattery = 1;        // 1 show
  int sbClock = 0;          // 0 hide, 1 right, 2 left
  int readerMsPerPage = 0;  // your reading speed (time left), learnt from page turns; 0 = not yet
  std::string lastBook;    // the book being read (its file), for "Continue reading"
  std::string libraryFolder;  // the Library folder that was open ("" = the top)
  int libraryPage = 0;
  std::string homeTheme = "carousel";  // the home screen's look: "carousel" (covers) or "list" (buttons)
  bool hideHomeBooks = false;  // privacy: Home shows no books (no covers, titles or "Continue Reading")
  // Settings > Library (AvesO3's AO3 Library settings).
  std::string ao3Folder;            // where Index New Books looks; "" = the whole Kindle
  std::vector<std::string> neverIndex;  // folders it skips (full paths)
  static constexpr size_t kMaxNeverIndex = 16;
  bool hideFinished = false;        // Finished fics left out of the AO3 Library's list
  bool explicitOnly = false;        // the library menu's Explicit button: only fics rated Explicit are listed
  bool autoIndex = false;           // Index New Books each time the AO3 Library opens
  int homeBackground = 0;  // Raincloud: 0 the carousel book's cover, 1 a random picture, 2 the chosen picture, 3 none
  std::string homePicture;    // the chosen picture (Home background: Chosen picture)
  int sleepScreen = 0;        // 0 blank (private), 1 generated art, 2 a random picture
  // PIN Lock (AvesO3): on, the app asks for the PIN when it starts and on every wake. Only a
  // salted hash of the PIN is kept (pin_lock.h), never the PIN itself.
  bool pinLock = false;
  std::string pinSalt, pinHash;
  std::vector<std::string> recent;     // recently opened books, newest first (kMaxRecent at most)
  static constexpr size_t kMaxRecent = 12;
  static constexpr size_t kCarouselBooks = 5;  // the home carousel's books, pinned ones included
  std::vector<std::string> pinned;     // books kept at the front of the carousel (kMaxPinned at most)
  static constexpr size_t kMaxPinned = kCarouselBooks;
  // Up to 12 could be pinned before 0.32.5: any more than five are kept, and come up as others are unpinned.
  static constexpr size_t kPinnedSaved = 12;
  // Books taken off Recents (a fic's menu > Remove from Recents): kept off the home carousel too,
  // even when they're among the newest books, until they're read again.
  std::vector<std::string> offHome;
  static constexpr size_t kMaxOffHome = 32;

  void keepOffHome(const std::string& book) {
    if (std::find(offHome.begin(), offHome.end(), book) == offHome.end()) offHome.insert(offHome.begin(), book);
    if (offHome.size() > kMaxOffHome) offHome.resize(kMaxOffHome);
  }
  bool isOffHome(const std::string& book) const {
    return std::find(offHome.begin(), offHome.end(), book) != offHome.end();
  }

  // Puts `book` first in the recent list.
  void touchRecent(const std::string& book) {
    offHome.erase(std::remove(offHome.begin(), offHome.end(), book), offHome.end());  // read again: back on Home
    for (size_t i = 0; i < recent.size(); ++i) {
      if (recent[i] == book) {
        recent.erase(recent.begin() + static_cast<long>(i));
        break;
      }
    }
    recent.insert(recent.begin(), book);
    if (recent.size() > kMaxRecent) recent.resize(kMaxRecent);
  }

  // The home carousel's books: the pinned ones, which stay, then the last ones opened, kCarouselBooks
  // in all, so opening another pushes the oldest unpinned one off the end. `recent` remembers more than
  // fit: when a book is deleted or taken off Recents, the last one pushed off comes back. Until there
  // are that many, the newest books on the Kindle (`newest()`, only asked for then) fill the empty places.
  template <typename Exists, typename Newest>
  std::vector<std::string> carouselBooks(Exists exists, Newest newest) const {
    std::vector<std::string> out;
    const auto add = [&](const std::string& book) {
      if (out.size() < kCarouselBooks && exists(book) && std::find(out.begin(), out.end(), book) == out.end() &&
          (isPinned(book) || !isOffHome(book)))  // pinned is your choice: it stays
        out.push_back(book);
    };
    for (const std::string& book : pinned) add(book);
    for (const std::string& book : recent) add(book);
    if (out.size() < kCarouselBooks)
      for (const std::string& book : newest()) add(book);
    return out;
  }

  bool isPinned(const std::string& book) const {
    for (const std::string& b : pinned)
      if (b == book) return true;
    return false;
  }

  // Pins `book`, or unpins it if already pinned. Returns true if it is now pinned. Does nothing when
  // the pin list is full (keeps the oldest pins).
  bool togglePin(const std::string& book) {
    for (size_t i = 0; i < pinned.size(); ++i) {
      if (pinned[i] == book) {
        pinned.erase(pinned.begin() + static_cast<long>(i));
        return false;
      }
    }
    if (pinned.size() >= kMaxPinned) return false;  // full: nothing changes, still unpinned
    pinned.push_back(book);
    return true;
  }

  std::string path;       // where they're saved
  SettingsFile file;      // the whole file, including keys this version doesn't know

  bool load(const std::string& at) {
    path = at;
    const bool found = file.load(at);
    nightMode = file.getInt("night_mode", 0) != 0;
    uiFont = file.get("ui_font");
    uiTextSize = file.getInt("ui_text_size", 3);
    if (uiTextSize < 0 || uiTextSize > 4) uiTextSize = 3;
    lightLevel = file.getInt("light_level", 0);
    screen = file.get("screen", "home");
    fontsPage = file.getInt("fonts_page", 0);
    readerFont = file.get("reader_font");
    readerSizePt = file.getInt("reader_size", 11);
    readerLineSpacing = std::max(0, std::min(4, file.getInt("reader_line_spacing", 2)));
    readerMargins = std::max(0, std::min(4, file.getInt("reader_margins", 2)));
    readerAlign = std::max(0, std::min(3, file.getInt("reader_align", 0)));
    readerOrientation = std::max(0, std::min(3, file.getInt("reader_orientation", 0)));
    readerBookStyle = file.getInt("reader_book_style", 1) != 0 ? 1 : 0;
    readerHyphenation = file.getInt("reader_hyphenation", 1) != 0 ? 1 : 0;
    readerParaSpacing = std::max(0, std::min(2, file.getInt("reader_para_spacing", 1)));
    readerEmbedded = file.getInt("reader_embedded", 1) != 0 ? 1 : 0;
    readerImages = std::max(0, std::min(2, file.getInt("reader_images", 0)));
    sbTitle = std::max(0, std::min(2, file.getInt("sb_title", 1)));
    sbChapterPages = std::max(0, std::min(1, file.getInt("sb_chapter_pages", 1)));
    sbBookPercent = std::max(0, std::min(1, file.getInt("sb_book_percent", 1)));
    sbTimeLeft = std::max(0, std::min(2, file.getInt("sb_time_left", 0)));
    sbProgressBar = std::max(0, std::min(2, file.getInt("sb_progress_bar", 2)));
    sbBarThickness = std::max(0, std::min(2, file.getInt("sb_bar_thickness", 1)));
    sbBattery = std::max(0, std::min(1, file.getInt("sb_battery", 1)));
    sbClock = std::max(0, std::min(2, file.getInt("sb_clock", 0)));
    readerMsPerPage = std::max(0, file.getInt("reader_ms_per_page", 0));
    lastBook = file.get("last_book");
    libraryFolder = file.get("library_folder");
    libraryPage = file.getInt("library_page", 0);
    homeTheme = file.get("home_theme", "carousel");
    hideHomeBooks = file.getInt("home_hide_books", 0) != 0;
    ao3Folder = file.get("ao3_folder");
    hideFinished = file.getInt("hide_finished", 0) != 0;
    explicitOnly = file.getInt("explicit_only", 0) != 0;
    autoIndex = file.getInt("auto_index", 0) != 0;
    neverIndex.clear();
    for (size_t i = 0; i < kMaxNeverIndex; ++i) {
      const std::string folder = file.get("never_index_" + std::to_string(i));
      if (!folder.empty()) neverIndex.push_back(folder);
    }
    homeBackground = std::max(0, std::min(3, file.getInt("home_background", 0)));
    homePicture = file.get("home_picture");
    sleepScreen = std::max(0, std::min(2, file.getInt("sleep_screen", 0)));
    pinSalt = file.get("pin_salt");
    pinHash = file.get("pin_hash");
    pinLock = file.getInt("pin_lock", 0) != 0 && !pinHash.empty();  // never locked with no PIN to open it
    recent.clear();
    for (size_t i = 0; i < kMaxRecent; ++i) {
      const std::string book = file.get("recent_" + std::to_string(i));
      if (!book.empty()) recent.push_back(book);
    }
    pinned.clear();
    for (size_t i = 0; i < kPinnedSaved; ++i) {
      const std::string book = file.get("pinned_" + std::to_string(i));
      if (!book.empty()) pinned.push_back(book);
    }
    offHome.clear();
    for (size_t i = 0; i < kMaxOffHome; ++i) {
      const std::string book = file.get("off_home_" + std::to_string(i));
      if (!book.empty()) offHome.push_back(book);
    }
    return found;
  }

  bool save() {
    file.setInt("night_mode", nightMode ? 1 : 0);
    file.set("ui_font", uiFont);
    file.setInt("ui_text_size", uiTextSize);
    file.setInt("light_level", lightLevel);
    file.set("screen", screen);
    file.setInt("fonts_page", fontsPage);
    file.set("reader_font", readerFont);
    file.setInt("reader_size", readerSizePt);
    file.setInt("reader_line_spacing", readerLineSpacing);
    file.setInt("reader_margins", readerMargins);
    file.setInt("reader_align", readerAlign);
    file.setInt("reader_orientation", readerOrientation);
    file.setInt("reader_book_style", readerBookStyle);
    file.setInt("reader_hyphenation", readerHyphenation);
    file.setInt("reader_para_spacing", readerParaSpacing);
    file.setInt("reader_embedded", readerEmbedded);
    file.setInt("reader_images", readerImages);
    file.setInt("sb_title", sbTitle);
    file.setInt("sb_chapter_pages", sbChapterPages);
    file.setInt("sb_book_percent", sbBookPercent);
    file.setInt("sb_time_left", sbTimeLeft);
    file.setInt("sb_progress_bar", sbProgressBar);
    file.setInt("sb_bar_thickness", sbBarThickness);
    file.setInt("sb_battery", sbBattery);
    file.setInt("sb_clock", sbClock);
    file.setInt("reader_ms_per_page", readerMsPerPage);
    file.set("last_book", lastBook);
    file.set("library_folder", libraryFolder);
    file.setInt("library_page", libraryPage);
    file.set("home_theme", homeTheme);
    file.setInt("home_hide_books", hideHomeBooks ? 1 : 0);
    file.set("ao3_folder", ao3Folder);
    file.setInt("hide_finished", hideFinished ? 1 : 0);
    file.setInt("explicit_only", explicitOnly ? 1 : 0);
    file.setInt("auto_index", autoIndex ? 1 : 0);
    for (size_t i = 0; i < kMaxNeverIndex; ++i)
      file.set("never_index_" + std::to_string(i), i < neverIndex.size() ? neverIndex[i] : "");
    file.setInt("home_background", homeBackground);
    file.set("home_picture", homePicture);
    file.setInt("sleep_screen", sleepScreen);
    file.setInt("pin_lock", pinLock ? 1 : 0);
    file.set("pin_salt", pinSalt);
    file.set("pin_hash", pinHash);
    for (size_t i = 0; i < kMaxRecent; ++i) file.set("recent_" + std::to_string(i), i < recent.size() ? recent[i] : "");
    for (size_t i = 0; i < kMaxOffHome; ++i)
      file.set("off_home_" + std::to_string(i), i < offHome.size() ? offHome[i] : "");
    for (size_t i = 0; i < kPinnedSaved; ++i) file.set("pinned_" + std::to_string(i), i < pinned.size() ? pinned[i] : "");
    return file.save(path);
  }
};

// Where you are in one book, kept in DATA/books/<book id>.cfg (so every book remembers its place).
struct BookProgress {
  int chapter = 0;
  uint32_t character = 0;
  int permille = 0;    // how far through, for the Library and home screen (0..1000)
  std::string title, author;
  std::string source;  // the book's file path, so an all-bookmarks list can reopen it / spot deletion

  bool load(const std::string& at) {
    path = at;
    if (!file.load(at)) return false;
    chapter = file.getInt("chapter", 0);
    character = static_cast<uint32_t>(std::strtoul(file.get("character", "0").c_str(), nullptr, 10));
    permille = file.getInt("progress", 0);
    title = file.get("title");
    author = file.get("author");
    source = file.get("source");
    return true;
  }
  bool save() {
    file.setInt("chapter", chapter);
    file.set("character", std::to_string(character));
    file.setInt("progress", permille);
    file.set("title", title);
    file.set("author", author);
    file.set("source", source);
    return file.save(path);
  }

  std::string path;
  SettingsFile file;
};

// CindrO3 was called "AvesO3 for Kindle" until 0.23.0, with its data in an "aveso3" folder. The
// first time CindrO3 starts, that folder (settings, AO3 index, bookmarks, reading places, caches)
// becomes the "cindro3" folder: moved whole (a rename on the same drive), nothing copied or left
// behind. Only when there's no cindro3 folder yet, so it never overwrites anything. True if moved.
inline bool moveOldDataFolder(const std::string& oldDir, const std::string& newDir) {
  struct stat st;
  if (stat(newDir.c_str(), &st) == 0) return false;                        // already there
  if (stat(oldDir.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) return false;  // nothing to move
  return std::rename(oldDir.c_str(), newDir.c_str()) == 0;
}

// The Kindle's settings folder (made if it isn't there yet), with the settings saved by older
// versions (cindro3.cfg in the app's folder) moved in the first time.
inline std::string kindleSettingsPath() {
  const char* dir = "/mnt/us/cindro3";
  if (moveOldDataFolder("/mnt/us/aveso3", dir))
    std::fprintf(stderr, "data: moved the old aveso3 folder to cindro3 (the app's new name)\n");
  mkdir(dir, 0755);
  const std::string path = std::string(dir) + "/settings.cfg";
  struct stat st;
  if (stat(path.c_str(), &st) != 0 && stat("cindro3.cfg", &st) == 0) {
    SettingsFile old;
    if (old.load("cindro3.cfg") && old.save(path)) {
      std::fprintf(stderr, "settings: moved cindro3.cfg to %s\n", path.c_str());
      std::remove("cindro3.cfg");
    }
  }
  return path;
}

}  // namespace cindro3
