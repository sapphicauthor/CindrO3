// Pictures from files (PNG, JPEG): the home background's "Random picture" / "Chosen picture" and the
// sleep screen's "Random picture", from the Kindle's sleep folders (/mnt/us/sleep and /mnt/us/.sleep,
// as AvesO3's sleep pictures). Decoded with the book engine's own decoders (pngle, TJpgDec), shrunk
// while decoding so a big photo never needs much memory.
#pragma once

#include <string>
#include <vector>

#include "covers.h"

namespace cindro3 {

// Loads a picture shrunk to just cover minW x minH (keeping its shape; never enlarged), as gray (a
// transparent PNG on white). False if it can't be read.
bool loadPicture(const std::string& path, int minW, int minH, Cover* out);

// The pictures (.png, .jpg, .jpeg) in these folders, sorted by name. Hidden files are skipped.
std::vector<std::string> picturesIn(const std::vector<std::string>& folders);

}  // namespace cindro3
