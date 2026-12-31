// What this Kindle has: a front light, a warm light, Bluetooth. The pull-down pane shows only the
// controls that do something here (pane.h), and the light and radios don't send settings for parts
// that aren't there.
//
// Keyed by FBInk's name for the model (FBInkState::device_name, from its device table in
// third_party/FBInk/fbink_device_id.c). The facts are in docs/DEVICES.md. A model this table doesn't
// know (a Kindle newer than FBInk, or the simulator without CINDRO3_DEVICE) gets everything, as before:
// a control that does nothing is better than a missing one that would work.
#pragma once

#include <string>

namespace cindro3 {

// Rows at the bottom of the panel's memory that the glass doesn't show: the Paperwhite 2024 has 1696 rows
// and shows 1680. For centring things in what you can see.
inline int hiddenRows(int width, int height) { return width == 1272 && height == 1696 ? 16 : 0; }

struct Hardware {
  bool frontlight = true;  // a light at all (the Kindle 2014 and 2016 have none)
  bool warmth = true;      // a warm (amber) light: Paperwhite 5 and 6, Oasis 3, Scribe, Colorsoft
  bool bluetooth = true;   // Bluetooth (for audio); none before the Kindle 2016
  std::string model;       // FBInk's name for it ("" when unknown)
  bool known = false;      // the table below knows this model

  static Hardware forModel(const std::string& name) {
    Hardware h;
    h.model = name;
    struct Row {
      const char* name;
      bool frontlight, warmth, bluetooth;
    };
    // FBInk's names. Only touch Kindles that run firmware 5.x are listed.
    static const Row rows[] = {
        {"Touch", false, false, false},          // Kindle Touch (2011)
        {"PaperWhite", true, false, false},      // Paperwhite 1 (2012)
        {"PaperWhite 2", true, false, false},    // 2013
        {"Basic", false, false, false},          // Kindle 7th gen (2014)
        {"Voyage", true, false, false},          // 2014
        {"PaperWhite 3", true, false, false},    // 2015
        {"Oasis", true, false, true},            // 2016
        {"Basic 2", false, false, true},         // Kindle 8th gen (2016): Bluetooth for VoiceView
        {"Oasis 2", true, false, true},          // 2017
        {"PaperWhite 4", true, false, true},     // 2018
        {"Basic 3", true, false, true},          // Kindle 2019
        {"Oasis 3", true, true, true},           // 2019
        {"PaperWhite 5", true, true, true},      // 2021 (and Signature Edition)
        {"Basic 4", true, false, true},          // Kindle 2022
        {"Scribe", true, true, true},            // 2022
        {"Basic 5", true, false, true},          // Kindle 2024
        {"PaperWhite 6", true, true, true},      // 2024 (and Signature Edition)
        {"Scribe 2", true, true, true},          // 2024
        {"ColorSoft", true, true, true},         // 2024
        {"Scribe 3", true, true, true},          // 2025
        {"Scribe ColorSoft", true, true, true},  // 2025
        {"ColorSoft 2", true, true, true},       // 2026
    };
    for (const Row& r : rows) {
      if (name == r.name) {
        h.frontlight = r.frontlight;
        h.warmth = r.warmth && r.frontlight;
        h.bluetooth = r.bluetooth;
        h.known = true;
        break;
      }
    }
    return h;
  }
};

}  // namespace cindro3
