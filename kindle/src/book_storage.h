// Files for the book engine (FreeInkBook): a book file to read from, and a folder for its cache.
//
// FreeInkBook never touches files itself; it asks through two small interfaces (BookStorage.h):
//   BookSource    reads bytes from the book file (an EPUB is a ZIP, read from all over the file)
//   CacheStorage  keeps the book's index and laid-out pages, one folder per book
// The cache lives in /mnt/us/cindro3/cache/<book id>/ on the Kindle, next to the settings. Writes go
// to a temporary name and are renamed when finished, so a power-off can't leave a broken cache file.
#pragma once

#include <BookStorage.h>

#include <sys/stat.h>

#include <cstdio>
#include <string>

namespace cindro3 {

class FileBookSource final : public freeink::book::BookSource {
 public:
  ~FileBookSource() override { close(); }

  bool open(const std::string& path) {
    close();
    file_ = std::fopen(path.c_str(), "rb");
    if (!file_) return false;
    std::fseek(file_, 0, SEEK_END);
    size_ = static_cast<uint64_t>(std::ftell(file_));
    return true;
  }
  void close() {
    if (file_) std::fclose(file_);
    file_ = nullptr;
    size_ = 0;
  }

  int32_t readAt(uint64_t offset, void* dst, uint32_t len) override {
    if (!file_ || std::fseek(file_, static_cast<long>(offset), SEEK_SET) != 0) return -1;
    return static_cast<int32_t>(std::fread(dst, 1, len, file_));
  }
  uint64_t size() const override { return size_; }

 private:
  FILE* file_ = nullptr;
  uint64_t size_ = 0;
};

// Makes a folder and the folders above it (like "mkdir -p").
inline void makeFolders(const std::string& path) {
  for (size_t i = 1; i <= path.size(); ++i) {
    if (i == path.size() || path[i] == '/') mkdir(path.substr(0, i).c_str(), 0755);
  }
}

class FolderCacheStorage final : public freeink::book::CacheStorage {
 public:
  ~FolderCacheStorage() override { abortWrite(); }

  void setFolder(const std::string& dir) {
    abortWrite();
    dir_ = dir;
    makeFolders(dir_);
  }

  bool exists(const char* name) override { return fileSize(name) >= 0; }
  bool remove(const char* name) override { return std::remove(path(name).c_str()) == 0; }
  int64_t fileSize(const char* name) override {
    struct stat st;
    return stat(path(name).c_str(), &st) == 0 ? static_cast<int64_t>(st.st_size) : -1;
  }

  int32_t readAt(const char* name, uint32_t offset, void* dst, uint32_t len) override {
    // The last file read stays open: page turns read the same chapter file again and again.
    const std::string p = path(name);
    if (!readFile_ || p != readPath_) {
      if (readFile_) std::fclose(readFile_);
      readFile_ = std::fopen(p.c_str(), "rb");
      readPath_ = p;
      if (!readFile_) return -1;
    }
    if (std::fseek(readFile_, static_cast<long>(offset), SEEK_SET) != 0) return -1;
    return static_cast<int32_t>(std::fread(dst, 1, len, readFile_));
  }

  bool beginWrite(const char* name) override {
    abortWrite();
    writePath_ = path(name);
    writeFile_ = std::fopen((writePath_ + ".tmp").c_str(), "w+b");
    return writeFile_ != nullptr;
  }
  bool write(const void* data, uint32_t len) override {
    return writeFile_ && std::fwrite(data, 1, len, writeFile_) == len;
  }
  bool endWrite() override {
    if (!writeFile_) return false;
    const bool ok = std::fclose(writeFile_) == 0;
    writeFile_ = nullptr;
    if (readFile_ && readPath_ == writePath_) {  // an older copy may be open for reading
      std::fclose(readFile_);
      readFile_ = nullptr;
    }
    return ok && std::rename((writePath_ + ".tmp").c_str(), writePath_.c_str()) == 0;
  }
  int32_t readBackAt(uint32_t offset, void* dst, uint32_t len) override {
    if (!writeFile_) return -1;
    std::fflush(writeFile_);
    const long end = std::ftell(writeFile_);
    if (std::fseek(writeFile_, static_cast<long>(offset), SEEK_SET) != 0) return -1;
    const size_t n = std::fread(dst, 1, len, writeFile_);
    std::fseek(writeFile_, end, SEEK_SET);
    return static_cast<int32_t>(n);
  }

 private:
  std::string path(const char* name) const { return dir_ + "/" + name; }
  void abortWrite() {
    if (writeFile_) {
      std::fclose(writeFile_);
      std::remove((writePath_ + ".tmp").c_str());
      writeFile_ = nullptr;
    }
    if (readFile_) std::fclose(readFile_);
    readFile_ = nullptr;
    readPath_.clear();
  }

  std::string dir_;
  std::string readPath_, writePath_;
  FILE* readFile_ = nullptr;
  FILE* writeFile_ = nullptr;
};

}  // namespace cindro3
