// Icons as pixel art, in the spirit of AvesO3's pixel heart (the Favorite mark): each is a
// 16 x 16 picture drawn with square pixels at a whole-number size, so it stays crisp on every Kindle.
// Whimsical on purpose (a design choice, 2026-11-25): a shelf of books, a crystal ball, a cog, a door...
//
// In the pictures: '#' ink, 'o' paper (drawn white, so an icon reads on a picture background),
// '+' grey (a checkerboard of ink), '.' clear. Drafted and previewed with a sprite sheet first.
#pragma once

#include <FreeInkUIDisplayTarget.h>

#include <algorithm>

namespace cindro3 {

enum class IconId { Folder, Library, Recent, Fonts, Touch, Exit, Book, Settings, Contents, More, Padlock, Delete };

namespace icon_detail {

constexpr int kSize = 16;
// A folder, with a little heart on its front
constexpr const char* kFolder[kSize] = {
    "................",
    "................",
    ".#####..........",
    "#ooooo#.........",
    "#oooooo########.",
    "#oooooooooooooo#",
    "################",
    "#oooooooooooooo#",
    "#oooooo#o#ooooo#",
    "#ooooo#####oooo#",
    "#oooooo###ooooo#",
    "#ooooooo#oooooo#",
    "#oooooooooooooo#",
    "################",
    "................",
    "................",
};
// AO3 Library: three books on a shelf, a twinkle above
constexpr const char* kLibrary[kSize] = {
    "................",
    "...........#....",
    "..........###...",
    ".####......#....",
    ".#oo#.###.......",
    ".####.#o#.####..",
    ".#oo#.#o#.#oo#..",
    ".#oo#.###.#oo#..",
    ".#oo#.#o#.####..",
    ".#oo#.#o#.#oo#..",
    ".#oo#.#o#.#oo#..",
    ".####.###.#oo#..",
    ".#oo#.#o#.####..",
    "################",
    ".#............#.",
    ".#............#.",
};
// Dashboard: a crystal ball on a little stand, a twinkle inside
constexpr const char* kRecent[kSize] = {
    "................",
    ".....######.....",
    "...##oooooo##...",
    "..#oo##oooooo#..",
    "..#o#oooo#ooo#..",
    ".#oo#ooo###ooo#.",
    ".#ooooo#####oo#.",
    ".#oooooo###ooo#.",
    ".#ooooooo#oooo#.",
    ".#oooooooooooo#.",
    "..#oooooooooo#..",
    "..#oooooooooo#..",
    "...##oooooo##...",
    "....########....",
    "...#+#+#+#+##...",
    "..############..",
};
// Text: a quill pen, and the line it wrote
constexpr const char* kFonts[kSize] = {
    ".............##.",
    "...........##o#.",
    "..........#oo+#.",
    ".........#oo+#..",
    "........#oo+#...",
    ".......#oo+#....",
    "......#oo+#.....",
    ".....#oo+#......",
    "....#oo+#.......",
    "....#o+#........",
    "...#o+#.........",
    "...###..........",
    "..##............",
    "..#.............",
    "................",
    "##.###.##.#####.",
};
// Touch: a pointing hand
constexpr const char* kTouch[kSize] = {
    "....##..........",
    "...#oo#.........",
    "...#oo#.........",
    "...#oo#.........",
    "...#oo####......",
    "...#oo#oo####...",
    "...#oo#oo#oo##..",
    "##.#oooooo#oo#..",
    "#o##oooooooooo#.",
    "#oo#oooooooooo#.",
    ".#ooooooooooooo#",
    "..#oooooooooooo#",
    "..#ooooooooooo#.",
    "...#oooooooooo#.",
    "....#oooooooo#..",
    ".....########...",
};
// Exit: an arched door, and an arrow out of it
constexpr const char* kExit[kSize] = {
    "................",
    "...#####........",
    "..#ooooo#.......",
    ".#ooooooo#......",
    ".#o#####o#......",
    ".#o#ooo#o#......",
    ".#o#ooo#o#..#...",
    ".#o#ooo#o#..##..",
    ".#o#o#o#o#######",
    ".#o#ooo#o#..##..",
    ".#o#ooo#o#..#...",
    ".#o#ooo#o#......",
    ".#o#ooo#o#......",
    ".#o#####o#......",
    ".#ooooooo#......",
    ".#########......",
};
// A book (Bookmarks, books in lists): closed, a ribbon hanging from its pages
constexpr const char* kBook[kSize] = {
    "................",
    "..###########...",
    "..#+#ooooooo##..",
    "..#+#o#####o#o#.",
    "..#+#ooooooo#o#.",
    "..#+#o###ooo#o#.",
    "..#+#ooooooo#o#.",
    "..#+#ooooooo#o#.",
    "..#+#ooooooo#o#.",
    "..#+#ooooooo#o#.",
    "..#+#ooooooo#o#.",
    "..#+#ooooooo#o#.",
    "..#+##########o#",
    "...###########o#",
    "........#o#.....",
    "........#.#.....",
};
// Settings: a cog with a round hole
constexpr const char* kSettings[kSize] = {
    "......####......",
    "......#oo#......",
    "..##..#oo#..##..",
    "..#o###oo###o#..",
    "..##oooooooo##..",
    "...#oooooooo#...",
    "####ooo##ooo####",
    "#oooooo..#ooooo#",
    "#ooooo#..#ooooo#",
    "####ooo##ooo####",
    "...#oooooooo#...",
    "..##oooooooo##..",
    "..#o###oo###o#..",
    "..##..#oo#..##..",
    "......#oo#......",
    "......####......",
};
// Contents: an unrolled scroll with lines on it
constexpr const char* kContents[kSize] = {
    "................",
    ".##############.",
    "#oo#ooooooooooo#",
    "#o##ooooooooooo#",
    ".###############",
    "...#oooooooooo#.",
    "...#o#o#####oo#.",
    "...#oooooooooo#.",
    "...#o#o####ooo#.",
    "...#oooooooooo#.",
    "...#o#o#####oo#.",
    "...#oooooooooo#.",
    "###############.",
    "#ooooooooooo##o#",
    "#ooooooooooo#oo#",
    ".##############.",
};
// More: three twinkles
constexpr const char* kMore[kSize] = {
    "................",
    "................",
    "................",
    "................",
    ".......#........",
    "......###.......",
    ".#...#####....#.",
    "###.#######..###",
    ".#...#####....#.",
    "......###.......",
    ".......#........",
    "................",
    "................",
    "................",
    "................",
    "................",
};
// PIN Lock: a padlock with a heart-shaped keyhole
constexpr const char* kPadlock[kSize] = {
    "................",
    ".....######.....",
    "....#oooooo#....",
    "...#oo####oo#...",
    "...#o#....#o#...",
    "...#o#....#o#...",
    "..############..",
    "..#oooooooooo#..",
    "..#ooo#oo#ooo#..",
    "..#oo######oo#..",
    "..#oo######oo#..",
    "..#ooo####ooo#..",
    "..#oooo##oooo#..",
    "..#oooooooooo#..",
    "..############..",
    "................",
};
// The PIN pad's delete key
constexpr const char* kDelete[kSize] = {
    "................",
    "................",
    "................",
    ".....##########.",
    "....#oooooooooo#",
    "...#ooo#oooo#oo#",
    "..#ooooo#oo#ooo#",
    ".#ooooooo##oooo#",
    ".#ooooooo##oooo#",
    "..#ooooo#oo#ooo#",
    "...#ooo#oooo#oo#",
    "....#oooooooooo#",
    ".....##########.",
    "................",
    "................",
    "................",
};

inline const char* const* picture(IconId id) {
  switch (id) {
    case IconId::Folder: return kFolder;
    case IconId::Library: return kLibrary;
    case IconId::Recent: return kRecent;
    case IconId::Fonts: return kFonts;
    case IconId::Touch: return kTouch;
    case IconId::Exit: return kExit;
    case IconId::Book: return kBook;
    case IconId::Settings: return kSettings;
    case IconId::Contents: return kContents;
    case IconId::More: return kMore;
    case IconId::Padlock: return kPadlock;
    case IconId::Delete: return kDelete;
  }
  return kBook;
}

}  // namespace icon_detail

// Draws `id` in a `size` x `size` square at (x, y): pixels of a whole-number size (as big as fit),
// centred in the square.
inline void drawIcon(freeink::ui::DisplayTarget& target, IconId id, int16_t x, int16_t y, int16_t size) {
  namespace ui = freeink::ui;
  const int px = std::max(1, (size + icon_detail::kSize / 3) / icon_detail::kSize);  // rounded, a little generously
  const int ox = x + (size - px * icon_detail::kSize) / 2, oy = y + (size - px * icon_detail::kSize) / 2;
  const char* const* rows = icon_detail::picture(id);
  for (int r = 0; r < icon_detail::kSize; ++r) {
    for (int c = 0; c < icon_detail::kSize; ++c) {
      const char ch = rows[r][c];
      if (ch == '.') continue;
      const bool ink = ch == '#' || (ch == '+' && (r + c) % 2 == 0);
      target.fill(ui::Rect{static_cast<int16_t>(ox + c * px), static_cast<int16_t>(oy + r * px), static_cast<int16_t>(px),
                           static_cast<int16_t>(px)},
                  ui::Paint::solid(ink ? ui::Color::Black : ui::Color::White));
    }
  }
}

}  // namespace cindro3
