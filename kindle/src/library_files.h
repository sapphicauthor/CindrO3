// The Library: books and folders in the Kindle's documents folder.
//
// Lists one folder at a time: its folders first, then its books, each alphabetically. Books are the
// files the reader can open (.epub and .txt); Kindle-only formats (.azw3, .kfx, .mobi, .pdf) are left
// out, as are hidden files and the Kindle's ".sdr" side folders (its own notes for each book).
#pragma once

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace cindro3 {

struct LibraryEntry {
  std::string name;  // shown in the list (file name without ".epub")
  std::string path;
  bool folder = false;
};

class LibraryFolder {
 public:
  static bool isBook(const std::string& file) {
    const std::string ext = extension(file);
    return ext == "epub" || ext == "txt";
  }

  void open(const std::string& path) {
    path_ = path;
    entries_.clear();
    DIR* d = opendir(path.c_str());
    if (!d) return;
    while (dirent* e = readdir(d)) {
      const std::string name = e->d_name;
      if (name.empty() || name[0] == '.') continue;
      const std::string full = path + "/" + name;
      struct stat st;
      if (stat(full.c_str(), &st) != 0) continue;
      LibraryEntry entry;
      entry.path = full;
      if (S_ISDIR(st.st_mode)) {
        if (extension(name) == "sdr") continue;
        entry.folder = true;
        entry.name = name;
      } else if (isBook(name)) {
        entry.name = name.substr(0, name.rfind('.'));
        std::replace(entry.name.begin(), entry.name.end(), '_', ' ');  // "Harbour_Lights" -> "Harbour Lights"
      } else {
        continue;
      }
      entries_.push_back(entry);
    }
    closedir(d);
    std::sort(entries_.begin(), entries_.end(), [](const LibraryEntry& a, const LibraryEntry& b) {
      if (a.folder != b.folder) return a.folder;
      return lower(a.name) < lower(b.name);
    });
  }

  const std::string& path() const { return path_; }
  const std::vector<LibraryEntry>& entries() const { return entries_; }

 private:
  static std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
  }
  static std::string extension(const std::string& file) {
    const size_t dot = file.rfind('.');
    return dot == std::string::npos ? "" : lower(file.substr(dot + 1));
  }

  std::string path_;
  std::vector<LibraryEntry> entries_;
};

}  // namespace cindro3
