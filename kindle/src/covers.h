// Book covers for the home screen's carousel.
//
// A cover is the picture the book names as its cover (EPUB "cover-image"). It's decoded by the book
// engine at exactly the size it's shown (keeping its shape), as gray, and saved in the book's cache
// folder (art-<width>x<height>.pgm), so it's only made once. It's drawn with an ordered dither, like
// pictures inside books. Books without a cover get a plain card with their title.
//
// The book's title and author are saved too (DATA/books/<id>.cfg), so the carousel can show them
// for books that were never opened.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cindro3 {

struct Cover {
  std::vector<uint8_t> gray;  // width x height, 0 = black, 255 = white
  uint16_t width = 0, height = 0;
  std::string title, author;  // from the book ("" if unknown)
};

// The book's id: the name of its cache folder and progress file (from its path and size).
std::string bookIdFor(const std::string& path);

// A file's extension in lower case ("Story.Txt" -> "txt"; "" if it has none), so every check of a
// book's type ignores case, as the File Browser and the AO3 Library do.
std::string fileExtension(const std::string& path);

// Loads (or makes, the first time) the cover of `bookPath`, fitting inside maxWidth x height.
// Returns false when the book has no usable cover; `out->title`/`author` are still filled if known.
bool loadCover(const std::string& bookPath, const std::string& dataDir, uint16_t maxWidth, uint16_t height, Cover* out);

// Draws a gray picture into a 1-bit screen (set bit = white) at (x, y), dithered, clipped to the
// screen. `bufferWidth`/`bufferHeight` are the screen's size. Only the columns from `left` up to `right`
// are drawn.
void drawGray(uint8_t* buffer, int bufferWidth, int bufferHeight, int rowBytes, const Cover& cover, int x, int y,
              int left = 0, int right = 32767);

}  // namespace cindro3
