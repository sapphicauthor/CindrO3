// Every font on the Kindle, grouped into families, ready to be used anywhere in the app.
//
// Looks in (on the Kindle):
//   /mnt/us/fonts             your own fonts (the "fonts" folder you see over USB)
//   /usr/java/lib/fonts       the Kindle's built-in fonts (Bookerly and friends; not visible over USB)
// plus the app's own fonts/ folder. TTF and OTF files are used; anything else is ignored.
//
// Families come from the file names, the way font files are almost always named:
//   Montserrat-BoldItalic.ttf          -> family "Montserrat", style "BoldItalic"
//   Roboto_SemiCondensed-Medium.ttf    -> family "Roboto SemiCondensed", style "Medium"
//   Lora-VariableFont_wght.ttf         -> family "Lora", a variable font (its default style is used)
// Only fonts that can write English are listed: while scanning, each file's character map (a few
// KB) is checked for every letter A-Z, a-z and the digits 0-9. Fonts for other alphabets (Arabic,
// Bengali, Chinese, ...) and symbol fonts would only show "□" boxes in menus, so they're skipped, as
// is any file that can't be checked. The rest of the font isn't read until it's drawn, so scanning
// hundreds of fonts stays quick.
#pragma once

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cctype>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace cindro3 {

struct FontFace {
  std::string path;
  std::string style;  // "Regular", "BoldItalic", "VariableFont_wght", ...
  bool bold = false;
  bool italic = false;
  bool variable = false;
};

struct FontFamily {
  std::string name;
  std::string source;  // "Your fonts", "Kindle", "CindrO3"
  std::vector<FontFace> faces;

  // The face for normal text: Regular, else a non-italic variable font, else Book/Medium, else any
  // upright face, else the first one.
  const FontFace* regular() const { return pickRegular(); }
  // The face for titles: Bold, else SemiBold, ExtraBold, Black; else the regular face.
  const FontFace* bold() const {
    static const char* order[] = {"Bold", "SemiBold", "Semibold", "ExtraBold", "Black", "Heavy"};
    for (const char* want : order) {
      for (const FontFace& f : faces) {
        if (f.style == want) return &f;
      }
    }
    return regular();
  }
  // Slanted styles, for books (nullptr when the family has none).
  const FontFace* italic() const {
    for (const FontFace& f : faces) {
      if (f.style == "Italic") return &f;
    }
    for (const FontFace& f : faces) {
      if (f.italic && !f.bold && !f.variable) return &f;
    }
    for (const FontFace& f : faces) {
      if (f.italic && !f.bold) return &f;
    }
    return nullptr;
  }
  const FontFace* boldItalic() const {
    for (const FontFace& f : faces) {
      if (f.style == "BoldItalic") return &f;
    }
    for (const FontFace& f : faces) {
      if (f.italic && f.bold) return &f;
    }
    return nullptr;
  }

 private:
  const FontFace* pickRegular() const {
    static const char* order[] = {"Regular", "Book", "Roman", "Normal", "Medium", ""};
    for (const char* want : order) {
      for (const FontFace& f : faces) {
        if (f.style == want) return &f;
      }
    }
    for (const FontFace& f : faces) {
      if (f.variable && !f.italic) return &f;
    }
    for (const FontFace& f : faces) {
      if (!f.italic && !f.bold) return &f;
    }
    return faces.empty() ? nullptr : &faces.front();
  }
};

class FontLibrary {
 public:
  struct Folder {
    std::string path;
    std::string source;
    bool recursive;
  };

  // The places fonts are found on a Kindle, plus the app's own folder.
  static std::vector<Folder> kindleFolders(const std::string& appFonts) {
    return {{appFonts, "CindrO3", false},
            {"/mnt/us/fonts", "Your fonts", false},
            {"/usr/java/lib/fonts", "Kindle", false}};
  }

  void scan(const std::vector<Folder>& folders) {
    std::map<std::string, FontFamily> byName;
    skipped_ = 0;
    for (const Folder& folder : folders) scanFolder(folder.path, folder.source, folder.recursive, 0, byName);
    families_.clear();
    for (auto& entry : byName) {
      if (!entry.second.faces.empty()) families_.push_back(std::move(entry.second));
    }
    // Alphabetical, ignoring case.
    std::sort(families_.begin(), families_.end(), [](const FontFamily& a, const FontFamily& b) {
      return lower(a.name) < lower(b.name);
    });
  }

  const std::vector<FontFamily>& families() const { return families_; }
  int skippedFiles() const { return skipped_; }  // fonts left out: no English letters, or unreadable

  const FontFamily* find(const std::string& name) const {
    for (const FontFamily& f : families_) {
      if (f.name == name) return &f;
    }
    return nullptr;
  }

  // "Montserrat-BoldItalic.ttf" -> family "Montserrat", face style "BoldItalic". Public for tests.
  static bool parseFileName(const std::string& file, std::string* family, FontFace* face) {
    const size_t dot = file.rfind('.');
    if (dot == std::string::npos) return false;
    const std::string ext = lower(file.substr(dot + 1));
    if (ext != "ttf" && ext != "otf") return false;
    std::string base = file.substr(0, dot);
    std::string style = "Regular";
    // The first dash: "Roboto-Italic-VariableFont_wdth,wght" is family "Roboto", style
    // "Italic-VariableFont_wdth,wght" (family names in font files don't contain dashes).
    const size_t dash = base.find('-');
    if (dash != std::string::npos && dash > 0) {
      style = base.substr(dash + 1);
      base = base.substr(0, dash);
    }
    std::replace(base.begin(), base.end(), '_', ' ');
    *family = spaceWords(base);
    face->style = style;
    const std::string s = lower(style);
    face->variable = s.find("variablefont") != std::string::npos;
    face->italic = s.find("italic") != std::string::npos || s.find("oblique") != std::string::npos;
    face->bold = s.find("bold") != std::string::npos || s.find("black") != std::string::npos ||
                 s.find("heavy") != std::string::npos;
    return !family->empty();
  }

 private:
  // "NotoSansArabic" -> "Noto Sans Arabic": a space where a small letter meets a capital. Runs of
  // capitals stay together ("EBGaramond", "PT Serif").
  static std::string spaceWords(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
      const unsigned char c = static_cast<unsigned char>(s[i]);
      if (i > 0 && std::isupper(c) && std::islower(static_cast<unsigned char>(s[i - 1]))) out += ' ';
      out += s[i];
    }
    return out;
  }

 public:
  // Can this font file write English? True if it's a TrueType/OpenType font the font engine can
  // read (stb_truetype: TrueType or CFF outlines, a Unicode character map) and its map has every
  // letter and digit. Public for tests.
  static bool writesEnglish(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    const bool ok = checkFont(f);
    std::fclose(f);
    return ok;
  }

 private:
  static uint16_t u16(const uint8_t* p) { return static_cast<uint16_t>(p[0] << 8 | p[1]); }
  static uint32_t u32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) << 24 | static_cast<uint32_t>(p[1]) << 16 | static_cast<uint32_t>(p[2]) << 8 | p[3];
  }

  static bool readAt(FILE* f, uint32_t offset, std::vector<uint8_t>& out, uint32_t length) {
    out.resize(length);
    return std::fseek(f, static_cast<long>(offset), SEEK_SET) == 0 && std::fread(out.data(), 1, length, f) == length;
  }

  static bool checkFont(FILE* f) {
    std::vector<uint8_t> buf;
    if (!readAt(f, 0, buf, 12)) return false;
    const uint32_t kind = u32(buf.data());
    if (kind != 0x00010000 && kind != 0x4F54544F /* OTTO */ && kind != 0x74727565 /* true */) return false;
    const uint16_t tables = u16(buf.data() + 4);
    if (tables == 0 || tables > 512 || !readAt(f, 12, buf, tables * 16u)) return false;
    uint32_t cmapAt = 0, cmapLength = 0;
    bool outlines = false, head = false, hhea = false, hmtx = false;
    for (uint16_t i = 0; i < tables; ++i) {
      const uint8_t* entry = buf.data() + i * 16;
      const uint32_t tag = u32(entry);
      if (tag == 0x636D6170 /* cmap */) {
        cmapAt = u32(entry + 8);
        cmapLength = u32(entry + 12);
      }
      outlines |= tag == 0x676C7966 /* glyf */ || tag == 0x43464620 /* "CFF " */;
      head |= tag == 0x68656164;
      hhea |= tag == 0x68686561;
      hmtx |= tag == 0x686D7478;
    }
    if (!cmapAt || cmapLength < 4 || cmapLength > 8u * 1024 * 1024 || !outlines || !head || !hhea || !hmtx) {
      return false;
    }
    std::vector<uint8_t> cmap;
    if (!readAt(f, cmapAt, cmap, cmapLength)) return false;
    // The character map the font engine uses: like stb_truetype, the last Unicode one listed.
    const uint16_t maps = u16(cmap.data() + 2);
    if (4u + maps * 8u > cmap.size()) return false;
    uint32_t map = 0;
    for (uint16_t i = 0; i < maps; ++i) {
      const uint8_t* record = cmap.data() + 4 + i * 8;
      const uint16_t platform = u16(record), encoding = u16(record + 2);
      if ((platform == 3 && (encoding == 1 || encoding == 10)) || platform == 0) map = u32(record + 4);
    }
    if (!map) return false;
    for (const char* c = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"; *c; ++c) {
      if (!hasGlyph(cmap, map, static_cast<uint32_t>(*c))) return false;
    }
    return true;
  }

  // Does character map `map` (an offset into the cmap table) give `cp` a real glyph?
  static bool hasGlyph(const std::vector<uint8_t>& t, uint32_t map, uint32_t cp) {
    auto fits = [&](uint64_t at, uint64_t length) { return at + length <= t.size(); };
    if (!fits(map, 2)) return false;
    const uint8_t* d = t.data();
    switch (u16(d + map)) {
      case 0:  // one byte per character, 0-255
        return cp < 256 && fits(map + 6 + cp, 1) && d[map + 6 + cp] != 0;
      case 6: {  // one run of characters
        if (!fits(map, 10)) return false;
        const uint32_t first = u16(d + map + 6), count = u16(d + map + 8);
        if (cp < first || cp >= first + count || !fits(map + 10 + 2 * (cp - first), 2)) return false;
        return u16(d + map + 10 + 2 * (cp - first)) != 0;
      }
      case 4: {  // segments of characters (the usual one)
        if (!fits(map, 14)) return false;
        const uint32_t segX2 = u16(d + map + 6);
        const uint32_t ends = map + 14, starts = ends + segX2 + 2, deltas = starts + segX2, ranges = deltas + segX2;
        if (!fits(ranges, segX2)) return false;
        for (uint32_t s = 0; s < segX2; s += 2) {
          if (cp > u16(d + ends + s)) continue;
          const uint32_t start = u16(d + starts + s);
          if (cp < start) return false;
          const uint16_t delta = u16(d + deltas + s), rangeOffset = u16(d + ranges + s);
          if (rangeOffset == 0) return static_cast<uint16_t>(cp + delta) != 0;
          const uint64_t at = static_cast<uint64_t>(ranges) + s + rangeOffset + 2 * (cp - start);
          if (!fits(at, 2)) return false;
          const uint16_t glyph = u16(d + at);
          return glyph != 0 && static_cast<uint16_t>(glyph + delta) != 0;
        }
        return false;
      }
      case 12:
      case 13: {  // groups of characters (fonts beyond the first 65,536 characters)
        if (!fits(map, 16)) return false;
        const uint32_t groups = u32(d + map + 12);
        if (groups > 1000000 || !fits(map + 16, static_cast<uint64_t>(groups) * 12)) return false;
        for (uint32_t g = 0; g < groups; ++g) {
          const uint8_t* group = d + map + 16 + g * 12;
          const uint32_t first = u32(group), last = u32(group + 4), glyph = u32(group + 8);
          if (cp >= first && cp <= last) return u16(d + map) == 13 ? glyph != 0 : glyph + (cp - first) != 0;
        }
        return false;
      }
    }
    return false;  // a kind of map the font engine can't read
  }

  static std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
  }

  void scanFolder(const std::string& dir, const std::string& source, bool recursive, int depth,
                         std::map<std::string, FontFamily>& byName) {
    DIR* d = opendir(dir.c_str());
    if (!d) return;  // a folder that isn't there (e.g. on a computer) is simply skipped
    while (dirent* e = readdir(d)) {
      if (e->d_name[0] == '.') continue;
      const std::string path = dir + "/" + e->d_name;
      struct stat st;
      if (stat(path.c_str(), &st) != 0) continue;
      if (S_ISDIR(st.st_mode)) {
        if (recursive && depth < 3) scanFolder(path, source, recursive, depth + 1, byName);
        continue;
      }
      std::string family;
      FontFace face;
      if (!parseFileName(e->d_name, &family, &face)) continue;
      if (!writesEnglish(path)) {  // would only show "□" boxes (see the top of this file)
        ++skipped_;
        continue;
      }
      face.path = path;
      FontFamily& fam = byName[family];
      if (fam.name.empty()) {
        fam.name = family;
        fam.source = source;
      }
      // The same file name from two folders: the first folder (the app's, then yours) wins.
      bool seen = false;
      for (const FontFace& f : fam.faces) seen |= f.style == face.style;
      if (!seen) fam.faces.push_back(face);
    }
    closedir(d);
  }

  std::vector<FontFamily> families_;
  int skipped_ = 0;
};

}  // namespace cindro3
