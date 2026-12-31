// The pull-down pane: AvesO3's control center (FrontlightPanelActivity), on the Kindle.
//
// A card hanging from the top of the screen (FreeInkUI's sheet, with its grabber), a status band with
// the clock and battery, the Brightness and Warmth slider rows (FreeInkUI's sliderRow: drag the bar or
// tap - / +), then a two-column grid of quick-setting tiles (FreeInkUI's tileGrid): Wi-Fi, Bluetooth,
// Night Mode and Backlight. With Wi-Fi and Bluetooth both off the Kindle is in Airplane Mode
// (radios.h), and the status band says so.
// Opened by a tap on the top header band or a swipe down from the top edge; closed by a swipe up or a
// tap below the card — as on AvesO3.
//
// AvesO3's Flip Screen and Page Touch tiles are left out: the Kindle's only button is power, so there
// is nothing to flip around or to switch touch off for. AvesO3's Refresh tile is not needed either:
// opening and closing the pane already does a full refresh. Its place is the Backlight on/off tile.
//
// TO ADD A TILE: add an id to PaneTile, add it to kPaneTiles, and give it a label, a state and an
// action in paneTileLabel(), paneTileChecked() and the switch in main.cpp's handlePaneTile().
// The grid grows by itself (two columns), and so does the card.
//
// Only what this Kindle has is shown (hardware.h): no Warmth slider without a warm light, no
// Brightness slider or Backlight tile without a light, no Bluetooth tile without Bluetooth.
#pragma once

#include <FreeInkApp.h>

#include "frontlight.h"
#include "hardware.h"
#include "radios.h"
#include "settings.h"
#include "scale.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

