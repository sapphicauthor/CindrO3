// Checks every font family in some folders the way the Fonts screen draws it: loads the regular
// face and draws each letter of the family's name at the preview size. Prints the families that
// would show "□" boxes, and why.
//
//   out/font_probe FOLDER...
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../src/font_library.h"
#include "../src/scale.h"
#include "../src/ui_fonts.h"

int main(int argc, char** argv) {
  std::vector<cindro3::FontLibrary::Folder> folders;
  for (int i = 1; i < argc; ++i) folders.push_back({argv[i], "test", true});
  cindro3::FontLibrary library;
  library.scan(folders);
  cindro3::screenScale() = cindro3::Scale(300);
  const uint16_t px = cindro3::UiFonts::px(cindro3::UiFonts::kBodyPx);
  int bad = 0, total = 0;
  for (const cindro3::FontFamily& family : library.families()) {
    ++total;
    const cindro3::FontFace* face = family.regular();
    cindro3::LoadedFont font;
    if (!face || !font.load(face->path, 64 * 1024)) {
      std::printf("CAN'T LOAD  %s\n", family.name.c_str());
      ++bad;
      continue;
    }
    if (std::getenv("PROBE_SIZES")) {
      std::printf("size %.3f  x%.2f  %s\n", font.letterSize(), cindro3::LoadedFont::kReferenceLetterSize / font.letterSize(),
                  family.name.c_str());
    }
    std::string missing, undrawable;
    for (unsigned char c : family.name) {
      if (c == ' ') continue;
      if (!font.chain().covers(c)) missing += static_cast<char>(c);
      else if (!font.chain().fontFor(c)->rasterize(c, px)) undrawable += static_cast<char>(c);
    }
    if (!missing.empty() || !undrawable.empty()) {
      ++bad;
      std::printf("BOXES  %-36s missing \"%s\"  can't draw \"%s\"  (%s)\n", family.name.c_str(), missing.c_str(),
                  undrawable.c_str(), face->path.substr(face->path.rfind('/') + 1).c_str());
    }
  }
  std::printf("%d of %d families would show boxes or can't load (%d files skipped: no English letters)\n", bad,
              total, library.skippedFiles());
  return 0;
}