namespace cindro3 {

namespace ui = freeink::ui;

enum PaneTile : int16_t {  // stable ids: they are the tiles' action values
  TileNightMode = 0,
  TileBacklight = 1,
  TileWifi = 2,
  TileBluetooth = 3,
};

// The tiles, in the order they appear (left to right, top to bottom).
constexpr PaneTile kPaneTiles[] = {TileWifi, TileBluetooth, TileNightMode, TileBacklight};
constexpr int kPaneTileCount = static_cast<int>(sizeof(kPaneTiles) / sizeof(kPaneTiles[0]));
constexpr int kPaneMaxTiles = 8;

// Whether this Kindle has what a tile controls.
inline bool paneTileShown(PaneTile tile, const Hardware& hw) {
  switch (tile) {
    case TileBluetooth: return hw.bluetooth;
    case TileBacklight: return hw.frontlight;
    default: return true;
  }
}
inline int paneTilesShown(const Hardware& hw) {
  int n = 0;
  for (PaneTile tile : kPaneTiles) n += paneTileShown(tile, hw) ? 1 : 0;
  return n;
}
// Brightness and Warmth slider rows: as many as there are lights to set.
inline int paneSlidersShown(const Hardware& hw) { return (hw.frontlight ? 1 : 0) + (hw.warmth ? 1 : 0); }

// AvesO3's panel geometry (FrontlightPanelActivity.cpp), in design pixels; P() scales it to the
// screen (see scale.h). Tiles and sliders also grow to fit the text (textLines()).
inline int16_t paneSideMargin() { return P(16); }
inline int16_t paneTileHeight() { return fitText(84, textLines().body, 28); }
inline int16_t paneTileGap() { return P(16); }
inline int16_t paneGrabberHeight() { return screenScale().line(5); }
inline int16_t paneSliderHeight() { return fitText(56, textLines().body, 12); }  // the slider pill
constexpr uint8_t kPaneColumns = 2;

// The pane shows and changes the app's settings (settings.h).
using PaneSettings = Settings;

// The pane's actions; main.cpp picks the numbers.
struct PaneActions {
  ui::ActionId tile;            // value = PaneTile
  ui::ActionId brightness;      // slider drag (dragPermille)
  ui::ActionId brightnessStep;  // value = -1 / +1
  ui::ActionId warmth;
  ui::ActionId warmthStep;
};

inline const char* paneTileLabel(PaneTile tile, const PaneSettings&, const Frontlight& light,
                                 const Radios& radios) {
  switch (tile) {
    case TileWifi: return radios.wifi() ? "Wi-Fi: On" : "Wi-Fi: Off";
    case TileBluetooth: return radios.bluetooth() ? "Bluetooth: On" : "Bluetooth: Off";
    case TileNightMode: return "Night Mode";
    case TileBacklight: return light.on() ? "Backlight: On" : "Backlight: Off";
  }
  return "";
}

// A tile whose setting is on draws filled.
inline bool paneTileChecked(PaneTile tile, const PaneSettings& s, const Frontlight& light, const Radios& radios) {
  switch (tile) {
    case TileWifi: return radios.wifi();
    case TileBluetooth: return radios.bluetooth();
    case TileNightMode: return s.nightMode;
    case TileBacklight: return light.on();
  }
  return false;
}

// One slider row ("Brightness   62%", then - [====    ] +), as AvesO3's addSliderRow().
template <typename ScreenType>
void paneSlider(ScreenType& screen, const char* label, int level, ui::ActionId drag, ui::ActionId step) {
  static char readout[8];  // drawn immediately; FreeInkUI keeps no pointer afterwards
  std::snprintf(readout, sizeof(readout), "%d%%", Frontlight::percent(level));
  ui::SliderRowProps row;
  row.label = label;
  row.value = readout;
  row.sliderValue = level;
  row.max = Frontlight::kMaxLevel;
  row.sliderAction = drag;
  row.decrement = step;
  row.increment = step;
  row.decrementValue = -1;
  row.incrementValue = 1;
  screen.sliderRow(row, paneSliderHeight());
  screen.spacer(screen.theme().spaceMd);  // AvesO3 doubles the gap after each row
}

// Battery level in percent, or -1 when unknown.
inline int batteryPercent() {
  const char* paths[] = {"/sys/class/power_supply/bd71827_bat/capacity"};
  for (const char* path : paths) {
    if (FILE* f = std::fopen(path, "r")) {
      int value = -1;
      const int read = std::fscanf(f, "%d", &value);
      std::fclose(f);
      if (read == 1 && value >= 0 && value <= 100) return value;
    }
  }
  return -1;
}

// How tall the card is, mirroring FrontlightPanelActivity::computePanelBottom().
inline int16_t paneBottom(const ui::ThemeTokens& t, int16_t smallLineHeight, const Hardware& hw) {
  int y = t.spaceMd + smallLineHeight + t.spaceMd;  // status band
  // The slider rows: caption + gap + control + gap, then one more gap after each.
  y += paneSlidersShown(hw) * (smallLineHeight + t.spaceMd + paneSliderHeight() + 2 * t.spaceMd);
  y += t.spaceSm;
  y += ui::tileGridHeight(static_cast<uint16_t>(paneTilesShown(hw)), kPaneColumns, paneTileHeight(), paneTileGap()) +
       t.spaceSm;
  y += t.spaceLg + paneGrabberHeight() + t.spaceLg + t.spaceMd;  // the grabber band
  return static_cast<int16_t>(y);
}

// Draws the pane. `bottom` comes from paneBottom(); `tileAction` is the tiles' shared action.
template <typename ScreenType>
void buildPane(ScreenType& screen, const PaneSettings& settings, const Frontlight& light, const Radios& radios,
               const Hardware& hw, int16_t bottom, const PaneActions& actions) {
  const ui::ThemeTokens& theme = screen.theme();
  ui::SheetProps sheet;
  sheet.grabberHeight = paneGrabberHeight();
  sheet.grabberWidth = P(72);
  sheet.ruleWidth = screenScale().line(2);
  sheet.grabberMargin = theme.spaceLg;
  sheet.grabberInset = static_cast<int16_t>(theme.spaceLg + theme.spaceMd);
  screen.sheet(sheet, bottom);
  screen.insetContent(ui::Insets{0, paneSideMargin(), 0, paneSideMargin()});

  // Status band: clock on the left, Airplane Mode in the middle (when on), battery on the right.
  screen.spacer(theme.spaceMd);
  ui::TextStyle small;
  small.font = ui::FONT_SLOT_SMALL;
  const ui::Rect band = screen.takeTop(screen.target().lineHeight(small.font), theme.spaceMd);
  char clock[16];
  const std::time_t now = std::time(nullptr);
  std::strftime(clock, sizeof(clock), "%H:%M", std::localtime(&now));
  screen.target().text(band, clock, small);
  const int battery = batteryPercent();
  if (battery >= 0) {
    char label[8];
    std::snprintf(label, sizeof(label), "%d%%", battery);
    ui::TextStyle right = small;
    right.align = ui::TextAlign::Right;
    screen.target().text(band, label, right);
  }
  if (radios.airplane()) {
    ui::TextStyle middle = small;
    middle.align = ui::TextAlign::Center;
    screen.target().text(band, "Airplane Mode", middle);
  }

  // Brightness and warmth, as on AvesO3 (each only if this Kindle has that light).
  if (hw.frontlight) paneSlider(screen, "Brightness", light.brightness(), actions.brightness, actions.brightnessStep);
  if (hw.warmth) paneSlider(screen, "Warmth", light.warmth(), actions.warmth, actions.warmthStep);
  screen.spacer(theme.spaceSm);

  // The tiles. Item storage is static: FreeInkUI draws immediately, but keeps no pointers afterwards.
  // Each keeps its PaneTile id as its value, so a hidden tile doesn't shift the others' actions.
  static ui::TileGridItem items[kPaneMaxTiles];
  int count = 0;
  for (PaneTile tile : kPaneTiles) {
    if (!paneTileShown(tile, hw)) continue;
    items[count] = ui::TileGridItem{};
    items[count].label = paneTileLabel(tile, settings, light, radios);
    items[count].value = tile;
    items[count].state = paneTileChecked(tile, settings, light, radios) ? ui::StateChecked : ui::StateNormal;
    ++count;
  }
  ui::TileGridProps grid;
  grid.items = items;
  grid.count = static_cast<uint16_t>(count);
  grid.action = actions.tile;
  grid.columns = kPaneColumns;
  grid.tileHeight = paneTileHeight();
  grid.gap = paneTileGap();
  ui::TextStyle body;
  body.font = ui::FONT_SLOT_BODY;
  body.align = ui::TextAlign::Center;
  // All of them in the small font, if a wide font's words wouldn't fit a tile.
  const int room = (screen.body().width - (kPaneColumns - 1) * paneTileGap()) / kPaneColumns - 2 * theme.spaceMd;
  for (int i = 0; i < count; ++i)
    if (screen.target().measureText(ui::FONT_SLOT_BODY, items[i].label, body).width > room) body.font = ui::FONT_SLOT_SMALL;
  grid.text = body;
  screen.tileGrid(grid);
}

}  // namespace cindro3
