// CindrO3 for Kindle — the native app: a CrossPoint-style reader with AvesO3's look.
//
// Built on the FreeInk SDK: FreeInkUI draws the screens, FreeInkFont the fonts, FreeInkBook the books.
// Screens: Home (a carousel of book covers, or a plain list), Library (the Kindle's documents
// folder), Recent books, the Reader (with its settings pane at the bottom), Fonts and a touch test.
// The pull-down pane (light, Wi-Fi, Bluetooth, Night Mode) works everywhere.
//
// On the Kindle:   cindro3                 (launch.sh starts it; see package/)
// On a computer:   cindro3 --host OUT_PREFIX [SCRIPT]
//                  draws to OUT_PREFIX-001.pgm ... and plays touches from SCRIPT, one per line:
//                  "tap X Y", "hold X Y", "swipe left|right|up|down [X Y]", "down X Y", "move X Y", "up",
//                  "sleep" / "wake" (pretend the power service), "wait MS" (time passes, no touch).
//                  CINDRO3_BOOKS is the books folder there.
#include <FreeInkApp.h>
#include <FreeInkUIDisplayTarget.h>

#include <dirent.h>

#include <chrono>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <ctime>
#include <functional>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "ao3_query.h"
#include "bookmarks.h"
#include "covers.h"
#include "gencover.h"
#include "picture_file.h"
extern "C" {
#include "qrcode.h"
}
#include "gesture.h"
#include "icons.h"
#include "library_files.h"
#include "list_scroll.h"
#include "outline.h"
#include "pane.h"
#include "panel.h"
#include "radios.h"
#include "reader.h"
#include "scale.h"
#include "ui_fonts.h"
#include "rotation.h"
#include "pin_lock.h"
#ifdef CINDRO3_KINDLE
#include "kindle_input.h"
#else
#include "layout_check.h"
#endif

namespace ui = freeink::ui;
// Hit targets per screen, and action handlers. FreeInkUI silently drops a handler past the limit (an
// overflow once broke the carousel, Back and Exit), so the limits are roomy and main() checks them.
using App = ui::FreeInkApp<256, 96>;  // (small text on a big Kindle: many cards, each with pills)
using cindro3::P;

namespace {

enum : ui::ActionId {
  ActionExit = 1,
  ActionBack,
  ActionPaneTile,        // value = cindro3::PaneTile
  ActionBrightness,      // slider drag
  ActionBrightnessStep,  // value -1 / +1
  ActionWarmth,
  ActionWarmthStep,
  ActionFonts,
  ActionPickFont,    // value = index into the font list (-1 = the default)
  ActionLibrary,
  ActionRecent,
  ActionPickEntry,   // value = row in the Library / Recent list
  ActionCarousel,    // value = cover offset from the middle (-2..2)
  ActionMenuTool,    // reader menu: value 0 Contents, 1 Text, 2 More
  ActionMenuChapter, // value -1 / +1
  ActionMenuScrub,   // the progress track (dragPermille)
  ActionMenuRow,     // value = ReaderRow
  ActionMenuStep,    // value = ReaderRow * 2 + (0 minus, 1 plus)
  ActionMenuToc,     // value = row in the Contents panel
  ActionMenuTocPage, // value -1 / +1
  ActionPickBookmark,  // value = row in the Bookmarks list
  ActionPickToc,       // value = row in the Contents list
  ActionAllBookmarks,  // open the home screen's all-books bookmarks list
  ActionPickAllBookmark,  // value = row in that list
  ActionConfirmYes,    // the delete-bookmark dialog
  ActionConfirmNo,
  ActionAo3Library,    // open the AO3 Library
  ActionAo3Pick,       // value = row in the AO3 Library
  ActionAo3Index,      // index new books
  ActionAo3Stop,       // stop indexing early
  ActionAo3Done,       // back to the AO3 Library after indexing
  ActionSettings,      // open Settings
  ActionSettingsTab,   // value = settings tab
  ActionSettingsRow,   // value = SettingRow
  ActionAo3Files,      // the AO3 Library's Browse All Files
  ActionAo3Filter,     // open Sort & Filter
  ActionAo3FilterRow,  // value = FilterRow (or kFilterClear + FilterRow)
  ActionAo3Apply,      // apply Sort & Filter
  ActionAo3PickRow,    // value = row in the fandom / relationship picker
  ActionAo3Letter,     // value = initial bit (or kLettersClear)
  ActionAo3StatusTick, // value = row in the status filter
  ActionKey,           // value = the character (or kKeyBackspace)
  ActionKeyDone,       // the keyboard's Done
  ActionAo3BookRow,    // value = BookRow in a fic's menu
  ActionAo3SetStatus,  // value = Ao3Status
  ActionAo3SortMenu,   // open / close the library's Sort drop-down
  ActionAo3SortPick,   // value = index in ao3SortChoices()
  ActionAo3SortClose,  // a tap outside the open drop-down
  ActionAo3Pill,       // value = row * 8 + pill (a fandom or tag on a card)
  ActionAo3Pane,       // open the AO3 Library's menu pane
  ActionAo3PaneClose,  // a tap above it
  ActionAo3Explicit,   // the pane's Explicit button: only fics rated Explicit, on or off
  ActionGoHome,        // straight to the home screen
  ActionNoticeOk,      // close a notice
  ActionManual,        // Settings > User Manual
  ActionDashboard,     // open the Dashboard
  ActionDashTab,       // value = Dashboard tab
  ActionDashPick,      // value = row in the open tab
  ActionSeries,        // End of Book: the series list
  ActionPercentStep,   // Go to %: value = -10, -1, +1, +10
  ActionPercentTrack,  // Go to %: the track (dragPermille)
  ActionPercentGo,
  ActionStatusBarRow,  // value = row in Settings > Status bar
  ActionPicturePick,   // value = row in the picture picker
  ActionSeriesPick,    // value = row in the series list
  ActionPinKey,        // the PIN pad: value = a digit, kPinDelete or kPinLeave
  ActionFolderRow,     // the folder picker: value = row (-1 = up a folder)
  ActionFolderTick,    // the folder picker (Never Index): value = row to tick or untick
  ActionFolderUse,     // the folder picker: use this folder as the AO3 folder
  ActionFolderWhole,   // the folder picker: the whole Kindle again
};

enum class Page {
  Home, Fonts, Library, Reader, Bookmarks, AllBookmarks, Ao3Library, Ao3Indexing, Settings,
  Ao3Filter, Ao3Pick, Ao3Letters, Ao3StatusFilter, Keyboard, Ao3Book, Ao3BookStatus, Notice, Dashboard, EndOfBook, Series, GoToPercent, StatusBar, Pictures, Ao3Qr, Opening, PinLock, WebLink, PictureView, FolderPicker
};
enum class FontsFor { Interface, Reading };
// Text sizes for books, in points (a point is 1/72 inch, the same physical size on every Kindle).
constexpr int kTextSizes[] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 18, 20, 22, 24, 28, 32};
constexpr int kTextSizeCount = static_cast<int>(sizeof(kTextSizes) / sizeof(kTextSizes[0]));

// The reader menu's Text and More settings (Settings::readerLineSpacing ... are indexes here).
const char* const kSpacingNames[] = {"Compact", "Tight", "Normal", "Wide", "Extra Wide"};
const uint16_t kSpacingPct[] = {78, 88, 100, 115, 130};  // AvesO3's 0.8-1.1, tighter and wider on the Kindle
const char* const kMarginNames[] = {"Narrow", "Small", "Normal", "Wide", "Extra Wide"};
const int kMarginPx[] = {0, 16, 26, 40, 56};  // each side, in design pixels (Narrow is 1 screen pixel)
const char* const kAlignNames[] = {"Justify", "Left", "Center", "Right"};
const uint8_t kAlignEngine[] = {4, 1, 3, 2};  // the book engine's TextAlign
const char* const kOrientNames[] = {"Portrait", "Landscape", "Upside Down", "Landscape (Left)"};
const int kAutoTurnRates[] = {0, 1, 3, 6, 12};  // pages per minute (0 = off), as AvesO3's
constexpr int kAutoTurnCount = 5;

constexpr int kNoPick = -2;
constexpr int kFullRefreshEvery = 8;  // page turns between full refreshes (clears e-ink ghosting)
constexpr ui::FontId kPreviewSlot = 3;  // slots 0-2 are the app's small/body/title fonts
constexpr ui::FontId kStatusSlot = 4;   // the reader's status line
constexpr ui::FontId kSquareSlot = 5;   // the AO3 square's letters (smaller than small, to fit its quarters)
constexpr ui::FontId kCardTitleSlot = 6;  // AO3 Library titles: bold, at the small text's size
constexpr ui::FontId kKeypadSlot = 7;     // the PIN pad's digits: big and bold, as a phone's keypad

// One row of the table of contents: a title, the chapter (spine index) to jump to, and its depth.
struct TocRow {
  std::string title;
  int chapter = 0;
  int depth = 0;
};

// One bookmark for the home "Bookmarks" screen, which gathers them from every book.
struct GlobalBookmark {
  std::string book;   // the book's file path (to reopen it)
  std::string record; // the DATA/books/<id>.cfg it's kept in (an updated book's old id, until reopened)
  std::string title;  // the book's title
  cindro3::Bookmark mark;
};

constexpr int kConfirmBookmark = 0, kConfirmAllBookmark = 1, kConfirmBook = 2;

// A row in the AO3 Library's fandom / relationship picker.
struct Ao3PickRow {
  std::string label, value;
  int count = 0;
  int kind = 0;  // 0 Any, 1 None (no relationship), 2 a name
};
constexpr uint32_t kWakeSwipeMs = 8000;  // the wake screen waits this long for a swipe
constexpr uint32_t kPinIdleMs = 20000;   // the PIN screen, on waking, waits this long after the last touch
constexpr int kPinDelete = 10, kPinLeave = 11;  // the PIN pad's bottom corners (ActionPinKey)
constexpr double kPinKeyFraction = 1.0 / 16;    // a PIN key's height, as a share of the screen's (small, for privacy)
// While asleep, the app also asks the power service whether the Kindle is really asleep, so a missed
// wake event can never strand you on a blank screen: not in the first few seconds (the Kindle is
// still settling into sleep), then every 1.5 s, slowing to every 10 s after a minute. A real suspend
// freezes the app, so this costs nothing while the Kindle is properly asleep.
constexpr uint32_t kAsleepGraceMs = 4000, kStateCheckMs = 1500, kStateCheckSlowMs = 10000;
// The wake slider's movement on e-ink: the ripples flow a step this often while it waits, and a frame
// at most every kWakeDragFrameMs while a finger pulls the sword up.
constexpr uint32_t kWakeFlowMs = 600, kWakeDragFrameMs = 220;
// The wake slider's white border over a sleep picture: at least 4 screen pixels all round, so it stays
// visible on dark or busy backgrounds (wider on denser screens, never narrower).

struct State {
  cindro3::Panel* panel = nullptr;
  cindro3::Frontlight* light = nullptr;
  cindro3::Radios* radios = nullptr;
  App* app = nullptr;
  App* paneApp = nullptr;  // to clear FreeInkUI's tap flash: on the pane a tile's fill IS its state
  App* menuApp = nullptr;  // the reader settings pane
  cindro3::Settings settings;  // everything you can change, saved as it changes (settings.h)
  ui::DisplayTarget* target = nullptr;
  cindro3::UiFonts* fonts = nullptr;
  cindro3::FontLibrary* library = nullptr;
  std::string fontDir;  // the app's own fonts/ folder
  std::string dataDir;  // settings, covers, page caches, reading positions
  std::string booksRoot;  // the Kindle's documents folder

  Page page = Page::Home;
  bool exit = false;
  long long exitStartMs = 0;  // when Exit was tapped (for the log)
  bool fullRefreshNext = false;

  // Pull-down pane.
  bool paneOpen = false, closePane = false;
  int16_t paneBottom = 0;
  cindro3::Hardware hardware;  // what this Kindle has (light, warm light, Bluetooth): hardware.h
  int16_t openBand = 0;  // taps above this line (the header band) open the pane

  // Fonts screen.
  FontsFor fontsFor = FontsFor::Interface;
  bool fontsFromSettings = false;  // the Fonts screen was opened from Settings (Back returns there)
  int settingsTab = 0;
  int fontPage = 0, fontPages = 1;
  int pickedFont = kNoPick;  // set by a tap, applied by the main loop
  char fontNote[128] = "";

  // Library and Recent books.
  cindro3::LibraryFolder folder;
  int listPage = 0, listPages = 1;
  int pickedEntry = -1;
  std::string listNote;

  // Home carousel.
  std::vector<std::string> carousel;  // books, the middle one first
  int carouselAt = 0;
  int carouselTap = 99;  // a tapped cover (offset), handled by the main loop
  std::map<std::string, cindro3::Cover> covers;  // "path@WxH" -> cover
  std::map<std::string, bool> noCover;

  // Reader.
  cindro3::Reader* reader = nullptr;
  std::unique_ptr<cindro3::BookFonts> bookFonts;
  std::string bookFontsName;
  std::string pendingOpen;  // a book to open once "Opening..." is on screen
  // PIN Lock (pin_lock.h): the PIN screen's state, the screen it leads back to, and (when it came up
  // on waking) when it puts the Kindle back to sleep if nothing is typed.
  cindro3::PinEntry pin;
  bool backAfterMenu = false;  // the reader menu is closing for a swipe-up Back: leave the book after
  Page pinReturn = Page::Home;
  std::string pinDeletePath;  // a book waiting for the PIN before it's deleted (PIN Lock on)
  std::string webUrl;  // a web link from a book, shown as a QR code (Page::WebLink)
  size_t pictureIndex = 0;  // the picture shown full screen (Page::PictureView)
  std::string folderPickPath;  // the folder picker's folder (Settings > Library)
  bool folderPickNever = false;  // picking Never Index folders (else the AO3 folder)
  std::vector<std::string> folderPickRows;  // its subfolders, as shown
  bool pinFromWake = false;
  uint32_t pinIdleUntil = 0;
  bool menuOpen = false, closeMenu = false;
  int16_t menuTop = 0;  // the reader settings pane's top edge
  int pendingSize = -1;  // a text size picked in the pane (or a pinch), applied when the finger lifts
  bool pinching = false;      // a two-finger pinch/spread is changing the reader font size
  int pinchAnchorIndex = 0;   // the size index when the pinch began
  int pagesSinceFull = 0;
  int readerPanel = 0;     // the reader menu: 0 toolbar, 1 Text, 2 More, 3 Contents
  int tocPage = 0;         // the Contents panel's page
  int panelPage = 0;       // the Text or More panel's page (when its rows don't all fit)
  int pendingScrub = -1;   // a place picked on the progress track (permille), jumped to when the finger lifts
  int autoTurn = 0;        // auto turn pages: index into kAutoTurnRates (0 = off)
  uint32_t lastAutoTurnMs = 0;
  std::vector<cindro3::Bookmark> bookmarks;  // for the open book, kept in step with its .cfg
  int pickedBookmark = -1;                  // a tapped row in the Bookmarks list
  std::vector<TocRow> toc;                  // the open book's table of contents (built on demand)
  int pickedToc = -1;                       // a tapped row in the Contents list
  std::vector<GlobalBookmark> allBookmarks;  // every book's bookmarks, for the home "Bookmarks" screen
  int pickedAllBookmark = -1;                // a tapped row in that screen
  cindro3::ReadingPosition openAt;            // where to open the next book (a bookmark), if hasOpenAt
  bool hasOpenAt = false;
  // The AO3 Library (ao3_library.h): the index, the rows shown (fics, sorted by title), indexing.
  cindro3::Ao3Library ao3;
  bool ao3Loaded = false;
  std::vector<size_t> ao3Rows;
  int pickedAo3 = -1;
  long long ao3LastFrameMs = 0;
  size_t ao3SavedAt = 0;  // books done when the index was last saved (it's saved as it goes)
  // The AO3 Library is one scrolling list (list_scroll.h): how far it's scrolled (kept while you visit
  // its other screens), and, from when it was last drawn, where each card starts and its window's height.
  int ao3Scroll = 0;
  std::vector<int> ao3Tops;
  int ao3View = 0;
  std::map<std::string, int16_t> ao3CardHeights;     // each card's height, by book (for this font and width)
  std::string ao3CardKey;
  bool ao3SortOpen = false;  // the library's Sort drop-down is open
  bool ao3PaneOpen = false;  // the library's menu pane is open
  long long cleanAgainAt = 0;  // the second full refresh after a pane opens or closes (0 = none)
  int orientation = 0;                 // the screen's turn right now (rotation.h; only ever non-zero in the reader)
  std::vector<uint8_t> rotatedPage;    // the book page, drawn turned, before it's copied onto the panel
  std::vector<uint8_t> homeBg;         // the Raincloud home background (1 bit), for homeBgKey's book
  std::string homeRandomPick;          // Random picture: this visit's picture ("" = generated art)
  uint32_t homeArtSeed = 1;            // ...and its art when there are no pictures
  std::vector<std::string> pictureList;  // the picture picker's pictures
  std::vector<std::string> pictureFolders;  // the Kindle's sleep folders (/mnt/us/sleep, /mnt/us/.sleep)
  std::string homeBgKey;
  std::function<void(int)> rotateTouch;  // (the Kindle only) turns its touches with the orientation
  // Where to go back to after tapping a fandom or tag: the filters and scroll before each tap.
  std::vector<std::pair<cindro3::Ao3Filter, int>> ao3History;
  cindro3::Ao3Filter ao3Filter, ao3Pending;  // Sort & Filter: applied, and being edited
  enum class PickKind { Fandom, Relationship, Character } ao3PickKind = PickKind::Fandom;  // what the picker lists
  std::vector<Ao3PickRow> ao3Pick;
  bool ao3LettersForTitle = true;            // the letter grid is for Title starts (else Author)
  std::string ao3BookPath, ao3BookNote;      // the fic whose menu is open; what just happened there
  std::string kbTitle, kbHint, kbText;       // the on-screen keyboard
  std::string indexRoot;                     // where Index New Books looks (the Kindle's drive)
  std::string manualPath;                    // the built-in User Manual (data/manual.epub)
  Page readerReturn = Page::Home;            // the screen the open book was opened from
  std::string noticeTitle, noticeText;       // the Notice screen (e.g. a book that couldn't be opened)
  int dashTab = -1;                          // the Dashboard's tab (-1: the first that has something)
  std::vector<std::string> dashRows;         // the books on the open tab
  int pickedDash = -1;
  Page ao3BookReturn = Page::Ao3Library;     // where a fic's menu goes back to
  std::vector<size_t> seriesRows;            // the Series screen: index entries, in part order
  std::string seriesPath;                    // ...the fic it's the series of
  Page seriesReturn = Page::EndOfBook;
  std::vector<cindro3::ReadingPosition> linkBack;  // where you were before following footnotes / links
  int pendingPercent = 0;                    // the Go to % screen's choice
  long long lastTurnMs = 0;                  // the last page turn (reading speed)
  int turnsSinceSave = 0;
  bool indexWholeDevice = false;             // ...skipping the system folders at its top
  // Delete-bookmark confirmation (long press on a bookmark row).
  bool confirmOpen = false;
  int confirmKind = 0;         // what Yes deletes: kConfirmBookmark, kConfirmAllBookmark or kConfirmBook
  int confirmBookmark = -1;    // the bookmark row being deleted
  std::string confirmPath;     // the book being deleted
  int confirmChoice = -1;      // set by a Yes (1) / No (0) tap, handled by the main loop

  // Sleep and wake. Asleep: the screen is blank and touches are ignored. Locked: just woken, showing
  // the wake screen until a swipe up from the bottom (or back to sleep after 8 seconds).
  enum class Power { Awake, Asleep, Locked } power = Power::Awake;
  uint32_t lockUntil = 0;
  int lockStartY = -1;  // where a finger landed on the wake screen (-1 = none)
  std::vector<uint8_t> sleepBackground;  // what the screen shows while asleep (1-bit, like the panel)
  uint32_t asleepSince = 0, lastStateCheck = 0;
  bool sleepBackgroundBlank = true;  // nothing to lay back in (skip the compositor: faster frames)
  int wakeDragY = -1;                // where the finger is while pulling the sword up (-1 = not)
  int wakePhase = 0;                 // the ripples' flow (one step per frame)
  uint32_t wakeNextFrame = 0;        // when the wake slider may draw its next frame
  uint32_t lightRecheckAt = 0;       // shortly after waking: make sure the light is still yours
  std::string simPowerd = "active";  // host tests: the pretend power service's state

};

// --- Small drawing helpers ---------------------------------------------------------------------

// The screen as drawn: the panel's own size, or turned sideways in a landscape reading orientation.
int16_t viewW(const State& state) { return state.target->deviceContext().width; }
int16_t viewH(const State& state) { return state.target->deviceContext().height; }

long long steadyMs();
// A pane opened, closed or changed size: a full refresh now and another a moment later, so no
// ghost of it is left on the e-ink (a design choice, 2026-11-25).
void cleanTwice(State& state) {
  state.fullRefreshNext = true;
  state.cleanAgainAt = steadyMs() + 400;
}

ui::TextStyle textStyle(ui::FontId font, ui::TextAlign align = ui::TextAlign::Left) {
  ui::TextStyle s;
  s.font = font;
  s.align = align;
  return s;
}

// A line of text across the screen, going on over up to two more when it doesn't fit on one (big text,
// a small Kindle), so nothing it says is lost.
void drawLine(App::ScreenType& screen, const char* text, ui::FontId font) {
  ui::TextStyle st = textStyle(font);
  st.maxLines = 3;
  const int16_t h = std::max<int16_t>(screen.target().lineHeight(font),
                                      ui::measureWrappedText(screen.target(), text, st, screen.body().width).height);
  screen.target().text(screen.takeTop(static_cast<int16_t>(h + 6)), text, st);
}

// A one-line header across the full width (like AvesO3's screens), then Lyra's side margins.
void headerAndMargins(App::ScreenType& screen, const char* title) {
  const ui::ThemeTokens& theme = screen.theme();
  const int room = screen.body().width - 2 * theme.headerSidePadding;
  ui::HeaderProps props;
  props.title = title;
  props.borderEdges = ui::EdgeBottom;
  props.titleText = theme.titleText;
  props.titleText.align = theme.headerTitleAlign;
  if (screen.target().measureText(props.titleText.font, title, props.titleText).width > room) props.titleText.font = kCardTitleSlot;
  screen.header(props);
  const int16_t m = P(20);  // Lyra contentSidePadding
  screen.setContentMargin(ui::Insets{static_cast<int16_t>(screen.theme().headerHeight + P(16)), m, m, m});
}

// Text vertically centred in a band.
void textIn(ui::DisplayTarget& target, ui::Rect band, const std::string& text, ui::FontId font,
            ui::TextAlign align = ui::TextAlign::Left) {
  const int16_t h = static_cast<int16_t>(target.lineHeight(font));
  target.text(ui::Rect{band.x, static_cast<int16_t>(band.y + (band.height - h) / 2), band.width, h}, text.c_str(),
              textStyle(font, align));
}

// `font`, or the size below it when `text` doesn't fit `width` on one line (or `height`): a button's or a
// setting's name in smaller letters says more than one cut off with "...".
ui::FontId fontThatFits(const ui::DisplayTarget& t, const std::string& text, int width, ui::FontId font, int height = 32767) {
  if (t.measureText(font, text.c_str(), textStyle(font)).width <= width && t.lineHeight(font) <= height) return font;
  return font == ui::FONT_SLOT_TITLE ? kCardTitleSlot : font == ui::FONT_SLOT_BODY ? ui::FONT_SLOT_SMALL : font;
}

// As textIn(), for names (buttons, tabs, settings): smaller when they don't fit.
void labelIn(ui::DisplayTarget& t, ui::Rect band, const std::string& text, ui::FontId font,
             ui::TextAlign align = ui::TextAlign::Left) {
  textIn(t, band, text, fontThatFits(t, text, band.width, font, band.height), align);
}

// A setting's row: its name on the left, its value (small) on the right. The value gets the width it
// needs, up to half, and the name all the rest.
void nameAndValue(ui::DisplayTarget& t, ui::Rect row, const std::string& name, const std::string& value,
                  ui::FontId font = ui::FONT_SLOT_BODY) {
  const int need = value.empty() ? 0 : t.measureText(ui::FONT_SLOT_SMALL, value.c_str(), textStyle(ui::FONT_SLOT_SMALL)).width;
  const int gap = value.empty() ? 0 : P(12), nameNeeds = t.measureText(font, name.c_str(), textStyle(font)).width;
  const int valueW = std::min(need, std::max(row.width / 2, row.width - nameNeeds - gap));
  labelIn(t, ui::Rect{row.x, row.y, static_cast<int16_t>(row.width - valueW - gap), row.height}, name, font);
  if (valueW > 0)
    textIn(t, ui::Rect{static_cast<int16_t>(row.right() - valueW), row.y, static_cast<int16_t>(valueW), row.height}, value,
           ui::FONT_SLOT_SMALL, ui::TextAlign::Right);
}

int16_t listRowHeight() { return cindro3::fitText(54, cindro3::textLines().body, 16); }

// For a screen with a fixed number of rows (it can't go on to a next page): the usual row height, or
// lower if that's what it takes for all of them to fit in `room`.
int16_t fittedRowHeight(int room, int rows) {
  return static_cast<int16_t>(std::min<int>(listRowHeight(), room / std::max(1, rows)));
}

int rowsPerPage(int16_t height) {
  const int rows = height / listRowHeight();
  return rows < 1 ? 1 : rows;
}

std::string percentText(int permille) { return std::to_string((permille + 5) / 10) + "%"; }

// --- Books -------------------------------------------------------------------------------------

bool fileExists(const std::string& path) {
  struct stat st;
  return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

std::string bookProgressPath(const State& state, const std::string& book) {
  return state.dataDir + "/books/" + cindro3::bookIdFor(book) + ".cfg";
}

void removeTree(const std::string& path);

// The records in DATA/books/ (one .cfg per book id) for which `match(record)` is true. A book's id
// mixes in its file size, so a fic re-downloaded with new chapters gets a new id, and its old record
// (place, bookmarks, title) stays under the old one: these find such records by what's in them.
template <typename Match>
std::vector<std::string> recordsWhere(const State& state, Match match) {
  std::vector<std::string> found;
  const std::string dir = state.dataDir + "/books";
  DIR* d = opendir(dir.c_str());
  if (!d) return found;
  while (dirent* entry = readdir(d)) {
    const std::string name = entry->d_name;
    if (name.size() < 5 || name.compare(name.size() - 4, 4, ".cfg") != 0) continue;
    cindro3::SettingsFile f;
    if (f.load(dir + "/" + name) && match(f)) found.push_back(dir + "/" + name);
  }
  closedir(d);
  return found;
}

// Every record that names `book` as its file (written by reading it, or by loading its cover).
std::vector<std::string> recordsOf(const State& state, const std::string& book) {
  return recordsWhere(state, [&](const cindro3::SettingsFile& f) { return f.get("source") == book; });
}

// A record's id is its file name; its page layouts and cover pictures are in DATA/cache/<id>/.
std::string cacheOfRecord(const State& state, const std::string& record) {
  const size_t slash = record.rfind('/');
  return state.dataDir + "/cache/" + record.substr(slash + 1, record.size() - slash - 1 - 4);
}

void removeRecord(const State& state, const std::string& record) {
  std::remove(record.c_str());
  removeTree(cacheOfRecord(state, record));
}

// Titles compared as a reader would: case and spaces at the ends don't matter.
bool sameName(std::string a, std::string b) {
  const auto tidy = [](std::string& s) {
    const size_t start = s.find_first_not_of(" \t"), end = s.find_last_not_of(" \t");
    s = start == std::string::npos ? std::string() : s.substr(start, end - start + 1);
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  };
  tidy(a);
  tidy(b);
  return a == b;
}

// Opening a book that was updated (same path, new size, so a new id) and hasn't been read since:
// the newest old record with a reading place moves to the new id, so the place and bookmarks carry
// over, if it looks like the same work: the same title or the same author (a fic renamed on AO3
// keeps its author; a different fic downloaded under a deleted one's file name shares neither).
// The other old records for the path go, with their layouts and covers, except any that hold
// bookmarks: those are never thrown away (they stay listed under Bookmarks; deleting the book
// erases them).
void adoptRecordOfUpdatedBook(State& state, const std::string& book) {
  const std::string now = state.dataDir + "/books/" + cindro3::bookIdFor(book) + ".cfg";
  cindro3::SettingsFile current;
  current.load(now);
  if (!current.get("chapter").empty()) return;  // read under this id already
  const std::string title = state.reader->title(), author = state.reader->author();
  std::string best;
  time_t bestTime = 0;
  std::vector<std::string> others;
  for (const std::string& old : recordsOf(state, book)) {
    if (old == now) continue;
    cindro3::SettingsFile f;
    f.load(old);
    struct stat st;
    const time_t when = stat(old.c_str(), &st) == 0 ? st.st_mtime : 0;
    const bool sameWork = (!title.empty() && sameName(f.get("title"), title)) ||
                          (!author.empty() && sameName(f.get("author"), author));
    if (sameWork && !f.get("chapter").empty() && (best.empty() || when > bestTime)) {
      if (!best.empty()) others.push_back(best);
      best = old;
      bestTime = when;
    } else {
      others.push_back(old);
    }
  }
  for (const std::string& old : others) {
    cindro3::SettingsFile f;
    f.load(old);
    if (f.getInt("bookmarks", 0) == 0) removeRecord(state, old);
  }
  if (best.empty()) return;
  removeTree(cacheOfRecord(state, best));  // the old version's layouts and cover don't fit the new one
  if (std::rename(best.c_str(), now.c_str()) != 0) return;
  cindro3::SettingsFile moved;  // the old version's "no cover" doesn't hold for the new one
  if (moved.load(now) && !moved.get("no_cover").empty()) {
    moved.erase("no_cover");
    moved.save(now);
  }
  std::fprintf(stderr, "book: an updated book keeps its place and bookmarks\n");
}

cindro3::BookProgress progressOf(const State& state, const std::string& book) {
  cindro3::BookProgress progress;
  progress.load(bookProgressPath(state, book));
  return progress;
}

std::string displayTitle(const State& state, const std::string& book) {
  const cindro3::BookProgress p = progressOf(state, book);
  if (!p.title.empty()) return p.title;
  std::string name = book.substr(book.rfind('/') + 1);
  name = name.substr(0, name.rfind('.'));
  std::replace(name.begin(), name.end(), '_', ' ');
  return name;
}

// Every book in the Library (its top folder and the folders inside it), with its date.
void collectBooks(const std::string& dir, int depth, std::vector<std::pair<long, std::string>>& out) {
  DIR* d = opendir(dir.c_str());
  if (!d) return;
  while (dirent* e = readdir(d)) {
    const std::string name = e->d_name;
    if (name.empty() || name[0] == '.') continue;
    const std::string path = dir + "/" + name;
    struct stat st;
    if (stat(path.c_str(), &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) {
      const bool sideFolder = name.size() > 4 && name.compare(name.size() - 4, 4, ".sdr") == 0;
      if (depth < 1 && !sideFolder) collectBooks(path, depth + 1, out);
    } else if (cindro3::LibraryFolder::isBook(name)) {
      out.push_back({static_cast<long>(st.st_mtime), path});
    }
  }
  closedir(d);
}

// The home carousel: your pinned books and the last ones you opened (Settings::carouselBooks).
void buildCarousel(State& state) {
  state.carousel.clear();
  if (state.settings.hideHomeBooks) {  // privacy: Settings > Books on Home: Hidden
    state.carouselAt = 0;
    return;
  }
  state.carousel = state.settings.carouselBooks([](const std::string& book) { return fileExists(book); }, [&] {
    std::vector<std::pair<long, std::string>> found;
    collectBooks(state.booksRoot, 0, found);
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<std::string> newest;
    for (const auto& book : found) newest.push_back(book.second);
    return newest;
  });
  if (state.carouselAt >= static_cast<int>(state.carousel.size())) state.carouselAt = 0;
}

// Gathers every book's bookmarks for the home "Bookmarks" screen. A book whose file is gone has its
// saved file (bookmarks and reading position) deleted automatically, so stale bookmarks don't linger.
void buildAllBookmarks(State& state) {
  state.allBookmarks.clear();
  const std::string dir = state.dataDir + "/books";
  DIR* d = opendir(dir.c_str());
  if (!d) return;
  while (dirent* entry = readdir(d)) {
    const std::string name = entry->d_name;
    if (name.size() < 5 || name.substr(name.size() - 4) != ".cfg") continue;
    const std::string cfg = dir + "/" + name;
    cindro3::BookProgress progress;
    if (!progress.load(cfg)) continue;
    // A book we know the path of, but whose file is gone: forget it entirely.
    if (!progress.source.empty() && !fileExists(progress.source)) {
      removeRecord(state, cfg);  // and its page layouts and cover pictures
      continue;
    }
    if (progress.source.empty() || !fileExists(progress.source)) continue;  // can't reopen it: skip
    for (const cindro3::Bookmark& m : cindro3::loadBookmarks(cfg)) {
      GlobalBookmark g;
      g.book = progress.source;
      g.record = cfg;
      g.title = !progress.title.empty() ? progress.title : displayTitle(state, progress.source);
      g.mark = m;
      state.allBookmarks.push_back(g);
    }
  }
  closedir(d);
  std::sort(state.allBookmarks.begin(), state.allBookmarks.end(), [](const GlobalBookmark& a, const GlobalBookmark& b) {
    if (a.title != b.title) return a.title < b.title;
    return a.mark < b.mark;
  });
}

// Removes a folder and everything in it (or a single file).
void removeTree(const std::string& path) {
  DIR* d = opendir(path.c_str());
  if (!d) {
    std::remove(path.c_str());
    return;
  }
  while (dirent* entry = readdir(d)) {
    const std::string name = entry->d_name;
    if (name == "." || name == "..") continue;
    const std::string child = path + "/" + name;
    struct stat st;
    if (lstat(child.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) removeTree(child);
    else std::remove(child.c_str());
  }
  closedir(d);
  rmdir(path.c_str());
}

// Deletes a book and every trace of it, as a privacy feature: the file, its page and cover cache, its
// reading place and bookmarks, any .sdr sidecar folder next to it, and every mention of it in the
// settings (recent, pinned, last book) and in memory. The log doesn't name the book.
// The AO3 index and your Sort & Filter choices, loaded once (no index yet is fine: it starts empty).
void ensureAo3(State& state) {
  if (state.ao3Loaded) return;
  state.ao3.load();
  state.ao3Filter.load(state.ao3.viewPath());
  state.ao3.loadLater();
  state.ao3Loaded = true;
}

// The fics a filter shows: the index through Sort & Filter (ao3_query.h), then through Hide Finished Fics
// (Settings > Library) and the library menu's Explicit button.
std::vector<size_t> ao3Shown(const State& state, const cindro3::Ao3Filter& filter) {
  std::vector<size_t> rows = cindro3::ao3View(state.ao3, filter);
  rows.erase(std::remove_if(rows.begin(), rows.end(),
                            [&](size_t i) {
                              const cindro3::Ao3Entry& e = state.ao3.entries[i];
                              return (state.settings.hideFinished && e.status == cindro3::kFinished) ||
                                     (state.settings.explicitOnly && e.fic.rating != 'E');
                            }),
             rows.end());
  return rows;
}

void ao3Rebuild(State& state) { state.ao3Rows = ao3Shown(state, state.ao3Filter); }

void go(State& state, Page page);

// Index New Books: the AO3 folder (Settings > Library), or the whole Kindle minus its system
// folders, skipping the Never Index folders.
void startIndexing(State& state) {
  state.ao3.neverIndex = state.settings.neverIndex;
  struct stat st;
  const std::string& folder = state.settings.ao3Folder;
  if (!folder.empty() && stat(folder.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) state.ao3.begin(folder, false);
  else state.ao3.begin(state.indexRoot, state.indexWholeDevice);
  state.ao3SavedAt = 0;
  std::fprintf(stderr, "ao3: indexing %zu books\n", state.ao3.run.total);
  go(state, Page::Ao3Indexing);
}

void wipeBook(State& state, const std::string& book) {
  if (state.reader->isOpen() && state.reader->path() == book) {
    state.reader->close();
    state.bookmarks.clear();
  }
  // The book's id mixes in its file size, so work out every path *before* the file is gone.
  const std::string placeFile = bookProgressPath(state, book);
  // Its title and author, wherever they're known (its record, older versions' records, the AO3
  // index), to find cover records from before 0.32.1 that don't name their file.
  std::vector<std::pair<std::string, std::string>> names;
  const auto addName = [&](const std::string& t, const std::string& a) {
    if (!t.empty()) names.emplace_back(t, a);
  };
  {
    const cindro3::BookProgress known = progressOf(state, book);
    addName(known.title, known.author);
    for (const std::string& record : recordsOf(state, book)) {
      cindro3::SettingsFile f;
      if (f.load(record)) addName(f.get("title"), f.get("author"));
    }
    ensureAo3(state);
    if (const cindro3::Ao3Entry* e = state.ao3.find(book)) addName(e->fic.title, e->fic.author);
  }
  const std::string cacheDir = state.dataDir + "/cache/" + cindro3::bookIdFor(book);
  std::remove(book.c_str());        // the book itself
  std::remove(placeFile.c_str());   // its reading place, title, bookmarks
  removeTree(cacheDir);             // its page layouts and cover pictures
  for (const std::string& record : recordsOf(state, book)) removeRecord(state, record);  // earlier versions
  // Cover records from before 0.32.1 don't name their file: those with this book's title and author go
  // too (at worst another copy of the same work loses its cached cover, which comes back).
  for (const std::string& record : recordsWhere(state, [&](const cindro3::SettingsFile& f) {
         if (!f.get("source").empty()) return false;
         for (const auto& n : names) {
           if (sameName(f.get("title"), n.first) && sameName(f.get("author"), n.second)) return true;
         }
         return false;
       }))
    removeRecord(state, record);
  const size_t dot = book.rfind('.'), slash = book.rfind('/');
  if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) {
    removeTree(book.substr(0, dot) + ".sdr");  // a reader's sidecar folder (book.epub -> book.sdr/)
  }
  const auto drop = [&](std::vector<std::string>& list) {
    list.erase(std::remove(list.begin(), list.end(), book), list.end());
  };
  drop(state.settings.recent);
  drop(state.settings.pinned);
  drop(state.settings.offHome);
  if (state.settings.lastBook == book) state.settings.lastBook.clear();
  state.settings.save();
  const std::string prefix = book + "@";
  for (auto it = state.covers.begin(); it != state.covers.end();) {
    it = it->first.compare(0, prefix.size(), prefix) == 0 ? state.covers.erase(it) : std::next(it);
  }
  for (auto it = state.noCover.begin(); it != state.noCover.end();) {
    it = it->first.compare(0, prefix.size(), prefix) == 0 ? state.noCover.erase(it) : std::next(it);
  }
  state.folder.open(state.folder.path());  // the Library list without it
  ensureAo3(state);  // and out of the AO3 Library's index (its title, tags and summary)
  // forget() runs even for a book without a row: its marks may be kept aside (another AO3 folder)
  // and its failures.log lines must go too.
  const bool listed = state.ao3.find(book) != nullptr;
  state.ao3.forget(book);
  if (listed) {
    state.ao3.save();
    ao3Rebuild(state);
  } else {
    state.ao3.saveMarks();
  }
  buildCarousel(state);
  // The Kindle's own library may still list it until it rescans: the launcher asks for that once
  // the app closes and the Kindle's home screen is back (package/launch.sh).
  if (FILE* f = std::fopen((state.dataDir + "/rescan-library").c_str(), "w")) std::fclose(f);
  std::fprintf(stderr, "book: deleted a book and everything about it\n");
}

// Pins or unpins a book, saves, and rebuilds the carousel, keeping the same book centred.
void togglePinCarousel(State& state, const std::string& book) {
  auto& pinned = state.settings.pinned;
  if (pinned.size() >= cindro3::Settings::kMaxPinned && !state.settings.isPinned(book))  // pins whose file is gone don't count
    pinned.erase(std::remove_if(pinned.begin(), pinned.end(), [](const std::string& p) { return !fileExists(p); }), pinned.end());
  state.settings.togglePin(book);
  state.settings.save();
  const std::string centred = state.carousel.empty() ? "" : state.carousel[static_cast<size_t>(state.carouselAt)];
  buildCarousel(state);
  for (size_t i = 0; i < state.carousel.size(); ++i) {
    if (state.carousel[i] == centred) {
      state.carouselAt = static_cast<int>(i);
      break;
    }
  }
}

// The carousel turns like a ring when there are enough books: the book `offset` places from the
// middle, or -1 when that slot stays empty (too few books to fill both sides without repeats).
int carouselBook(const State& state, int offset) {
  const int n = static_cast<int>(state.carousel.size());
  if (n == 0 || 2 * std::abs(offset) >= n + (offset > 0 ? 1 : 0)) return -1;
  return ((state.carouselAt + offset) % n + n) % n;
}

const cindro3::Cover* coverFor(State& state, const std::string& book, int16_t width, int16_t height) {
  const std::string key = book + "@" + std::to_string(width) + "x" + std::to_string(height);
  auto it = state.covers.find(key);
  if (it != state.covers.end()) return &it->second;
  if (state.noCover.count(key)) return nullptr;
  cindro3::Cover cover;
  if (!cindro3::loadCover(book, state.dataDir, static_cast<uint16_t>(width), static_cast<uint16_t>(height), &cover)) {
    state.noCover[key] = true;
    return nullptr;
  }
  if (state.covers.size() > 40) state.covers.clear();
  return &(state.covers[key] = std::move(cover));
}

// The reading font: the one chosen, else the first of these the Kindle has.
const cindro3::FontFamily* defaultReadingFamily(const State& state) {
  for (const char* name : {"Bookerly", "Literata", "Noto Serif", "Georgia", "Ubuntu"}) {
    if (const cindro3::FontFamily* f = state.library->find(name)) return f;
  }
  return state.library->families().empty() ? nullptr : &state.library->families().front();
}

const cindro3::FontFamily* readingFamily(const State& state) {
  if (!state.settings.readerFont.empty()) {
    if (const cindro3::FontFamily* f = state.library->find(state.settings.readerFont)) return f;
  }
  return defaultReadingFamily(state);
}

int16_t statusBarHeight(State& state) {
  state.fonts->useSmallPlain(*state.target, kStatusSlot, 20);  // the reading status line (20 design px: easy to read)
  const int bar = state.settings.sbProgressBar == 2 ? 0 : P(2 + 2 * state.settings.sbBarThickness) + P(6);
  return static_cast<int16_t>(state.target->lineHeight(kStatusSlot) + P(22) + bar);
}

// "12 min", "1 h 5 min", "Less Than a Minute".
std::string minutesText(long long ms) {
  const long long min = (ms + 30000) / 60000;
  if (min < 1) return "Less Than a Minute";
  if (min < 60) return std::to_string(min) + " min";
  return std::to_string(min / 60) + " h" + (min % 60 ? " " + std::to_string(min % 60) + " min" : "");
}

// Time left in the chapter or the book, from your reading speed ("" until it's known).
std::string timeLeftText(State& state) {
  const cindro3::Settings& s = state.settings;
  cindro3::Reader& reader = *state.reader;
  if (s.sbTimeLeft == 0 || s.readerMsPerPage <= 0) return "";
  const int chapterLeft = std::max(1, reader.pagesInChapter() - reader.page());
  if (s.sbTimeLeft == 1) return minutesText(static_cast<long long>(chapterLeft) * s.readerMsPerPage) + " Left in Chapter";
  // The book: its pages, estimated from this chapter's pages and its share of the book.
  const double share = std::max(0.001, reader.chapterShare());
  const double bookPages = reader.pagesInChapter() / share;
  const double left = std::max(static_cast<double>(chapterLeft), (1.0 - reader.progress()) * bookPages);
  return minutesText(static_cast<long long>(left * s.readerMsPerPage)) + " Left in Book";
}

int textSizeIndex(int pt) {
  int best = 0;
  for (int i = 0; i < kTextSizeCount; ++i) {
    if (std::abs(kTextSizes[i] - pt) < std::abs(kTextSizes[best] - pt)) best = i;
  }
  return best;
}

// Page geometry and fonts for the reader, from the settings.
void applyReaderStyle(State& state) {
  const cindro3::FontFamily* family = readingFamily(state);
  if (family && (!state.bookFonts || state.bookFontsName != family->name)) {
    std::unique_ptr<cindro3::BookFonts> fonts(new cindro3::BookFonts());
    if (fonts->load(*family, state.fontDir + "/NotoSans-Regular.ttf")) {
      state.bookFonts = std::move(fonts);
      state.bookFontsName = family->name;
    }
  }
  if (!state.bookFonts) return;
  cindro3::PageStyle style;
  style.width = viewW(state);  // turned sideways in a landscape orientation
  style.height = viewH(state);
  // Narrow is 1 screen pixel from each edge (a design choice); the others are design pixels.
  style.marginLeft = style.marginRight = state.settings.readerMargins == 0 ? 1 : P(kMarginPx[state.settings.readerMargins]);
  style.lineSpacingPct = kSpacingPct[state.settings.readerLineSpacing];
  style.align = kAlignEngine[state.settings.readerAlign];
  style.bookStyle = state.settings.readerBookStyle != 0;
  style.hyphenate = state.settings.readerHyphenation != 0;
  static const uint16_t kParaSpacingPct[] = {0, 100, 200};  // None, Normal (the book's), Extra
  style.paragraphSpacingPct = kParaSpacingPct[state.settings.readerParaSpacing];
  style.embeddedStyles = state.settings.readerEmbedded != 0;
  style.images = static_cast<uint8_t>(state.settings.readerImages);
  style.marginTop = P(26);
  style.marginBottom = static_cast<int16_t>(statusBarHeight(state) + P(10));
  style.textPx = static_cast<uint16_t>(kTextSizes[textSizeIndex(state.settings.readerSizePt)] * state.panel->dpi() / 72);
  style.fonts = state.bookFonts.get();
  state.reader->setStyle(style);
}

// Remembers the place in the current book (every page turn).
void saveProgress(State& state) {
  if (!state.reader->isOpen()) return;
  cindro3::BookProgress progress = progressOf(state, state.reader->path());
  const cindro3::ReadingPosition at = state.reader->position();
  progress.chapter = at.chapter;
  progress.character = at.character;
  progress.permille = static_cast<int>(state.reader->progress() * 1000 + 0.5);
  progress.title = state.reader->title();
  progress.author = state.reader->author();
  progress.source = state.reader->path();  // so the all-bookmarks list can reopen this book
  cindro3::makeFolders(state.dataDir + "/books");
  progress.save();
}

// Is the page the reader is on bookmarked?
bool currentPageBookmarked(const State& state) {
  if (!state.reader->isOpen()) return false;
  const cindro3::ReadingPosition at = state.reader->position();
  return cindro3::bookmarkOnPage(state.bookmarks, at.chapter, at.character, state.reader->pageEndCharacter()) >= 0;
}

// Adds a bookmark at the current page, or removes the one that's there. Saves to the book's file.
void toggleCurrentBookmark(State& state) {
  if (!state.reader->isOpen()) return;
  const cindro3::ReadingPosition at = state.reader->position();
  const int permille = static_cast<int>(state.reader->progress() * 1000 + 0.5);
  // Remove the bookmark anywhere on this page (it may have been made at another text size), else add one.
  const int on = cindro3::bookmarkOnPage(state.bookmarks, at.chapter, at.character, state.reader->pageEndCharacter());
  bool added = false;
  if (on >= 0) state.bookmarks.erase(state.bookmarks.begin() + on);
  else added = cindro3::toggleBookmark(state.bookmarks, at.chapter, at.character, permille);
  if (added) {  // remember the chapter's title and the page's first words (shown in the lists)
    for (cindro3::Bookmark& b : state.bookmarks)
      if (b.samePlace(at.chapter, at.character)) {
        b.chapterTitle = state.reader->chapterTitle();
        b.words = state.reader->pageWords(90);
      }
  }
  std::fprintf(stderr, "bookmark: %s at chapter %d, character %u\n", added ? "added" : "removed", at.chapter + 1,
               at.character);
  cindro3::makeFolders(state.dataDir + "/books");
  cindro3::saveBookmarks(bookProgressPath(state, state.reader->path()), state.bookmarks);
}

// --- Screens -----------------------------------------------------------------------------------

// A bookmark's two lines: its chapter (or "Chapter 3" for one made before details were kept) and,
// smaller, the first words of its page in quotes.
int16_t bookmarkRowHeight() {
  const cindro3::TextLines& l = cindro3::textLines();
  return static_cast<int16_t>(std::max<int>(listRowHeight(), l.body + l.small + P(18)));
}

void drawBookmarkLines(ui::DisplayTarget& t, ui::Rect r, const std::string& first, const cindro3::Bookmark& b) {
  const cindro3::TextLines& l = cindro3::textLines();
  const int16_t top = static_cast<int16_t>(r.y + (r.height - l.body - l.small) / 2);
  textIn(t, ui::Rect{r.x, top, r.width, l.body}, first, ui::FONT_SLOT_BODY);
  std::string second = b.words.empty() ? std::string() : "\xE2\x80\x9C" + b.words + "\xE2\x80\x9D";
  textIn(t, ui::Rect{r.x, static_cast<int16_t>(top + l.body), r.width, l.small}, second, ui::FONT_SLOT_SMALL);
}

std::string bookmarkChapter(const cindro3::Bookmark& b) {
  return !b.chapterTitle.empty() ? b.chapterTitle : "Chapter " + std::to_string(b.chapter + 1);
}

// A book's generated cover (gencover.h), the same every time: seeded by its AO3 work id (and series)
// when it's in the AO3 Library, else its title and author. Kept with the real covers.
const cindro3::Cover& generatedCoverFor(State& state, const std::string& book, int16_t width, int16_t height,
                                       std::string* authorOut = nullptr) {
  ensureAo3(state);
  const cindro3::Ao3Entry* e = state.ao3.find(book);
  const std::string title = e && !e->fic.title.empty() ? e->fic.title : displayTitle(state, book);
  std::string author = e ? e->fic.author : std::string();
  if (author.empty()) {  // the book's own record (the cover loader keeps its title and author there)
    cindro3::SettingsFile meta;
    if (meta.load(state.dataDir + "/books/" + cindro3::bookIdFor(book) + ".cfg")) author = meta.get("author");
  }
  if (authorOut) *authorOut = author;
  const std::string key = "gen:" + book + "@" + std::to_string(width) + "x" + std::to_string(height);
  auto it = state.covers.find(key);
  if (it != state.covers.end()) return it->second;
  cindro3::Cover c;
  cindro3::generateCover(e ? cindro3::coverSeed(title, author, e->fic.workId, e->fic.series, e->fic.seriesPart)
                          : cindro3::coverSeed(title, author),
                        width, height, &c);
  if (state.covers.size() > 40) state.covers.clear();
  return state.covers[key] = std::move(c);
}

// --- The Raincloud home background (AvesO3's RaincloudTheme) ---
// The carousel's middle book's cover (its generated art if it has none), cropped to fill the screen
// and dithered; the home screen is drawn on white first, then the picture laid back in around it
// with a white border of at least 4 px round every bit of interface and text (outline.h).

// Crops a picture to fill w x h (keeping its shape) into `out`.
void cropToFill(const cindro3::Cover& c, int w, int h, cindro3::Cover* out) {
  out->width = static_cast<uint16_t>(w);
  out->height = static_cast<uint16_t>(h);
  out->gray.assign(static_cast<size_t>(w) * h, 255);
  if (c.width == 0 || c.height == 0) return;
  const double scale = std::max(static_cast<double>(w) / c.width, static_cast<double>(h) / c.height);
  const double ox = (c.width * scale - w) / 2, oy = (c.height * scale - h) / 2;
  for (int y = 0; y < h; ++y) {
    const int sy = std::min<int>(c.height - 1, static_cast<int>((y + oy) / scale));
    for (int x = 0; x < w; ++x) {
      const int sx = std::min<int>(c.width - 1, static_cast<int>((x + ox) / scale));
      out->gray[static_cast<size_t>(y) * w + x] = c.gray[static_cast<size_t>(sy) * c.width + sx];
    }
  }
}

// The background for the book at the middle of the carousel, made once per book (1 bit, as the panel).
const std::vector<uint8_t>* homeBackground(State& state) {
  const int mode = state.settings.homeBackground;
  // None, or Book Cover with no book on Home (none yet, or Books on Home: Hidden): plain white.
  if (mode == 3 || (mode == 0 && state.carousel.empty())) return nullptr;
  const std::string book = mode == 0 ? state.carousel[static_cast<size_t>(state.carouselAt)] : std::string();
  // What to show: a picture (Random / Chosen), the book's cover, or generated art.
  std::string picturePath;
  if (mode == 1) picturePath = state.homeRandomPick;
  if (mode == 2) picturePath = state.settings.homePicture;
  const std::string key = mode == 0 ? "book:" + book
                          : !picturePath.empty() ? "picture:" + picturePath
                                                 : "art:" + std::to_string(state.homeArtSeed);
  if (key == state.homeBgKey && !state.homeBg.empty()) return &state.homeBg;
  const int W = state.panel->width(), H = state.panel->height();
  cindro3::Cover picture, filled;
  if (mode != 0) {
    if (picturePath.empty() || !cindro3::loadPicture(picturePath, W, H, &picture)) {
      cindro3::CoverSeed seed;
      seed.style = seed.detail = state.homeArtSeed;  // no pictures: fresh generated art
      cindro3::generateCover(seed, W, H, &picture);
    }
  } else if (!cindro3::loadCover(book, state.dataDir, static_cast<uint16_t>(W), static_cast<uint16_t>(H), &picture)) {
    picture = generatedCoverFor(state, book, static_cast<int16_t>(W), static_cast<int16_t>(H));
  }
  std::fprintf(stderr, "home: background from %s\n",
               key.compare(0, 5, "book:") == 0 ? "the book" : key.compare(0, 8, "picture:") == 0 ? "a picture" : "generated art");
  cropToFill(picture, W, H, &filled);
  state.homeBg.assign(static_cast<size_t>(state.panel->rowBytes()) * H, 0xFF);
  cindro3::drawGray(state.homeBg.data(), W, H, state.panel->rowBytes(), filled, 0, 0);
  state.homeBgKey = key;
  return &state.homeBg;
}

// The frame round every cover in the carousel. The middle one's is no different: it stands out by its
// size and by being in front.
int16_t coverBorder() { return cindro3::screenScale().line(2); }

// Home, carousel theme: the book's title, its cover in the middle with its neighbours tucked behind
// on both sides, then the menu with icons.
struct CarouselCard {
  std::string book;              // "" where there are too few books to fill the place
  ui::Rect slot;                 // where the card is, frame and all
  int16_t mostW = 0, mostH = 0;  // the most its cover may take (without the frame)
};
struct CarouselLayout {
  CarouselCard card[5];  // offsets -2..2 (index 2 = the middle)
  int16_t bottom = 0;
};

// How big a card is: as tall as its place, and as wide as its cover's own shape makes it, so no cover is
// cropped or gets white bars. Only a cover too wide for `mostW` makes a lower card, so that all of it
// shows. A book without a cover picture gets a 2:3 card.
void measureCard(State& state, CarouselCard& c, int mostW, int height) {
  const int16_t frame = static_cast<int16_t>(2 * coverBorder());
  c.mostW = static_cast<int16_t>(mostW - frame);
  c.mostH = static_cast<int16_t>(height - frame);
  c.slot.width = static_cast<int16_t>(height * 2 / 3);
  c.slot.height = static_cast<int16_t>(height);
  if (c.book.empty()) return;
  if (const cindro3::Cover* cover = coverFor(state, c.book, c.mostW, c.mostH)) {
    c.slot.width = std::max<int16_t>(static_cast<int16_t>(cover->width + frame), P(40));  // (wide enough to tap)
    c.slot.height = static_cast<int16_t>(cover->height + frame);
  }
}

CarouselLayout carouselLayout(State& state, int16_t top, int16_t middleH) {
  CarouselLayout l;
  const int W = state.panel->width(), cy = top + middleH / 2, mostW = W * 3 / 4;
  const int tuck = P(12);  // how much of a card is behind the one in front, at least
  l.bottom = static_cast<int16_t>(top + middleH);
  for (int offset = -2; offset <= 2; ++offset) {
    const int at = carouselBook(state, offset);
    if (at >= 0) l.card[offset + 2].book = state.carousel[static_cast<size_t>(at)];
  }
  CarouselCard& middle = l.card[2];
  measureCard(state, middle, mostW, middleH);
  middle.slot.x = static_cast<int16_t>((W - middle.slot.width) / 2);
  middle.slot.y = static_cast<int16_t>(cy - middle.slot.height / 2);
  // The others are a little lower the further out they are. Their outer edges show; the rest is behind the
  // next card in.
  const int sideRoom = (W - middle.slot.width) / 2 - P(16);
  for (int side : {-1, 1}) {
    int edge = side < 0 ? middle.slot.x : middle.slot.right(), room = sideRoom;
    for (int ring : {1, 2}) {
      CarouselCard& c = l.card[2 + ring * side];
      if (c.book.empty()) continue;
      const int size = ring == 1 ? 86 : 74;  // % of the middle one's
      measureCard(state, c, mostW * size / 100, middle.slot.height * size / 100);
      const int shows = std::min<int>(ring == 1 ? sideRoom * 55 / 100 : room, c.slot.width - tuck);
      edge += side * shows;
      room -= shows;
      c.slot.x = static_cast<int16_t>(side < 0 ? edge : edge - c.slot.width);
      c.slot.y = static_cast<int16_t>(cy - c.slot.height / 2);
    }
  }
  return l;
}

// The part of a card that can show: a wide one beside the middle could come out again on the other side,
// so it ends at the middle of the screen, behind the card in front.
ui::Rect carouselShown(const State& state, const ui::Rect& slot, int offset) {
  const int half = state.panel->width() / 2;
  const int left = offset > 0 ? std::max<int>(slot.x, half) : slot.x;
  const int right = offset < 0 ? std::min<int>(slot.right(), half) : slot.right();
  return ui::Rect{static_cast<int16_t>(left), slot.y, static_cast<int16_t>(std::max(0, right - left)), slot.height};
}

void drawCover(State& state, const CarouselCard& card, int offset) {
  ui::DisplayTarget& t = *state.target;
  const std::string& book = card.book;
  const ui::Rect slot = card.slot;
  const bool middle = offset == 0;
  const int16_t border = coverBorder();
  const uint8_t radius = static_cast<uint8_t>(P(5));
  // A filled dot in the top-right corner marks a pinned book (drawn last, over the cover art).
  const bool pinned = state.settings.isPinned(book);
  auto drawPin = [&]() {
    if (!pinned) return;
    const int16_t s = static_cast<int16_t>(P(middle ? 18 : 12));
    t.fill(ui::Rect{static_cast<int16_t>(slot.x + slot.width - s - border - P(3)),
                    static_cast<int16_t>(slot.y + border + P(3)), s, s},
           ui::Paint::solid(ui::Color::Black), static_cast<uint8_t>(s / 2));
  };
  // A white card (hides what's behind), then the picture or the title.
  const ui::Rect wholeScreen = t.clipRect(), shown = carouselShown(state, slot, offset);
  t.setClipRect(shown);
  t.fill(slot, ui::Paint::solid(ui::Color::Black), radius);
  const ui::Rect art{static_cast<int16_t>(slot.x + border), static_cast<int16_t>(slot.y + border),
                     static_cast<int16_t>(slot.width - 2 * border), static_cast<int16_t>(slot.height - 2 * border)};
  t.fill(art, ui::Paint::solid(ui::Color::White), static_cast<uint8_t>(radius > border ? radius - border : 0));
  if (const cindro3::Cover* c = coverFor(state, book, card.mostW, card.mostH)) {
    cindro3::drawGray(state.panel->buffer(), state.panel->width(), state.panel->height(), state.panel->rowBytes(), *c,
                     art.x + (art.width - c->width) / 2, art.y + (art.height - c->height) / 2, shown.x, shown.right());
    drawPin();
    t.setClipRect(wholeScreen);
    return;
  }
  // No cover picture: its own generated art (gencover.h), the title in bold near the top and the
  // author near the bottom, each on a little white plate so they read over the art.
  std::string author;
  const cindro3::Cover& g = generatedCoverFor(state, book, art.width, art.height, &author);
  cindro3::drawGray(state.panel->buffer(), state.panel->width(), state.panel->height(), state.panel->rowBytes(), g, art.x, art.y,
                   shown.x, shown.right());
  const auto plate = [&](const std::string& text, ui::FontId font, int lines, bool top) {
    if (text.empty()) return;
    ui::TextStyle st = textStyle(font, ui::TextAlign::Center);
    st.maxLines = static_cast<uint8_t>(lines);
    const int16_t m = P(middle ? 10 : 6), w = static_cast<int16_t>(art.width - 2 * m);
    const int16_t th = std::max<int16_t>(static_cast<int16_t>(t.lineHeight(font)),
                                         ui::measureWrappedText(t, text.c_str(), st, static_cast<int16_t>(w - 2 * P(6))).height);
    const ui::Rect box{static_cast<int16_t>(art.x + m),
                       static_cast<int16_t>(top ? art.y + m : art.y + art.height - m - th - 2 * P(4)), w,
                       static_cast<int16_t>(th + 2 * P(4))};
    t.fill(box, ui::Paint::solid(ui::Color::White), static_cast<uint8_t>(P(6)));
    t.text(ui::Rect{static_cast<int16_t>(box.x + P(6)), static_cast<int16_t>(box.y + P(4)), static_cast<int16_t>(box.width - 2 * P(6)), th},
           text.c_str(), st);
  };
  // The middle one's title is big, unless a word of it is too wide for that (it would break in two).
  const std::string title = displayTitle(state, book);
  const int titleW = art.width - 2 * P(10) - 2 * P(6);
  bool big = middle;
  std::istringstream words(title);
  for (std::string word; words >> word;)
    if (t.measureText(ui::FONT_SLOT_TITLE, word.c_str(), textStyle(ui::FONT_SLOT_TITLE)).width > titleW) big = false;
  plate(title, big ? ui::FONT_SLOT_TITLE : kCardTitleSlot, middle ? 3 : 2, true);
  plate(author, ui::FONT_SLOT_SMALL, 1, false);
  drawPin();
  t.setClipRect(wholeScreen);
}

struct MenuItem {
  cindro3::IconId icon;
  const char* label;
  ui::ActionId action;
};

// The home screen's menu, in the middle of the screen: as wide as its longest item, its icons in a column.
// (A tap anywhere in an item's row counts.)
// It sits in the middle of the space from `top` down to the bottom of the screen: as far from what's
// above it as from the screen's edge.
void drawMenu(App::ScreenType& screen, State& state, const MenuItem* items, int count, int top) {
  ui::DisplayTarget& t = *state.target;
  const int bottom = state.panel->height() - cindro3::hiddenRows(state.panel->width(), state.panel->height());
  const int16_t rowH = static_cast<int16_t>(std::min<int>(cindro3::fitText(64, cindro3::textLines().body, 30), (bottom - top) / count));
  const int first = top + (bottom - top - rowH * count) / 2;
  const int16_t iconSize = static_cast<int16_t>(cindro3::textLines().body);  // pixel art: a full line, so its pixels read
  int widest = 0;
  for (int i = 0; i < count; ++i)
    widest = std::max<int>(widest, t.measureText(ui::FONT_SLOT_BODY, items[i].label, textStyle(ui::FONT_SLOT_BODY)).width);
  const int16_t left = static_cast<int16_t>(std::max<int>(screen.body().x, (state.panel->width() - iconSize - P(16) - widest) / 2));
  for (int i = 0; i < count; ++i) {
    const ui::Rect row{screen.body().x, static_cast<int16_t>(first + rowH * i), screen.body().width, rowH};
    screen.frame().hit(row, items[i].action);
    cindro3::drawIcon(t, items[i].icon, left, static_cast<int16_t>(row.y + (rowH - iconSize) / 2), iconSize);
    textIn(t, ui::Rect{static_cast<int16_t>(left + iconSize + P(16)), row.y, static_cast<int16_t>(widest), rowH},
           items[i].label, ui::FONT_SLOT_BODY);
  }
}

void drawBattery(State& state) {
  const int battery = cindro3::batteryPercent();
  if (battery < 0) return;
  ui::DisplayTarget& t = *state.target;
  const int16_t h = static_cast<int16_t>(t.lineHeight(ui::FONT_SLOT_SMALL));
  t.text(ui::Rect{P(20), P(10), static_cast<int16_t>(state.panel->width() - P(40)), h},
         (std::to_string(battery) + "%").c_str(), textStyle(ui::FONT_SLOT_SMALL, ui::TextAlign::Right));
}

// A screen's own button in pixel art (defined with outlineBox() below).
void pixelButton(App::ScreenType& screen, const char* label, ui::ActionId action, int16_t value = 0,
                 ui::State state = ui::StateNormal, ui::LayoutAnchor anchor = ui::LayoutAnchor::Top);

const MenuItem kHomeMenu[] = {
    {cindro3::IconId::Library, "AO3 Library", ActionAo3Library},
    {cindro3::IconId::Recent, "Dashboard", ActionDashboard},
    {cindro3::IconId::Book, "Bookmarks", ActionAllBookmarks},
    {cindro3::IconId::Settings, "Settings", ActionSettings},
    // OPDS Browser goes here once it's built (AvesO3's order: AO3 Library, Dashboard, Browse Files,
    // File Transfer, Settings, OPDS Browser; Bookmarks is the Kindle's own addition). The File
    // Browser is inside the AO3 Library.
    {cindro3::IconId::Exit, "Return to Kindle", ActionExit},
};
constexpr int kHomeMenuCount = static_cast<int>(sizeof(kHomeMenu) / sizeof(kHomeMenu[0]));

void carouselHome(App::ScreenType& screen, State& state) {
  ui::DisplayTarget& t = *state.target;
  drawBattery(state);
  screen.setContentMargin(ui::Insets{P(48), P(20), P(20), P(20)});

  // The covers: about 40% of the screen's height, the outer ones first so the inner ones overlap.
  // (Measured first: loading the covers also reads the books' titles and authors.)
  const int16_t titleH = static_cast<int16_t>(t.lineHeight(ui::FONT_SLOT_TITLE) + P(6));
  const int16_t subH = static_cast<int16_t>(t.lineHeight(ui::FONT_SLOT_SMALL) + P(14));
  const CarouselLayout layout = carouselLayout(state, static_cast<int16_t>(P(48) + titleH + subH + P(8)),
                                               static_cast<int16_t>(state.panel->height() * 40 / 100));

  // The middle book's title and author (or how to add books).
  const bool empty = state.carousel.empty();
  const std::string& middle = empty ? std::string() : state.carousel[static_cast<size_t>(state.carouselAt)];
  const cindro3::BookProgress progress = empty ? cindro3::BookProgress() : progressOf(state, middle);
  const ui::Rect titleRow = screen.takeTop(titleH);
  const bool hidden = state.settings.hideHomeBooks;
  textIn(t, titleRow, hidden ? "Books Hidden" : empty ? "No Books Yet" : displayTitle(state, middle), ui::FONT_SLOT_TITLE,
         ui::TextAlign::Center);
  const ui::Rect subRow = screen.takeTop(subH);
  std::string sub = hidden ? "Your books are in the AO3 Library."
                    : empty ? "Copy .epub books to the Kindle's documents folder." : progress.author;
  if (!empty && progress.permille > 0) sub += (sub.empty() ? "" : "  \xC2\xB7  ") + percentText(progress.permille) + " read";
  textIn(t, subRow, sub, ui::FONT_SLOT_SMALL, ui::TextAlign::Center);

  for (int ring : {2, 1, 0}) {
    for (int side : {-1, 1}) {
      const int offset = ring * side;
      if (ring == 0 && side == 1) continue;
      const CarouselCard& card = layout.card[offset + 2];
      if (card.book.empty()) continue;
      drawCover(state, card, offset);
      // Accept a long press too (tap opens/centres; long press pins) — route() drops a long press
      // on a tap-only hit, which is why pinning did nothing before.
      screen.frame().hit(carouselShown(state, card.slot, offset), ActionCarousel, static_cast<int16_t>(offset),
                         ui::InputDefault | ui::InputLongPress);
    }
  }
  if (empty) {  // an empty card in the middle that opens the Library
    t.fill(layout.card[2].slot, ui::Paint::dither(ui::Color::LightGray), static_cast<uint8_t>(P(5)));
    screen.frame().hit(layout.card[2].slot, ActionLibrary);
  }
  drawMenu(screen, state, kHomeMenu, kHomeMenuCount, layout.bottom);
}

void listHome(App::ScreenType& screen, State& state) {
  headerAndMargins(screen, "CindrO3");
  if (!state.carousel.empty()) {
    const std::string& book = state.carousel[0];
    drawLine(screen, "Continue Reading", ui::FONT_SLOT_SMALL);
    pixelButton(screen, displayTitle(state, book).c_str(), ActionCarousel, 0);
  }
  drawMenu(screen, state, kHomeMenu, kHomeMenuCount, screen.body().y);
}

void homeScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  if (state.settings.homeTheme == "list") listHome(screen, state);
  else carouselHome(screen, state);
}

void openingScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  headerAndMargins(screen, "Opening");
  screen.spacer(P(40));
  drawLine(screen, displayTitle(state, state.pendingOpen).c_str(), ui::FONT_SLOT_TITLE);
  drawLine(screen, "Getting the pages ready\xE2\x80\xA6", ui::FONT_SLOT_SMALL);
}

void drawDeleteConfirm(App::ScreenType& screen, State& state);

// A list of books and folders (Library and Recent books), paged by swipes.
void listScreen(App::ScreenType& screen, State& state, const char* title, const std::vector<cindro3::LibraryEntry>& items,
                const std::string& where) {
  ui::DisplayTarget& t = *state.target;
  headerAndMargins(screen, title);
  pixelButton(screen, "Back", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  const ui::Rect noteRow = screen.takeTop(static_cast<int16_t>(t.lineHeight(ui::FONT_SLOT_SMALL) + P(8)));
  const int perPage = rowsPerPage(screen.body().height);
  const int total = static_cast<int>(items.size());
  state.listPages = std::max(1, (total + perPage - 1) / perPage);
  state.listPage = std::max(0, std::min(state.listPage, state.listPages - 1));
  std::string note = !state.listNote.empty() ? state.listNote
                     : total == 0            ? "Nothing here yet."
                                             : where;
  if (state.listNote.empty() && state.listPages > 1) {
    note += (note.empty() ? "" : "  \xC2\xB7  ") + std::string("page ") + std::to_string(state.listPage + 1) + " of " +
            std::to_string(state.listPages);
  }
  t.text(noteRow, note.c_str(), textStyle(ui::FONT_SLOT_SMALL));

  const int16_t rowH = listRowHeight();
  const int16_t iconSize = static_cast<int16_t>(cindro3::textLines().body);  // pixel art: a full line, so its pixels read
  const int16_t labelW = P(150);
  const int16_t rule = cindro3::screenScale().line(1);
  for (int i = state.listPage * perPage; i < total && i < (state.listPage + 1) * perPage; ++i) {
    const cindro3::LibraryEntry& item = items[static_cast<size_t>(i)];
    const ui::Rect row = screen.takeTop(rowH);
    if (!state.confirmOpen)  // tap opens; long press on a book offers to delete it
      screen.frame().hit(row, ActionPickEntry, static_cast<int16_t>(i), ui::InputDefault | ui::InputLongPress);
    cindro3::drawIcon(t, item.folder ? cindro3::IconId::Folder : cindro3::IconId::Book, row.x,
                     static_cast<int16_t>(row.y + (rowH - iconSize) / 2), iconSize);
    const int16_t textX = static_cast<int16_t>(row.x + iconSize + P(14));
    std::string label;
    std::string name = item.name;
    if (!item.folder) {
      const cindro3::BookProgress p = progressOf(state, item.path);
      if (!p.title.empty()) name = p.title;
      if (p.permille > 0) label = percentText(p.permille);
    }
    textIn(t, ui::Rect{textX, row.y, static_cast<int16_t>(row.x + row.width - textX - labelW), rowH}, name,
           ui::FONT_SLOT_BODY);
    if (!label.empty()) {
      textIn(t, ui::Rect{static_cast<int16_t>(row.x + row.width - labelW), row.y, labelW, rowH}, label,
             ui::FONT_SLOT_SMALL, ui::TextAlign::Right);
    }
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule},
           ui::Paint::solid(ui::Color::Black));
  }
  if (state.confirmOpen) drawDeleteConfirm(screen, state);
}

std::string folderLabel(const State& state) {
  const std::string& path = state.folder.path();
  if (path.size() <= state.booksRoot.size()) return "Documents";
  std::string rest = path.substr(state.booksRoot.size() + 1);
  for (size_t i = 0; (i = rest.find('/', i)) != std::string::npos; i += 3) rest.replace(i, 1, " / ");
  return "Documents / " + rest;
}

void libraryScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  listScreen(screen, state, "File Browser", state.folder.entries(), folderLabel(state));
}

// A modal "delete this bookmark?" card over a bookmark list (shown on a long press). While it's up,
// the list behind it has no hit targets, so only Yes/No respond.
void outlineBox(ui::DrawTarget& t, ui::Rect r, bool on, int16_t line, int radius);

void drawDeleteConfirm(App::ScreenType& screen, State& state) {
  ui::DisplayTarget& t = *state.target;
  const int16_t W = static_cast<int16_t>(state.panel->width()), H = static_cast<int16_t>(state.panel->height());
  t.fill(ui::Rect{0, 0, W, H}, ui::Paint::dither(ui::Color::LightGray));  // dim the list behind
  const bool book = state.confirmKind == kConfirmBook;
  const char* question = book ? "Delete this book for good? The file, its bookmarks, its reading place and "
                                "everything CindrO3 remembers about it will be erased."
                              : "Are you sure you'd like to delete this bookmark?";
  const int16_t cardW = std::min<int16_t>(static_cast<int16_t>(W - P(80)), P(820));
  const int16_t cardH = book ? P(520) : P(380);
  const ui::Rect card{static_cast<int16_t>((W - cardW) / 2), static_cast<int16_t>((H - cardH) / 2), cardW, cardH};
  const int16_t border = cindro3::screenScale().line(3);
  outlineBox(t, card, false, border, P(14));  // the card, in pixel art like every other box
  const ui::Rect inner{static_cast<int16_t>(card.x + border), static_cast<int16_t>(card.y + border),
                       static_cast<int16_t>(card.width - 2 * border), static_cast<int16_t>(card.height - 2 * border)};
  ui::TextStyle q = textStyle(ui::FONT_SLOT_BODY, ui::TextAlign::Center);
  q.maxLines = book ? 6 : 3;
  t.text(ui::Rect{static_cast<int16_t>(inner.x + P(24)), static_cast<int16_t>(inner.y + P(30)),
                  static_cast<int16_t>(inner.width - 2 * P(24)), static_cast<int16_t>(inner.height - P(170))},
         question, q);
  const int16_t gap = P(24), btnH = P(96);
  const int16_t btnW = static_cast<int16_t>((inner.width - 3 * gap) / 2);
  const int16_t by = static_cast<int16_t>(card.y + card.height - btnH - P(28));
  auto button = [&](int16_t x, const char* label, ui::ActionId action) {
    const ui::Rect r{x, by, btnW, btnH};
    outlineBox(t, r, false, 0, P(10));
    textIn(t, r, label, ui::FONT_SLOT_BODY, ui::TextAlign::Center);
    screen.frame().hit(r, action);
  };
  button(static_cast<int16_t>(inner.x + gap), "No", ActionConfirmNo);
  button(static_cast<int16_t>(inner.x + 2 * gap + btnW), "Yes", ActionConfirmYes);
}

// The bookmarks for the open book: tap one to jump there, long-press to delete. Paged by swipes.
void bookmarksScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  headerAndMargins(screen, "Bookmarks");
  // Always there (also closes the delete dialog), so the list can never trap you.
  pixelButton(screen, "Back to the Story", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  const int total = static_cast<int>(state.bookmarks.size());
  drawLine(screen,
           total == 0 ? "No bookmarks yet. In a book, open the reader menu's More tab and tap Bookmark This Page."
                      : "Tap to jump there, long-press to delete.",
           ui::FONT_SLOT_SMALL);
  const int16_t rowH = bookmarkRowHeight();
  const int16_t iconSize = static_cast<int16_t>(cindro3::textLines().body);  // pixel art: a full line, so its pixels read
  const int16_t labelW = P(150);
  const int16_t rule = cindro3::screenScale().line(1);
  const int perPage = std::max(1, screen.body().height / rowH);
  state.listPages = std::max(1, (total + perPage - 1) / perPage);
  state.listPage = std::max(0, std::min(state.listPage, state.listPages - 1));
  for (int i = state.listPage * perPage; i < total && i < (state.listPage + 1) * perPage; ++i) {
    const cindro3::Bookmark& b = state.bookmarks[static_cast<size_t>(i)];
    const ui::Rect row = screen.takeTop(rowH);  // (two lines: the chapter, then the page's first words)
    if (!state.confirmOpen)
      screen.frame().hit(row, ActionPickBookmark, static_cast<int16_t>(i), ui::InputDefault | ui::InputLongPress);
    cindro3::drawIcon(t, cindro3::IconId::Book, row.x, static_cast<int16_t>(row.y + (rowH - iconSize) / 2), iconSize);
    const int16_t textX = static_cast<int16_t>(row.x + iconSize + P(14));
    drawBookmarkLines(t, ui::Rect{textX, row.y, static_cast<int16_t>(row.x + row.width - textX - labelW), rowH},
                      bookmarkChapter(b), b);
    textIn(t, ui::Rect{static_cast<int16_t>(row.x + row.width - labelW), row.y, labelW, rowH},
           percentText(b.permille), ui::FONT_SLOT_SMALL, ui::TextAlign::Right);
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule},
           ui::Paint::solid(ui::Color::Black));
  }
  if (state.confirmOpen) drawDeleteConfirm(screen, state);
}

// --- The AO3 Library (port of AvesO3's Ao3LibraryActivity, resized for the Kindle) -------------

void go(State& state, Page page);

// The outline's pixel-art block: about the size of a pixel in the menus' icons (3 screen pixels on a
// 300 dpi Kindle, 2 on a 167 dpi one), so buttons and icons read as one set.
int pixelBlock() { return std::max<int>(2, P(2.4)); }

// A stepped shape: `steps` rows of blocks cut in at each corner (`insets`, in blocks, from the top
// row down), the classic pixel-art rounded corner; filled in `c`.
void steppedFill(ui::DrawTarget& t, int x, int y, int w, int h, int p, const int* insets, int steps, ui::Color c) {
  const auto band = [&](int by, int bh, int in) {
    if (bh > 0 && w - 2 * in > 0)
      t.fill(ui::Rect{static_cast<int16_t>(x + in), static_cast<int16_t>(by), static_cast<int16_t>(w - 2 * in),
                      static_cast<int16_t>(bh)},
             ui::Paint::solid(c));
  };
  for (int k = 0; k < steps; ++k) {
    band(y + k * p, p, insets[k] * p);                  // top corners
    band(y + h - (k + 1) * p, p, insets[k] * p);        // bottom corners
  }
  band(y + steps * p, h - 2 * steps * p, 0);            // the straight middle
}

// An outlined box in pixel art (keys, tick boxes, pills, buttons, fields); solid black when `on`.
// The outline is one block thick (`line` or the pixel block, whichever is bigger), and the corners
// step in by blocks instead of curving: one step for small radii, two for bigger ones.
void outlineBox(ui::DrawTarget& t, ui::Rect r, bool on, int16_t line, int radius) {
  const int p = std::max<int>(line, pixelBlock());
  int steps = radius <= 0 ? 0 : radius <= p ? 1 : 2;
  while (steps > 0 && (2 * steps + 2) * p > std::min<int>(r.width, r.height)) --steps;  // too small for them
  static const int kInsets[2][2] = {{1, 0}, {2, 1}};
  const int* outer = steps ? kInsets[steps - 1] : nullptr;
  steppedFill(t, r.x, r.y, r.width, r.height, p, outer, steps, ui::Color::Black);
  if (on) return;
  // The inside: one block in, its corners stepped one less, so the outline's steps touch corner to
  // corner like hand-placed pixels.
  steppedFill(t, r.x + p, r.y + p, r.width - 2 * p, r.height - 2 * p, p, steps > 1 ? outer + 1 : nullptr, steps - 1 > 0 ? steps - 1 : 0,
              ui::Color::White);
}

// A button drawn and hit anywhere (the screen's own buttons are full width), in Lyra's style.
void boxButton(App::ScreenType& screen, ui::DisplayTarget& t, ui::Rect r, const char* label, ui::ActionId action,
               int16_t value = 0, bool on = false, ui::FontId font = ui::FONT_SLOT_BODY) {
  outlineBox(t, r, on, cindro3::screenScale().line(1.5), P(6));
  ui::TextStyle st = textStyle(font, ui::TextAlign::Center);
  st.color = on ? ui::Color::White : ui::Color::Black;
  st.font = fontThatFits(t, label, r.width - 2 * P(8), font, r.height);
  const int16_t h = static_cast<int16_t>(t.lineHeight(st.font));
  t.text(ui::Rect{r.x, static_cast<int16_t>(r.y + (r.height - h) / 2), r.width, h}, label, st);
  screen.frame().hit(r, action, value);
}

// The screens' own buttons (Back, Apply, Done, ...) in pixel art: the same band FreeInkUI's
// pixelButton(screen, ) takes, with outlineBox()'s stepped outline; FreeInkUI still draws the label and
// the grey "pressed" fill, kept inside the outline so its square corners never show.
void pixelButtonIn(App::ScreenType& screen, ui::Rect r, const char* label, ui::ActionId action, int16_t value = 0,
                   ui::State state = ui::StateNormal);

void pixelButton(App::ScreenType& screen, const char* label, ui::ActionId action, int16_t value, ui::State state,
                 ui::LayoutAnchor anchor) {
  const ui::ThemeTokens& theme = screen.theme();
  pixelButtonIn(screen, screen.take(anchor, theme.rowHeight, theme.spaceSm), label, action, value, state);
}

// A pixel-art button in a given rectangle (two side by side share one band, say).
void pixelButtonIn(App::ScreenType& screen, ui::Rect r, const char* label, ui::ActionId action, int16_t value,
                   ui::State state) {
  const ui::ThemeTokens& theme = screen.theme();
  outlineBox(screen.frame().target(), r, false, 0, P(6));
  ui::ButtonProps props;
  props.label = label;
  props.action = action;
  props.value = value;
  props.state = state;
  props.styles = theme.button;
  for (ui::BoxStyle* st : {&props.styles.normal, &props.styles.selected, &props.styles.active, &props.styles.focused}) {
    st->borderWidth = 0;
    st->radius = 0;
  }
  const int16_t in = static_cast<int16_t>(2 * pixelBlock());
  props.highlightInsets = ui::Insets{in, in, in, in};
  screen.button(props, r);
}

// Reserves a band at the bottom of the screen (under what's already there) and returns it.
ui::Rect takeBottom(App::ScreenType& screen, int16_t height) {
  const ui::Rect body = screen.body();
  screen.spacer(height, ui::LayoutAnchor::Bottom);
  return ui::Rect{body.x, static_cast<int16_t>(body.y + body.height - height), body.width, height};
}

// AvesO3's heart (BookActionActivity's 9 x 8 glyph), scaled: an outline when off, solid when on.
void drawHeart(ui::DisplayTarget& t, int x, int y, bool filled, int scale) {
  static const uint16_t solid[8] = {0b011001100, 0b111111110, 0b111111110, 0b111111110,
                                    0b011111100, 0b001111000, 0b000110000, 0b000010000};
  static const uint16_t outline[8] = {0b011001100, 0b100110010, 0b100000010, 0b100000010,
                                      0b010000100, 0b001001000, 0b000110000, 0b000010000};
  const uint16_t* rows = filled ? solid : outline;
  for (int py = 0; py < 8; ++py)
    for (int px = 0; px < 9; ++px)
      if (rows[py] & (1u << (8 - px)))
        t.fill(ui::Rect{static_cast<int16_t>(x + px * scale), static_cast<int16_t>(y + py * scale),
                        static_cast<int16_t>(scale), static_cast<int16_t>(scale)},
               ui::Paint::solid(ui::Color::Black));
}

// A thick line straight into the 1-bit panel buffer (for ticks and crosses).
void thickLine(cindro3::Panel& panel, int x0, int y0, int x1, int y1, int thick, bool white) {
  uint8_t* buf = panel.buffer();
  const int W = panel.width(), H = panel.height(), rb = panel.rowBytes();
  const int steps = std::max(std::abs(x1 - x0), std::abs(y1 - y0)), r = thick / 2;
  for (int i = 0; i <= steps; ++i) {
    const int cx = x0 + (steps ? (x1 - x0) * i / steps : 0), cy = y0 + (steps ? (y1 - y0) * i / steps : 0);
    for (int y = cy - r; y <= cy - r + thick - 1; ++y)
      for (int x = cx - r; x <= cx - r + thick - 1; ++x) {
        if (x < 0 || y < 0 || x >= W || y >= H) continue;
        uint8_t& byte = buf[static_cast<size_t>(y) * rb + x / 8];
        const uint8_t bit = static_cast<uint8_t>(0x80 >> (x % 8));
        byte = white ? static_cast<uint8_t>(byte | bit) : static_cast<uint8_t>(byte & ~bit);
      }
  }
}

// A tick box (AvesO3's drawTickBox): a square, ticked when on.
void tickBox(State& state, int x, int y, int s, bool on) {
  outlineBox(*state.target, ui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(s),
                                     static_cast<int16_t>(s)},
             false, cindro3::screenScale().line(2), P(4));
  if (!on) return;
  const int m = s / 4, th = std::max(3, s / 8);
  thickLine(*state.panel, x + m, y + s / 2, x + s * 2 / 5, y + s - m, th, false);
  thickLine(*state.panel, x + s * 2 / 5, y + s - m, x + s - m, y + m, th, false);
}

// AvesO3's AO3 square: rating (top left), your status (top right), warnings (bottom left),
// complete / in progress (bottom right). Shades as on AvesO3: G white, T light, M dark, E black.
void drawAo3Square(State& state, int x, int y, int s, const cindro3::Ao3Entry& e) {
  ui::DisplayTarget& t = *state.target;
  const int h = s / 2, line = std::max<int>(1, cindro3::screenScale().line(2));
  const auto quad = [&](int qx, int qy, ui::Color bg, const char* text) {
    const ui::Rect r{static_cast<int16_t>(qx), static_cast<int16_t>(qy), static_cast<int16_t>(h), static_cast<int16_t>(h)};
    if (bg == ui::Color::LightGray || bg == ui::Color::DarkGray) t.fill(r, ui::Paint::dither(bg));
    else if (bg == ui::Color::Black) t.fill(r, ui::Paint::solid(ui::Color::Black));
    if (text && *text) {
      ui::TextStyle st = textStyle(kSquareSlot, ui::TextAlign::Center);
      st.color = (bg == ui::Color::Black || bg == ui::Color::DarkGray) ? ui::Color::White : ui::Color::Black;
      const int16_t th = static_cast<int16_t>(t.lineHeight(kSquareSlot));
      t.text(ui::Rect{r.x, static_cast<int16_t>(r.y + (h - th) / 2), r.width, th}, text, st);
    }
  };
  const char rating = e.fic.rating;
  const ui::Color ratingBg = rating == 'T' ? ui::Color::LightGray : rating == 'M' ? ui::Color::DarkGray
                           : rating == 'E' ? ui::Color::Black : ui::Color::White;
  const char ratingText[2] = {rating == 0 ? '-' : rating, 0};
  quad(x, y, ratingBg, ratingText);
  // Your status: reading (R), finished (F), waiting / new chapter (a triangle; new: and a dot).
  const int st = e.status;
  quad(x + h, y, st == cindro3::kReading ? ui::Color::LightGray : st == cindro3::kFinished ? ui::Color::Black : ui::Color::White,
       st == cindro3::kReading ? "R" : st == cindro3::kFinished ? "F" : (st >= cindro3::kWaiting) ? "" : "-");
  if (st == cindro3::kForLater) {  // its place in the For Later queue, as AvesO3's
    const int at = state.ao3.laterPosition(e.fic.path);
    if (at > 0) {
      ui::TextStyle num = textStyle(kSquareSlot, ui::TextAlign::Center);
      const int16_t th = static_cast<int16_t>(t.lineHeight(kSquareSlot));
      t.text(ui::Rect{static_cast<int16_t>(x + h), static_cast<int16_t>(y + (h - th) / 2), static_cast<int16_t>(h), th},
             std::to_string(at).c_str(), num);
    }
  }
  if (st == cindro3::kWaiting || st == cindro3::kNewChapter) {
    const int tw = h / 2, tx = x + h + (h - tw) / 2, ty = y + h / 4;
    for (int row = 0; row < tw; ++row) {
      const int half = row / 2;
      t.fill(ui::Rect{static_cast<int16_t>(tx + tw / 2 - half), static_cast<int16_t>(ty + row), static_cast<int16_t>(2 * half + 1), 1},
             ui::Paint::solid(ui::Color::Black));
    }
    if (st == cindro3::kNewChapter) {
      const int d = std::max(4, h / 5);
      t.fill(ui::Rect{static_cast<int16_t>(x + 2 * h - d - 2), static_cast<int16_t>(y + 2), static_cast<int16_t>(d), static_cast<int16_t>(d)},
             ui::Paint::solid(ui::Color::Black), static_cast<uint8_t>(d / 2));
    }
  }
  quad(x, y + h, e.fic.warning == '!' ? ui::Color::Black : e.fic.warning == 'B' ? ui::Color::DarkGray : ui::Color::White,
       e.fic.warning == '!' ? "!" : e.fic.warning == 'B' ? "!?" : "-");
  // Complete: a tick on light grey. In progress: a white cross on black.
  const int bx = x + h, by = y + h, m = h / 4, th = std::max(3, h / 8);
  if (e.fic.complete) {
    t.fill(ui::Rect{static_cast<int16_t>(bx), static_cast<int16_t>(by), static_cast<int16_t>(h), static_cast<int16_t>(h)},
           ui::Paint::dither(ui::Color::LightGray));
    thickLine(*state.panel, bx + m, by + h / 2, bx + h * 2 / 5, by + h - m, th, false);
    thickLine(*state.panel, bx + h * 2 / 5, by + h - m, bx + h - m, by + m, th, false);
  } else {
    t.fill(ui::Rect{static_cast<int16_t>(bx), static_cast<int16_t>(by), static_cast<int16_t>(h), static_cast<int16_t>(h)},
           ui::Paint::solid(ui::Color::Black));
    thickLine(*state.panel, bx + m, by + m, bx + h - m, by + h - m, th, true);
    thickLine(*state.panel, bx + m, by + h - m, bx + h - m, by + m, th, true);
  }
  // The outline and the cross between the quarters.
  const int16_t S = static_cast<int16_t>(2 * h);
  t.fill(ui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y), S, static_cast<int16_t>(line)}, ui::Paint::solid(ui::Color::Black));
  t.fill(ui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y + S - line), S, static_cast<int16_t>(line)}, ui::Paint::solid(ui::Color::Black));
  t.fill(ui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(line), S}, ui::Paint::solid(ui::Color::Black));
  t.fill(ui::Rect{static_cast<int16_t>(x + S - line), static_cast<int16_t>(y), static_cast<int16_t>(line), S}, ui::Paint::solid(ui::Color::Black));
  t.fill(ui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y + h - line / 2), S, static_cast<int16_t>(line)}, ui::Paint::solid(ui::Color::Black));
  t.fill(ui::Rect{static_cast<int16_t>(x + h - line / 2), static_cast<int16_t>(y), static_cast<int16_t>(line), S}, ui::Paint::solid(ui::Color::Black));
}

std::string withCommas(long n) {
  std::string d = std::to_string(n), out;
  for (size_t i = 0; i < d.size(); ++i) {
    if (i && (d.size() - i) % 3 == 0) out += ',';
    out += d[i];
  }
  return out;
}

// "Chapters: 5/?   Words: 23,456   Updated: 2024-05-01", as AvesO3's.
std::string ao3MetaLine(const cindro3::Ao3Fic& b, bool label = true) {
  const int total = b.chaptersTotal > 0 ? b.chaptersTotal : (b.complete && b.chapters > 0 ? b.chapters : 0);
  std::string s = "Chapters: " + std::to_string(b.chapters) + "/" + (total > 0 ? std::to_string(total) : "?") +
                  "   Words: " + withCommas(b.words);
  if (!b.updated.empty()) s += (label ? "   Updated: " : "   ") + b.updated;
  else if (!b.published.empty()) s += (label ? "   Published: " : "   ") + b.published;
  return s;
}

// One AO3 Library entry, as AvesO3's: the square beside the title and "author • 2 of Series";
// then the fandom (a dark pill) and the first tags (outlined pills); up to three lines of summary;
// and the chapters, words and date. Each card is as tall as what it shows, and a page holds as
// many as fit.
std::string ao3SummaryText(const cindro3::Ao3Fic& b) {
  std::string s = b.summary;
  for (char& c : s)
    if (c == '\n' || c == '\r' || c == '\t') c = ' ';
  return s;
}

ui::TextStyle ao3SummaryStyle() {
  ui::TextStyle st = textStyle(ui::FONT_SLOT_SMALL);
  st.maxLines = 3;
  return st;
}

int16_t ao3SummaryHeight(State& state, const cindro3::Ao3Fic& b, int16_t width) {
  if (b.summary.empty()) return 0;
  return ui::measureWrappedText(*state.target, ao3SummaryText(b).c_str(), ao3SummaryStyle(), width).height;
}

// The card's measurements, kept tight so more fics fit (a design choice, 2026-11-25): just enough room
// that nothing touches. The AO3 square is only as big as its letters need (each quarter about
// three quarters of a small line); the title row is the square or the title + author, whichever is
// taller.
// The title (bold, the description's size) and author lines; the square is exactly as tall as both
// (a design choice, 2026-11-25), its quarters one small line each.
int ao3CardTitleLine() { return cindro3::textLines().small; }
int ao3TitleRowHeight() { return ao3CardTitleLine() + cindro3::textLines().small; }
int ao3SquareSize() { return ao3TitleRowHeight(); }
int ao3PillHeight() { return cindro3::textLines().small + P(2); }
constexpr int kCardTop = 4, kCardRowGap = 4, kCardPillGap = 4, kCardSummaryGap = 2, kCardBottom = 6;  // design px

// A card's last line: a fic's chapters, words and date, or another book's chapters, words and kind of
// file. The date goes without its "Updated:" when that's what makes it fit; big text on a small Kindle
// can still need a second line.
std::string ao3CardLastLine(State& state, const cindro3::Ao3Entry& e, int16_t width) {
  const cindro3::Ao3Fic& b = e.fic;
  if (e.kind == cindro3::Ao3Entry::Fic) {
    const std::string full = ao3MetaLine(b);
    const int needs = state.target->measureText(ui::FONT_SLOT_SMALL, full.c_str(), textStyle(ui::FONT_SLOT_SMALL)).width;
    return needs <= width ? full : ao3MetaLine(b, false);
  }
  const std::string format = cindro3::Ao3Library::bookFormat(b.path);
  if (e.kind == cindro3::Ao3Entry::Failed) return format + "  \xC2\xB7  " + e.failure;  // "DRM-protected", "can't be opened (...)"
  std::string s;
  if (b.chapters > 0 || b.words > 0)
    s = "Chapters: " + std::to_string(b.chapters) + "   Words: " + withCommas(b.words) + "   ";
  return s + (format == "TXT" ? std::string("TXT") : format + " (not AO3)");
}

ui::TextStyle ao3LastLineStyle() {
  ui::TextStyle st = textStyle(ui::FONT_SLOT_SMALL);
  st.maxLines = 2;
  return st;
}

int16_t ao3CardHeight(State& state, const cindro3::Ao3Entry& e, int16_t width) {
  // Measuring the summary's wrap is the slow part, so heights are remembered (per font and width).
  const std::string key = state.settings.uiFont + "@" + std::to_string(width) + "/" + std::to_string(state.settings.uiTextSize);
  if (key != state.ao3CardKey) {
    state.ao3CardHeights.clear();
    state.ao3CardKey = key;
  }
  const auto it = state.ao3CardHeights.find(e.fic.path);
  if (it != state.ao3CardHeights.end()) return it->second;
  int h = P(kCardTop) + ao3TitleRowHeight() + P(kCardRowGap);  // the square, title and author
  if (!e.fic.fandom().empty() || !e.fic.tags.empty()) h += ao3PillHeight() + P(kCardPillGap);  // the pills
  const int16_t sum = ao3SummaryHeight(state, e.fic, width);
  if (sum > 0) h += sum + P(kCardSummaryGap);
  h += ui::measureWrappedText(*state.target, ao3CardLastLine(state, e, width).c_str(), ao3LastLineStyle(), width).height +
       P(kCardBottom);  // chapters, words, date
  return state.ao3CardHeights[e.fic.path] = static_cast<int16_t>(h);
}

// The part of `r` that shows between `top` and `bottom` (height 0: none of it).
ui::Rect visiblePart(ui::Rect r, int top, int bottom) {
  const int y0 = std::max<int>(r.y, top), y1 = std::min<int>(r.y + r.height, bottom);
  return ui::Rect{r.x, static_cast<int16_t>(y0), r.width, static_cast<int16_t>(std::max(0, y1 - y0))};
}

// `screen` (when given) gets a tap target per pill: value row * 8 + pill (0 the fandom, 1-4 tags), as far
// as the pill shows in `window` (a scrolled card can be cut off).
void drawAo3Card(State& state, ui::Rect card, const cindro3::Ao3Entry& e, App::ScreenType* screen = nullptr, int row = 0,
                 ui::Rect window = {}) {
  ui::DisplayTarget& t = *state.target;
  const cindro3::TextLines& l = cindro3::textLines();
  const cindro3::Ao3Fic& b = e.fic;
  int16_t y = static_cast<int16_t>(card.y + P(kCardTop));
  const int sq = ao3SquareSize();
  const bool fic = e.kind == cindro3::Ao3Entry::Fic;
  if (fic) {
    drawAo3Square(state, card.x, y, sq, e);
  } else if (const cindro3::Cover* c = e.kind == cindro3::Ao3Entry::Other
                                          ? coverFor(state, b.path, static_cast<int16_t>(sq), static_cast<int16_t>(sq))
                                          : nullptr) {
    // Not an AO3 fic, but it has a cover: the cover where the square would be.
    cindro3::drawGray(state.panel->buffer(), state.panel->width(), state.panel->height(), state.panel->rowBytes(), *c,
                     card.x + (sq - c->width) / 2, y + (sq - c->height) / 2);
  } else {  // not an AO3 fic, no cover: its file type where the square would be
    const ui::Rect badge{card.x, y, static_cast<int16_t>(sq), static_cast<int16_t>(sq)};
    outlineBox(t, badge, false, cindro3::screenScale().line(2), P(6));
    textIn(t, badge, cindro3::Ao3Library::bookFormat(b.path), kSquareSlot, ui::TextAlign::Center);
  }
  const int16_t tx = static_cast<int16_t>(card.x + sq + P(12)), tw = static_cast<int16_t>(card.x + card.width - tx);
  // The title in bold at the description's size (a design choice, 2026-11-25: more room for fics).
  t.text(ui::Rect{tx, y, tw, static_cast<int16_t>(ao3CardTitleLine())}, b.title.empty() ? "(untitled)" : b.title.c_str(),
         textStyle(kCardTitleSlot));
  std::string by = b.author;
  if (!b.series.empty())
    by += (b.seriesPart > 0 ? "  \xE2\x80\xA2  " + std::to_string(b.seriesPart) + " of " : "  \xE2\x80\xA2  ") + b.series;
  t.text(ui::Rect{tx, static_cast<int16_t>(y + ao3CardTitleLine()), tw, l.small}, by.c_str(), textStyle(ui::FONT_SLOT_SMALL));
  y = static_cast<int16_t>(y + ao3TitleRowHeight() + P(kCardRowGap));

  // Pills: the fandom, then tags, as many as fit on one line.
  const int16_t ph = static_cast<int16_t>(ao3PillHeight()), pad = P(8), gap = P(6);
  int16_t px = card.x;
  int pillNo = 0;
  const auto pill = [&](const std::string& text, bool dark) {
    ui::TextStyle st = textStyle(ui::FONT_SLOT_SMALL, ui::TextAlign::Center);
    st.color = dark ? ui::Color::White : ui::Color::Black;
    int w = t.measureText(ui::FONT_SLOT_SMALL, text.c_str(), st).width + 2 * pad;
    const int room = card.x + card.width - px;
    if (w > room) {
      if (px != card.x) return false;  // a long first pill is shortened; later ones wait
      w = room;
    }
    outlineBox(t, ui::Rect{px, y, static_cast<int16_t>(w), ph}, dark, cindro3::screenScale().line(1.5), ph / 2);
    t.text(ui::Rect{static_cast<int16_t>(px + pad), static_cast<int16_t>(y + (ph - l.small) / 2),
                    static_cast<int16_t>(w - 2 * pad), l.small},
           text.c_str(), st);
    if (screen) {
      const ui::Rect shown = visiblePart(ui::Rect{px, y, static_cast<int16_t>(w), ph}, window.y, window.y + window.height);
      if (shown.height > 0) screen->frame().hit(shown, ActionAo3Pill, static_cast<int16_t>(row * 8 + pillNo));
    }
    px = static_cast<int16_t>(px + w + gap);
    return true;
  };
  if (!b.fandom().empty() || !b.tags.empty()) {
    if (!b.fandom().empty()) pill(b.fandom(), true);
    for (size_t i = 0; i < b.tags.size() && i < 4; ++i) {
      pillNo = static_cast<int>(i) + 1;
      if (!pill(b.tags[i], false)) break;
    }
    y = static_cast<int16_t>(y + ph + P(kCardPillGap));
  }
  const int16_t sumH = ao3SummaryHeight(state, b, card.width);
  if (sumH > 0) {
    t.text(ui::Rect{card.x, y, card.width, sumH}, ao3SummaryText(b).c_str(), ao3SummaryStyle());
    y = static_cast<int16_t>(y + sumH + P(kCardSummaryGap));
  }
  const std::string last = ao3CardLastLine(state, e, card.width);
  t.text(ui::Rect{card.x, y, card.width, ui::measureWrappedText(t, last.c_str(), ao3LastLineStyle(), card.width).height},
         last.c_str(), ao3LastLineStyle());
  const int16_t rule = cindro3::screenScale().line(1);
  t.fill(ui::Rect{card.x, static_cast<int16_t>(card.y + card.height - rule), card.width, rule}, ui::Paint::solid(ui::Color::Black));
}

// A small downward triangle (AvesO3's ▼, drawn: fonts may not have the glyph).
void downTriangle(ui::DisplayTarget& t, int x, int y, int w, ui::Color color) {
  for (int row = 0; row <= w / 2; ++row)
    t.fill(ui::Rect{static_cast<int16_t>(x + row), static_cast<int16_t>(y + row), static_cast<int16_t>(std::max(1, w - 2 * row)), 1},
           ui::Paint::solid(color));
}

// A compact button with a label and a ▼ at its right end (Sort drop-down, Sort & Filter).
void dropButton(App::ScreenType& screen, ui::DisplayTarget& t, ui::Rect r, const char* label, ui::ActionId action, bool on) {
  const int16_t small = static_cast<int16_t>(t.lineHeight(ui::FONT_SLOT_SMALL));
  const int tw = P(14), tx = r.x + r.width - P(14) - tw, ty = r.y + (r.height - tw / 2) / 2;
  boxButton(screen, t, r, "", action, 0, on);
  ui::TextStyle st = textStyle(ui::FONT_SLOT_SMALL, ui::TextAlign::Center);
  st.color = on ? ui::Color::White : ui::Color::Black;
  const int16_t room = static_cast<int16_t>(tx - r.x - P(14));
  // "Sort: Longest First" is just "Longest First" where there isn't room for both.
  const char* value = std::strstr(label, ": ");
  if (value && t.measureText(ui::FONT_SLOT_SMALL, label, st).width > room) label = value + 2;
  t.text(ui::Rect{static_cast<int16_t>(r.x + P(8)), static_cast<int16_t>(r.y + (r.height - small) / 2), room, small}, label, st);
  downTriangle(t, tx, ty, tw, on ? ui::Color::White : ui::Color::Black);
}


// How many books the AO3 Library lists (books that can't be opened aren't listed).
size_t ao3Listed(const State& state) {
  return static_cast<size_t>(std::count_if(state.ao3.entries.begin(), state.ao3.entries.end(),
                                           [](const cindro3::Ao3Entry& e) { return e.kind != cindro3::Ao3Entry::Failed; }));
}

// The AO3 Library: as much of the screen as possible for fics. Its buttons live in a menu pane
// that swipes up from the bottom (or opens from the handle there), like AvesO3's Manage panel;
// opening and closing it cleans the screen (a full refresh), so nothing ghosts.
void ao3LibraryScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  const cindro3::Ao3Filter& f = state.ao3Filter;
  const bool sortMenu = state.ao3SortOpen;  // the Sort drop-down is open: only it answers taps
  const bool pane = state.ao3PaneOpen && !sortMenu;
  const bool covered = sortMenu || pane;
  // No header bar (a design choice, 2026-11-25): the whole screen is for fics, under one status line.
  const int16_t side = P(20);
  // The bottom margin is as small as it can be: some Kindles hide the panel's last rows (16 px on the
  // Paperwhite 2024), and the Menu handle has to stay clear of them.
  screen.setContentMargin(ui::Insets{P(10), side, P(14), side});
  const int16_t W = static_cast<int16_t>(state.panel->width()), H = static_cast<int16_t>(state.panel->height());

  // Top: one small status line. Bottom: the Menu handle, slim to leave room for fics. All between them
  // is the list's window.
  const int16_t small = static_cast<int16_t>(t.lineHeight(ui::FONT_SLOT_SMALL));
  const ui::Rect handle = takeBottom(screen, static_cast<int16_t>(small + P(8)));
  const ui::Rect noteRow = screen.takeTop(static_cast<int16_t>(small + P(10)));
  const ui::Rect area = screen.body();
  const int total = static_cast<int>(state.ao3Rows.size());

  // The list: one long strip of cards, each as tall as it needs, filling the window to its last pixel
  // (the card at the bottom may be cut off; a swipe brings it up).
  std::vector<int>& tops = state.ao3Tops;
  tops.assign(1, 0);
  for (const size_t r : state.ao3Rows) tops.push_back(tops.back() + ao3CardHeight(state, state.ao3.entries[r], area.width));
  state.ao3View = area.height;
  state.ao3Scroll = cindro3::scrollClamp(tops, state.ao3View, state.ao3Scroll);
  int firstShown = 0, lastShown = 0;  // the first and last fic whose title shows, from 1
  const ui::Rect wholeScreen = t.clipRect();
  t.setClipRect(ui::Rect{0, area.y, W, area.height});  // a cut-off card's text stops at the window's edge
  for (int i = static_cast<int>(cindro3::rowAt(tops, state.ao3Scroll)); i < total; ++i) {
    const int top = tops[static_cast<size_t>(i)] - state.ao3Scroll;
    if (top >= area.height) break;
    if (top >= 0 && top + P(kCardTop) + ao3CardTitleLine() <= area.height) {
      if (!firstShown) firstShown = i + 1;
      lastShown = i + 1;
    }
    const cindro3::Ao3Entry& e = state.ao3.entries[state.ao3Rows[static_cast<size_t>(i)]];
    const ui::Rect card{area.x, static_cast<int16_t>(area.y + top), area.width, ao3CardHeight(state, e, area.width)};
    // Tap to read; long-press for the fic's menu (favorite, status, reindex, delete). Its pills are
    // their own targets on top (a tap filters by that fandom or tag).
    if (!covered)
      screen.frame().hit(visiblePart(card, area.y, area.y + area.height), ActionAo3Pick, static_cast<int16_t>(i),
                         ui::InputDefault | ui::InputLongPress);
    drawAo3Card(state, card, e, covered ? nullptr : &screen, i, area);
  }
  t.setClipRect(wholeScreen);
  // The squares and covers aren't clipped: what they drew past the window goes, before the status line
  // and the handle.
  t.fill(ui::Rect{0, 0, W, area.y}, ui::Paint::solid(ui::Color::White));
  t.fill(ui::Rect{0, static_cast<int16_t>(area.y + area.height), W, static_cast<int16_t>(H - area.y - area.height)},
         ui::Paint::solid(ui::Color::White));

  // The handle: "▲ Menu" (tap it, or swipe up from the bottom edge). A tap anywhere from its line to
  // the screen's edge counts.
  {
    const int16_t rule = cindro3::screenScale().line(1);
    t.fill(ui::Rect{handle.x, handle.y, handle.width, rule}, ui::Paint::solid(ui::Color::Black));
    const int tw = P(16), mw = t.measureText(ui::FONT_SLOT_SMALL, "Menu", textStyle(ui::FONT_SLOT_SMALL)).width;
    const int x0 = handle.x + (handle.width - (tw + P(10) + mw)) / 2, ty = handle.y + (handle.height - tw / 2) / 2;
    for (int row = 0; row <= tw / 2; ++row)  // ▲
      t.fill(ui::Rect{static_cast<int16_t>(x0 + tw / 2 - row), static_cast<int16_t>(ty + row), static_cast<int16_t>(2 * row + 1), 1},
             ui::Paint::solid(ui::Color::Black));
    t.text(ui::Rect{static_cast<int16_t>(x0 + tw + P(10)), static_cast<int16_t>(handle.y + (handle.height - small) / 2),
                    static_cast<int16_t>(mw + 2), small},
           "Menu", textStyle(ui::FONT_SLOT_SMALL));
    if (!covered) screen.frame().hit(ui::Rect{0, handle.y, W, static_cast<int16_t>(H - handle.y)}, ActionAo3Pane);
  }

  // The status line: the count, which fics are showing, the sort, and whether a filter is on.
  const size_t all = ao3Listed(state);
  const char* choice = cindro3::ao3SortChoiceLabel(f);
  const std::string sortName = *choice ? choice : cindro3::ao3SortLabel(f.sort);
  std::string note;
  if (all == 0) note = "No Books Yet";
  else if (total == 0) note = f.filtering() || !state.settings.explicitOnly ? "None match the filter." : "None are rated Explicit.";
  else if (f.filtering() || state.settings.explicitOnly) note = std::to_string(total) + " of " + std::to_string(all) + " Books";
  else note = std::to_string(all) + (all == 1 ? " Book" : " Books");
  if (firstShown && cindro3::scrollEnd(tops, state.ao3View) > 0)
    note += "  \xC2\xB7  " + std::to_string(firstShown) +
            (lastShown > firstShown ? " to " + std::to_string(lastShown) : std::string());
  std::string marks = f.filtering() ? "  \xC2\xB7  Filtered" : "";
  if (state.settings.explicitOnly) marks += "  \xC2\xB7  Explicit";
  if (!f.fandom.empty()) note = f.fandom + "  \xC2\xB7  " + note;  // (the header used to name it)
  if (all > 0) {
    // The sort is the first to go when there isn't room for everything (the Menu shows it too).
    const std::string sorted = note + "  \xC2\xB7  " + sortName + marks;
    note = t.measureText(ui::FONT_SLOT_SMALL, sorted.c_str(), textStyle(ui::FONT_SLOT_SMALL)).width <= noteRow.width ? sorted : note + marks;
  }
  textIn(t, noteRow, note, ui::FONT_SLOT_SMALL);
  if (all == 0) {  // nothing indexed yet: how to start, in the middle of the empty list
    ui::TextStyle st = textStyle(ui::FONT_SLOT_BODY, ui::TextAlign::Center);
    st.maxLines = 4;
    t.text(area, "Open the Menu below and tap Index New Books to find your fics.", st);
  }

  const int16_t line = cindro3::screenScale().line(2), m = P(20), gap = P(12), rowH = screen.theme().rowHeight;

  // The menu pane, up from the bottom: Sort and Sort & Filter, Index New Books and Browse All Files, then
  // Explicit (black while it's on) and Home. After tapping a tag there's Back to the Previous List too, in
  // a row above, so the rest stay where they are. A tap above the pane closes it.
  if (pane) {
    const bool history = !state.ao3History.empty();
    const int16_t half = static_cast<int16_t>((W - 2 * m - gap) / 2);
    // Two buttons share a row, or get one each where a wide font's words don't fit half of it.
    const auto fitsHalf = [&](const char* s) {
      return t.measureText(ui::FONT_SLOT_SMALL, s, textStyle(ui::FONT_SLOT_SMALL)).width <= half - 2 * P(8);
    };
    const bool stacked = !fitsHalf("Index New Books") || !fitsHalf("Browse All Files");
    const int16_t titleH = static_cast<int16_t>(t.lineHeight(ui::FONT_SLOT_TITLE) + P(16));
    const int16_t paneH = static_cast<int16_t>(P(16) + titleH + ((history ? 4 : 3) + (stacked ? 1 : 0)) * (rowH + gap) + P(10));
    const ui::Rect box{0, static_cast<int16_t>(H - paneH), W, paneH};
    screen.frame().hit(ui::Rect{0, 0, W, box.y}, ActionAo3PaneClose);
    t.fill(box, ui::Paint::solid(ui::Color::White));
    t.fill(ui::Rect{0, box.y, W, static_cast<int16_t>(P(5))}, ui::Paint::solid(ui::Color::Black));  // AvesO3's shadow line
    textIn(t, ui::Rect{m, static_cast<int16_t>(box.y + P(16)), static_cast<int16_t>(W - 2 * m), titleH}, "AO3 Library menu",
           ui::FONT_SLOT_TITLE);
    int16_t y = static_cast<int16_t>(box.y + P(16) + titleH);
    const auto pair = [&](const char* a, ui::ActionId aa, bool aOn, const char* b, ui::ActionId ba, bool bOn, bool drops) {
      const ui::Rect ra{m, y, half, rowH}, rb{static_cast<int16_t>(m + half + gap), y, half, rowH};
      if (drops) {
        dropButton(screen, t, ra, a, aa, aOn);
        dropButton(screen, t, rb, b, ba, bOn);
      } else {
        boxButton(screen, t, ra, a, aa, 0, aOn);
        boxButton(screen, t, rb, b, ba, 0, bOn);
      }
      y = static_cast<int16_t>(y + rowH + gap);
    };
    if (history) {
      boxButton(screen, t, ui::Rect{m, y, static_cast<int16_t>(W - 2 * m), rowH}, "Back to the Previous List", ActionBack);
      y = static_cast<int16_t>(y + rowH + gap);
    }
    pair(("Sort: " + sortName).c_str(), ActionAo3SortMenu, false, f.filtering() ? "Filtered" : "Sort & Filter",
         ActionAo3Filter, f.filtering(), true);
    if (stacked) {
      const int16_t full = static_cast<int16_t>(W - 2 * m);
      boxButton(screen, t, ui::Rect{m, y, full, rowH}, "Index New Books", ActionAo3Index);
      y = static_cast<int16_t>(y + rowH + gap);
      boxButton(screen, t, ui::Rect{m, y, full, rowH}, "Browse All Files", ActionAo3Files);
      y = static_cast<int16_t>(y + rowH + gap);
    } else {
      pair("Index New Books", ActionAo3Index, false, "Browse All Files", ActionAo3Files, false, false);
    }
    pair("Explicit", ActionAo3Explicit, state.settings.explicitOnly, "Home", ActionGoHome, false, false);
  }

  // The open Sort drop-down, over the list: tap a choice, or anywhere else to close it.
  if (sortMenu) {
    const auto& choices = cindro3::ao3SortChoices();
    const int16_t itemH = listRowHeight();
    const int16_t top = static_cast<int16_t>(noteRow.y + noteRow.height + P(4));
    // One column, or two when one wouldn't fit above the screen's bottom (big text, small Kindle).
    const int n = static_cast<int>(choices.size());
    const int cols = itemH * n + 2 * line <= H - top - P(16) ? 1 : 2;
    const int rows = (n + cols - 1) / cols;
    // As wide as its longest choice needs (in the bold the ticked one uses), up to the full width.
    int widest = 0;
    for (const auto& c : choices)
      widest = std::max<int>(widest, t.measureText(ui::FONT_SLOT_TITLE, c.label, textStyle(ui::FONT_SLOT_TITLE)).width);
    const int16_t tick = static_cast<int16_t>(cindro3::textLines().body * 3 / 4);
    const int16_t panelW = cols == 1 ? static_cast<int16_t>(std::min<int>(noteRow.width, widest + tick + P(52) + 2 * line))
                                     : noteRow.width;
    const ui::Rect panel{noteRow.x, top, panelW, static_cast<int16_t>(itemH * rows + 2 * line)};
    const int16_t colW = static_cast<int16_t>((panel.width - 2 * line) / cols);
    screen.frame().hit(ui::Rect{0, 0, W, H}, ActionAo3SortClose);
    outlineBox(t, panel, false, line, P(8));
    for (size_t k = 0; k < choices.size(); ++k) {
      const int col = static_cast<int>(k) / rows, r = static_cast<int>(k) % rows;
      const ui::Rect item{static_cast<int16_t>(panel.x + line + colW * col), static_cast<int16_t>(panel.y + line + itemH * r),
                          colW, itemH};
      screen.frame().hit(item, ActionAo3SortPick, static_cast<int16_t>(k));
      const bool on = choices[k].sort == f.sort && choices[k].ascending == f.ascending;
      tickBox(state, item.x + P(14), item.y + (itemH - tick) / 2, tick, on);
      textIn(t, ui::Rect{static_cast<int16_t>(item.x + P(28) + tick), item.y, static_cast<int16_t>(item.width - P(42) - tick), itemH},
             choices[k].label, on ? ui::FONT_SLOT_TITLE : ui::FONT_SLOT_BODY);
    }
  }
}

// Indexing: progress while it runs (a book at a time, so it stays responsive), then what it found and
// the books it couldn't read (up to 10, as AvesO3 shows; all of them are in ao3/failures.log).
void ao3IndexingScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  const bool busy = state.ao3.busy();
  const cindro3::Ao3Library::Run& r = state.ao3.run;
  headerAndMargins(screen, busy ? "Indexing Your Fics" : "Indexing Done");
  pixelButton(screen, busy ? "Stop" : "Back to the AO3 Library", busy ? ActionAo3Stop : ActionAo3Done, 0, ui::StateNormal,
                ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  char line[160];
  std::snprintf(line, sizeof(line), busy ? "Book %zu of %zu" : "Looked at %zu of %zu books.", r.done, r.total);
  drawLine(screen, line, ui::FONT_SLOT_BODY);
  // A progress bar.
  const ui::Rect bar = screen.takeTop(P(28));
  const int16_t edge = cindro3::screenScale().line(2);
  t.fill(bar, ui::Paint::solid(ui::Color::Black), static_cast<uint8_t>(P(8)));
  const ui::Rect inner{static_cast<int16_t>(bar.x + edge), static_cast<int16_t>(bar.y + edge),
                       static_cast<int16_t>(bar.width - 2 * edge), static_cast<int16_t>(bar.height - 2 * edge)};
  t.fill(inner, ui::Paint::solid(ui::Color::White), static_cast<uint8_t>(P(6)));
  if (r.total > 0) {
    const int16_t w = static_cast<int16_t>(inner.width * static_cast<long>(r.done) / static_cast<long>(r.total));
    t.fill(ui::Rect{inner.x, inner.y, w, inner.height}, ui::Paint::dither(ui::Color::DarkGray), static_cast<uint8_t>(P(6)));
  }
  screen.spacer(P(14));
  std::snprintf(line, sizeof(line), "New Fics: %zu  \xC2\xB7  Updated: %zu  \xC2\xB7  Unchanged: %zu", r.added, r.changed, r.unchanged);
  drawLine(screen, line, ui::FONT_SLOT_SMALL);
  std::snprintf(line, sizeof(line), "Other Books: %zu  \xC2\xB7  Couldn't Read: %zu  \xC2\xB7  Gone: %zu", r.notAo3, r.failed, r.removed);
  drawLine(screen, line, ui::FONT_SLOT_SMALL);
  if (!busy) {
    std::snprintf(line, sizeof(line), "Your AO3 Library has %zu fics and %zu other books.", state.ao3.ficCount(),
                  state.ao3.entries.size() - state.ao3.ficCount());
    screen.spacer(P(10));
    drawLine(screen, line, ui::FONT_SLOT_BODY);
    const auto failed = state.ao3.failed();
    if (!failed.empty()) {
      screen.spacer(P(14));
      drawLine(screen, "Couldn't Be Opened:", ui::FONT_SLOT_BODY);
      size_t shown = 0;  // up to 10, and no more than fit with the "And more" line after them
      for (size_t i = 0; i < failed.size() && i < 10 && screen.body().height >= 5 * (cindro3::textLines().small + 6); ++i, ++shown) {
        const std::string& p = failed[i]->fic.path;
        const std::string name = p.substr(p.rfind('/') + 1) + "  \xE2\x80\x94  " + failed[i]->failure;
        drawLine(screen, name.c_str(), ui::FONT_SLOT_SMALL);
      }
      if (failed.size() > shown) drawLine(screen, "(And more: see cindro3/ao3/failures.log.)", ui::FONT_SLOT_SMALL);
    }
  }
}

// --- Sort & Filter (AvesO3's filter sheet, as its own screen) --------------------------------
// Nothing changes in the library until Apply; Back leaves it as it was.

enum FilterRow { FrClearAll, FrFandom, FrRelationship, FrTitle, FrAuthor, FrStatus, FrText, FrSort, FrOrder, FrTag, FrCharacter, FrCount };
constexpr int kFilterClear = 100;  // + a FilterRow: that row's clear (×) button

std::string shortened(const std::string& s, size_t max = 24) {
  if (s.size() <= max) return s;
  size_t cut = max - 2;
  while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) --cut;  // not mid-letter
  return s.substr(0, cut) + "..";
}

// A settings-style row: the name on the left, its value on the right, and (when it has one to
// clear) a × button at the end. Dimmed rows can't be tapped.
void filterRow(App::ScreenType& screen, State& state, int16_t rowH, int id, const char* name, const std::string& value,
               bool clearable, bool dimmed = false) {
  ui::DisplayTarget& t = *state.target;
  const int16_t rule = cindro3::screenScale().line(1);
  const ui::Rect row = screen.takeTop(rowH);
  const int16_t xW = clearable ? rowH : 0;
  const ui::Rect main{row.x, row.y, static_cast<int16_t>(row.width - xW), rowH};
  if (!dimmed) screen.frame().hit(main, ActionAo3FilterRow, static_cast<int16_t>(id));
  // Names in the bold header font, as AvesO3's sheet (UI_12 bold); "Clear All" plain.
  nameAndValue(t, ui::Rect{row.x, row.y, static_cast<int16_t>(main.width - P(10)), rowH}, name, value,
               id == FrClearAll ? ui::FONT_SLOT_BODY : ui::FONT_SLOT_TITLE);
  if (clearable) {
    const int16_t s = static_cast<int16_t>(rowH - P(16));
    const ui::Rect x{static_cast<int16_t>(row.x + row.width - xW + (xW - s) / 2), static_cast<int16_t>(row.y + (rowH - s) / 2), s, s};
    outlineBox(t, x, false, cindro3::screenScale().line(1.5), P(6));
    const int m = s / 3, th = std::max(2, s / 12);
    thickLine(*state.panel, x.x + m, x.y + m, x.x + s - m, x.y + s - m, th, false);
    thickLine(*state.panel, x.x + m, x.y + s - m, x.x + s - m, x.y + m, th, false);
    screen.frame().hit(ui::Rect{static_cast<int16_t>(row.x + row.width - xW), row.y, xW, rowH}, ActionAo3FilterRow,
                       static_cast<int16_t>(kFilterClear + id));
  }
  if (dimmed) {  // AvesO3's checkerboard over a row that can't be used yet
    for (int py = row.y; py < row.y + rowH; ++py)
      for (int px = row.x + (py & 1); px < row.x + row.width; px += 2)
        t.fill(ui::Rect{static_cast<int16_t>(px), static_cast<int16_t>(py), 1, 1}, ui::Paint::solid(ui::Color::White));
  }
  t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
}

void ao3FilterScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  const cindro3::Ao3Filter& p = state.ao3Pending;
  headerAndMargins(screen, "Sort & Filter");
  pixelButton(screen, "Back to the AO3 Library", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  pixelButton(screen, "Apply", ActionAo3Apply, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  // How many fics these choices would show, before you apply them.
  const size_t shows = ao3Shown(state, p).size(), all = state.ao3.entries.size();
  char note[96];
  std::snprintf(note, sizeof(note), "Shows %zu of %zu books. Nothing changes until Apply.", shows, all);
  drawLine(screen, note, ui::FONT_SLOT_SMALL);
  screen.spacer(P(6));
  const auto anyOr = [](const std::string& s) { return s.empty() ? std::string("Any") : shortened(s); };
  const int16_t rowH = fittedRowHeight(screen.body().height, p.tag.empty() ? 10 : 11);
  filterRow(screen, state, rowH, FrClearAll, "Clear All", "", false);
  filterRow(screen, state, rowH, FrFandom, "Fandom", anyOr(p.fandom), !p.fandom.empty());
  filterRow(screen, state, rowH, FrRelationship, "Relationship", p.relationshipNone ? "None" : anyOr(p.relationship),
            !p.relationship.empty() || p.relationshipNone, p.fandom.empty());
  filterRow(screen, state, rowH, FrCharacter, "Character", anyOr(p.character), !p.character.empty());
  filterRow(screen, state, rowH, FrTitle, "Title Starts", cindro3::formatInitialMask(p.titleInitials), p.titleInitials != 0);
  filterRow(screen, state, rowH, FrAuthor, "Author Starts", cindro3::formatInitialMask(p.authorInitials), p.authorInitials != 0);
  const int ticks = p.statusTicks();
  filterRow(screen, state, rowH, FrStatus, "Status", ticks == 0 ? "Any" : std::to_string(ticks) + " on", ticks != 0);
  filterRow(screen, state, rowH, FrText, "Text or Tag", anyOr(p.text), !p.text.empty());
  if (!p.tag.empty()) filterRow(screen, state, rowH, FrTag, "Tag", shortened(p.tag), true);  // from tapping a tag
  filterRow(screen, state, rowH, FrSort, "Sort By", cindro3::ao3SortLabel(p.sort), false);
  filterRow(screen, state, rowH, FrOrder, "Order", p.ascending ? "Ascending" : "Descending", false);
}

// The fandom (or relationship) picker: "Any", then each name with how many fics have it.
void buildAo3Pick(State& state) {
  state.ao3Pick.clear();
  state.ao3Pick.push_back({"Any", "", 0, 0});
  if (state.ao3PickKind == State::PickKind::Character) {
    for (const auto& c : cindro3::ao3Characters(state.ao3, state.ao3Pending.fandom))
      state.ao3Pick.push_back({c.name, c.name, c.count, 2});
  } else if (state.ao3PickKind == State::PickKind::Relationship) {
    int gen = 0;
    const auto rels = cindro3::ao3Relationships(state.ao3, state.ao3Pending.fandom, gen);
    if (gen > 0) state.ao3Pick.push_back({"None (No Relationship)", "", gen, 1});
    for (const auto& r : rels) state.ao3Pick.push_back({r.name, r.name, r.count, 2});
  } else {
    for (const auto& f : cindro3::ao3Fandoms(state.ao3)) state.ao3Pick.push_back({f.name, f.name, f.count, 2});
  }
}

void ao3PickScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  const State::PickKind kind = state.ao3PickKind;
  headerAndMargins(screen, kind == State::PickKind::Relationship ? "Select Relationship"
                           : kind == State::PickKind::Character  ? "Select Character"
                                                                 : "Select Fandom");
  pixelButton(screen, "Back to Sort & Filter", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  const int total = static_cast<int>(state.ao3Pick.size());
  const int16_t rowH = listRowHeight(), rule = cindro3::screenScale().line(1), countW = P(110);
  const ui::Rect noteRow = screen.takeTop(static_cast<int16_t>(t.lineHeight(ui::FONT_SLOT_SMALL) + P(8)));
  const int perPage = rowsPerPage(screen.body().height);
  state.listPages = std::max(1, (total + perPage - 1) / perPage);
  state.listPage = std::max(0, std::min(state.listPage, state.listPages - 1));
  std::string note = kind != State::PickKind::Fandom && !state.ao3Pending.fandom.empty()
                         ? "In " + shortened(state.ao3Pending.fandom, 40)
                         : "Tap one to filter by it.";
  if (state.listPages > 1)
    note += "  \xC2\xB7  Page " + std::to_string(state.listPage + 1) + " of " + std::to_string(state.listPages);
  t.text(noteRow, note.c_str(), textStyle(ui::FONT_SLOT_SMALL));
  const std::string& chosen = kind == State::PickKind::Relationship ? state.ao3Pending.relationship
                              : kind == State::PickKind::Character  ? state.ao3Pending.character
                                                                    : state.ao3Pending.fandom;
  for (int i = state.listPage * perPage; i < total && i < (state.listPage + 1) * perPage; ++i) {
    const Ao3PickRow& r = state.ao3Pick[static_cast<size_t>(i)];
    const ui::Rect row = screen.takeTop(rowH);
    screen.frame().hit(row, ActionAo3PickRow, static_cast<int16_t>(i));
    const bool on = (r.kind == 0 && chosen.empty() &&
                     !(kind == State::PickKind::Relationship && state.ao3Pending.relationshipNone)) ||
                    (r.kind == 1 && state.ao3Pending.relationshipNone) ||
                    (r.kind == 2 && cindro3::sameText(r.value, chosen));
    // The current choice in bold.
    textIn(t, ui::Rect{row.x, row.y, static_cast<int16_t>(row.width - countW), rowH}, r.label,
           on ? ui::FONT_SLOT_TITLE : ui::FONT_SLOT_BODY);
    if (r.kind != 0)
      textIn(t, ui::Rect{static_cast<int16_t>(row.x + row.width - countW), row.y, countW, rowH}, std::to_string(r.count),
             ui::FONT_SLOT_SMALL, ui::TextAlign::Right);
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
  }
}

// AvesO3's keyboard-shaped letter grid (Title starts / Author starts): tap letters on and off.
const char* const kLetterRows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM&"};
constexpr int kLettersClear = 100;

void ao3LettersScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  const uint64_t mask = state.ao3LettersForTitle ? state.ao3Pending.titleInitials : state.ao3Pending.authorInitials;
  headerAndMargins(screen, state.ao3LettersForTitle ? "Title Starts" : "Author Starts");
  pixelButton(screen, "Done", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  drawLine(screen, ("Chosen: " + cindro3::formatInitialMask(mask)).c_str(), ui::FONT_SLOT_SMALL);
  screen.spacer(P(16));
  const ui::Rect body = screen.body();
  const int16_t gap = P(8);
  const int16_t keyW = static_cast<int16_t>((body.width - 9 * gap) / 10), keyH = static_cast<int16_t>(keyW * 9 / 10);
  for (int row = 0; row < 4; ++row) {
    const int cols = static_cast<int>(std::strlen(kLetterRows[row]));
    int16_t x = static_cast<int16_t>(body.x + (body.width - (cols * keyW + (cols - 1) * gap)) / 2);
    const ui::Rect band = screen.takeTop(static_cast<int16_t>(keyH + gap));
    for (int c = 0; c < cols; ++c) {
      const char ch = kLetterRows[row][c];
      const int bit = cindro3::initialBit(static_cast<unsigned char>(ch));
      const bool on = (mask >> bit) & 1;
      const char label[2] = {ch, 0};
      boxButton(screen, t, ui::Rect{x, band.y, keyW, keyH}, label, ActionAo3Letter, static_cast<int16_t>(bit), on);
      x = static_cast<int16_t>(x + keyW + gap);
    }
  }
  screen.spacer(P(16));
  const ui::Rect band = screen.takeTop(screen.theme().rowHeight);
  boxButton(screen, t, band, "Clear", ActionAo3Letter, kLettersClear);
}

// The status ticks (AvesO3's Status filter): how groups combine, then a tick per row.
const char* const kStatusTickLabels[] = {"Combine", "Favorite", "Unread", "Reading", "Finished Reading",
                                         "Waiting for Chapter", "New Chapter Available", "WIP", "Completed in AO3"};
constexpr int kStatusTickCount = 9;

void ao3StatusFilterScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  const cindro3::Ao3Filter& p = state.ao3Pending;
  headerAndMargins(screen, "Status Filter");
  pixelButton(screen, "Done", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  drawLine(screen, "Inside a group, any tick is enough.", ui::FONT_SLOT_SMALL);
  drawLine(screen, "Combine: match every ticked group (All), or just one (Any).", ui::FONT_SLOT_SMALL);
  const int16_t rowH = fittedRowHeight(screen.body().height, kStatusTickCount), rule = cindro3::screenScale().line(1);
  const int16_t box = static_cast<int16_t>(cindro3::textLines().body * 4 / 5);
  for (int i = 0; i < kStatusTickCount; ++i) {
    const ui::Rect row = screen.takeTop(rowH);
    screen.frame().hit(row, ActionAo3StatusTick, static_cast<int16_t>(i));
    if (i == 0) {
      textIn(t, ui::Rect{row.x, row.y, static_cast<int16_t>(row.width / 2), rowH}, kStatusTickLabels[i], ui::FONT_SLOT_TITLE);
      textIn(t, ui::Rect{static_cast<int16_t>(row.x + row.width / 2), row.y, static_cast<int16_t>(row.width / 2), rowH},
             p.combineAny ? "Any" : "All", ui::FONT_SLOT_BODY, ui::TextAlign::Right);
    } else {
      const bool on = i == 1   ? p.favoriteOnly
                      : i <= 6 ? ((p.statusMask >> (i - 2)) & 1) != 0
                      : i == 7 ? (p.publicationMask & cindro3::kPubWip) != 0
                               : (p.publicationMask & cindro3::kPubComplete) != 0;
      tickBox(state, row.x, row.y + (rowH - box) / 2, box, on);
      textIn(t, ui::Rect{static_cast<int16_t>(row.x + box + P(16)), row.y, static_cast<int16_t>(row.width - box - P(16)), rowH},
             kStatusTickLabels[i], ui::FONT_SLOT_BODY);
    }
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
  }
}

// --- The on-screen keyboard (AvesO3's KeyboardEntryActivity, for touch) ----------------------
// Lower case only: searches ignore case. Keys send their character; these send actions.
constexpr int kKeyBackspace = 8, kKeySpace = 32;
const char* const kKeyRows[] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm", "\"-/&'"};

void keyboardScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  headerAndMargins(screen, state.kbTitle.c_str());
  pixelButton(screen, "Cancel", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  pixelButton(screen, "Done", ActionKeyDone, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  drawLine(screen, state.kbHint.c_str(), ui::FONT_SLOT_SMALL);
  screen.spacer(P(8));
  // The text so far, in a box, with a cursor at the end.
  const int16_t fieldH = static_cast<int16_t>(cindro3::textLines().body + P(24));
  const ui::Rect field = screen.takeTop(fieldH);
  outlineBox(t, field, false, cindro3::screenScale().line(2), P(8));
  std::string shown = state.kbText + "|";
  ui::TextStyle st = textStyle(ui::FONT_SLOT_BODY);
  // Show the end of a long text.
  while (shown.size() > 1 && t.measureText(ui::FONT_SLOT_BODY, shown.c_str(), st).width > field.width - 2 * P(14)) {
    size_t cut = 1;
    while (cut < shown.size() && (static_cast<unsigned char>(shown[cut]) & 0xC0) == 0x80) ++cut;
    shown.erase(0, cut);
  }
  textIn(t, ui::Rect{static_cast<int16_t>(field.x + P(14)), field.y, static_cast<int16_t>(field.width - 2 * P(14)), fieldH},
         shown, ui::FONT_SLOT_BODY);
  screen.spacer(P(24));
  const ui::Rect body = screen.body();
  const int16_t gap = P(8);
  const int16_t keyW = static_cast<int16_t>((body.width - 9 * gap) / 10), keyH = static_cast<int16_t>(keyW);
  for (int row = 0; row < 5; ++row) {
    const int cols = static_cast<int>(std::strlen(kKeyRows[row]));
    const ui::Rect band = screen.takeTop(static_cast<int16_t>(keyH + gap));
    int16_t x = row < 4 ? static_cast<int16_t>(body.x + (body.width - (cols * keyW + (cols - 1) * gap)) / 2) : body.x;
    for (int c = 0; c < cols; ++c) {
      const char label[2] = {kKeyRows[row][c], 0};
      boxButton(screen, t, ui::Rect{x, band.y, keyW, keyH}, label, ActionKey, static_cast<int16_t>(kKeyRows[row][c]));
      x = static_cast<int16_t>(x + keyW + gap);
    }
    if (row == 4) {  // then a wide space bar and backspace
      const int16_t backW = static_cast<int16_t>(2 * keyW + gap);
      const int16_t spaceW = static_cast<int16_t>(body.x + body.width - x - backW - gap);
      boxButton(screen, t, ui::Rect{x, band.y, spaceW, keyH}, "Space", ActionKey, kKeySpace, false, ui::FONT_SLOT_SMALL);
      boxButton(screen, t, ui::Rect{static_cast<int16_t>(x + spaceW + gap), band.y, backW, keyH}, "Delete",
                ActionKey, kKeyBackspace, false, ui::FONT_SLOT_SMALL);
    }
  }
}

void openKeyboard(State& state, const std::string& title, const std::string& hint, const std::string& text) {
  state.kbTitle = title;
  state.kbHint = hint;
  state.kbText = text;
  go(state, Page::Keyboard);
}

// --- A fic's menu (long press in the AO3 Library: AvesO3's BookActionActivity) ---------------

void buildSeries(State& state, const std::string& path);

enum BookRow { BrFavorite, BrStatus, BrReindex, BrDelete, BrLater, BrQr, BrSeries, BrRemoveRecent };

cindro3::Ao3Entry* ao3Book(State& state) { return state.ao3.find(state.ao3BookPath); }

void ao3BookScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  cindro3::Ao3Entry* e = ao3Book(state);
  headerAndMargins(screen, e && !e->fic.title.empty() ? e->fic.title.c_str() : "Fic");
  pixelButton(screen, state.ao3BookReturn == Page::Dashboard ? "Back to the Dashboard" : "Back to the AO3 Library", ActionBack, 0,
                ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  if (!e) {
    drawLine(screen, "This fic isn't in the AO3 Library any more.", ui::FONT_SLOT_BODY);
    return;
  }
  drawLine(screen, (state.ao3BookNote.empty() ? "by " + e->fic.author : state.ao3BookNote).c_str(), ui::FONT_SLOT_SMALL);
  screen.spacer(P(6));
  // AvesO3's order: Favorite, Status, For Later, AO3 page QR, Series, Reindex, Delete (the QR and
  // Series rows only when the fic has a work id / a series).
  std::vector<BookRow> order = {BrFavorite, BrStatus, BrLater};
  if (!e->fic.workId.empty()) order.push_back(BrQr);
  if (!e->fic.series.empty()) order.push_back(BrSeries);
  // From the Dashboard, a book in Recents can be taken off it (AvesO3's "Remove from List").
  const bool inRecents = std::find(state.settings.recent.begin(), state.settings.recent.end(), state.ao3BookPath) !=
                         state.settings.recent.end();
  if (state.ao3BookReturn == Page::Dashboard && inRecents) order.push_back(BrRemoveRecent);
  order.insert(order.end(), {BrReindex, BrDelete});
  const int16_t rowH = fittedRowHeight(screen.body().height, static_cast<int>(order.size())), rule = cindro3::screenScale().line(1);
  const int laterAt = state.ao3.laterPosition(state.ao3BookPath);
  for (BookRow i : order) {
    const ui::Rect row = screen.takeTop(rowH);
    if (!state.confirmOpen) screen.frame().hit(row, ActionAo3BookRow, static_cast<int16_t>(i));
    std::string label = i == BrFavorite ? "Mark as Favorite" : i == BrStatus ? "Book Status" : i == BrReindex ? "Reindex Book"
                        : i == BrDelete ? "Delete" : i == BrQr ? "Show AO3 Page QR" : i == BrSeries ? "Show Series"
                        : i == BrRemoveRecent ? "Remove from Recents"
                        : laterAt ? "Remove from Later List" : "Mark for Later";
    if (i == BrStatus) label += std::string(": ") + cindro3::ao3StatusLabel(e->status);
    const int side = i == BrLater || i == BrFavorite ? rowH * 2 : 0;  // the count or heart at the right
    labelIn(t, ui::Rect{row.x, row.y, static_cast<int16_t>(row.width - side), rowH}, label, ui::FONT_SLOT_BODY);
    if (i == BrLater)  // how full the queue is, as AvesO3's "3/10"
      textIn(t, ui::Rect{static_cast<int16_t>(row.x + row.width - rowH * 2), row.y, static_cast<int16_t>(rowH * 2), rowH},
             std::to_string(state.ao3.later.size()) + "/" + std::to_string(cindro3::Ao3Library::kLaterMax), ui::FONT_SLOT_SMALL,
             ui::TextAlign::Right);
    if (i == BrFavorite) {
      const int scale = std::max(2, (rowH - P(20)) / 9);
      drawHeart(t, row.x + row.width - 9 * scale - P(6), row.y + (rowH - 8 * scale) / 2, e->favorite, scale);
    }
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
  }
  if (state.confirmOpen) drawDeleteConfirm(screen, state);
}

void drawQrCode(App::ScreenType& screen, const std::string& url, const char* caption);
void folderPickerScreen(App::ScreenType& screen, void* user);
std::string folderLabel(const State& state, const std::string& folder);
void pictureViewScreen(App::ScreenType& screen, void* user);

// Show AO3 Page QR (AvesO3's Ao3PageQrActivity): the fic's AO3 address as a QR code, to open on a
// phone (kudos, comments, new chapters) without typing.
void ao3QrScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  cindro3::Ao3Entry* e = ao3Book(state);
  headerAndMargins(screen, e && !e->fic.title.empty() ? e->fic.title.c_str() : "AO3 page");
  pixelButton(screen, "Back", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  if (!e || e->fic.workId.empty()) {
    drawLine(screen, "Work ID not found in this book.", ui::FONT_SLOT_BODY);
    return;
  }
  if (!e->fic.author.empty()) drawLine(screen, ("by " + e->fic.author).c_str(), ui::FONT_SLOT_BODY);
  drawLine(screen, ("Chapters on Device: " + std::to_string(e->fic.chapters)).c_str(), ui::FONT_SLOT_SMALL);
  drawQrCode(screen, "https://archiveofourown.org/works/" + e->fic.workId,
             "Scan it with your phone to open the work on AO3: leave kudos and a comment, or check for new chapters.");
}

// A QR code of `url` in the screen's body, as big as fits, with `caption` under it. The smallest QR
// version that holds the address is used (up to 10: about 170 characters).
void drawQrCode(App::ScreenType& screen, const std::string& url, const char* caption) {
  ui::DrawTarget& t = screen.target();
  QRCode qr;
  std::vector<uint8_t> modules;
  bool made = false;
  for (uint8_t version = 3; version <= 10 && !made; ++version) {
    modules.assign(qrcode_getBufferSize(version), 0);
    made = qrcode_initText(&qr, modules.data(), version, ECC_MEDIUM, url.c_str()) == 0;
  }
  if (!made) {
    drawLine(screen, "This address is too long for a QR code.", ui::FONT_SLOT_BODY);
    return;
  }
  const ui::Rect body = screen.body();
  const int quiet = 4, cells = qr.size + 2 * quiet;  // a white margin of 4 modules, as QR codes need
  ui::TextStyle st = textStyle(ui::FONT_SLOT_SMALL, ui::TextAlign::Center);
  st.maxLines = 6;
  const int16_t captionH = ui::measureWrappedText(t, caption, st, body.width).height;
  const int side = std::min<int>(body.width, body.height - captionH - P(36)) * 4 / 5;
  const int px = std::max(2, side / cells), size = px * cells;
  const int16_t x0 = static_cast<int16_t>(body.x + (body.width - size) / 2), y0 = static_cast<int16_t>(body.y + P(20));
  t.fill(ui::Rect{x0, y0, static_cast<int16_t>(size), static_cast<int16_t>(size)}, ui::Paint::solid(ui::Color::White));
  for (int y = 0; y < qr.size; ++y)
    for (int x = 0; x < qr.size; ++x)
      if (qrcode_getModule(&qr, static_cast<uint8_t>(x), static_cast<uint8_t>(y)))
        t.fill(ui::Rect{static_cast<int16_t>(x0 + (x + quiet) * px), static_cast<int16_t>(y0 + (y + quiet) * px),
                        static_cast<int16_t>(px), static_cast<int16_t>(px)},
               ui::Paint::solid(ui::Color::Black));
  t.text(ui::Rect{body.x, static_cast<int16_t>(y0 + size + P(16)), body.width, captionH}, caption, st);
}

// A link in a book to the web (the Kindle can't open it while CindrO3 has the screen): its address
// above, a QR code to open it on your phone, and Back to the page. The address is never logged.
void webLinkScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  headerAndMargins(screen, "Web Link");
  pixelButton(screen, "Back to the Story", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  ui::TextStyle st = textStyle(ui::FONT_SLOT_SMALL, ui::TextAlign::Center);
  st.maxLines = 3;
  const ui::Rect band = screen.takeTop(static_cast<int16_t>(cindro3::textLines().small * 3 + P(8)));
  t.text(band, state.webUrl.c_str(), st);
  drawQrCode(screen, state.webUrl, "Scan it with your phone to open the link.");
}

// Book Status: pick one of AvesO3's five.
void ao3BookStatusScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  cindro3::Ao3Entry* e = ao3Book(state);
  headerAndMargins(screen, "Book Status");
  pixelButton(screen, "Back", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  const int16_t rowH = listRowHeight(), rule = cindro3::screenScale().line(1);
  const int16_t box = static_cast<int16_t>(cindro3::textLines().body * 4 / 5);
  for (int s = cindro3::kUnread; s <= cindro3::kNewChapter; ++s) {
    const ui::Rect row = screen.takeTop(rowH);
    screen.frame().hit(row, ActionAo3SetStatus, static_cast<int16_t>(s));
    tickBox(state, row.x, row.y + (rowH - box) / 2, box, e && (e->status == s || (s == cindro3::kUnread && e->status == cindro3::kForLater)));
    textIn(t, ui::Rect{static_cast<int16_t>(row.x + box + P(16)), row.y, static_cast<int16_t>(row.width - box - P(16)), rowH},
           cindro3::ao3StatusLabel(s), ui::FONT_SLOT_BODY);
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
  }
}

// Saves a change to a fic's status or favorite, and re-sorts / re-filters the library.
void ao3Changed(State& state) {
  state.ao3.saveMarks();  // just the small marks file, not the whole index
  ao3Rebuild(state);
  state.app->invalidate(ui::RefreshHint::Fast);
}

void handleAo3BookRow(const ui::ActionEvent& event, void* user) {
  auto& state = *static_cast<State*>(user);
  cindro3::Ao3Entry* e = ao3Book(state);
  if (!e) return;
  switch (event.value) {
    case BrFavorite:
      e->favorite = !e->favorite;
      state.ao3BookNote = e->favorite ? "Marked as a favorite." : "No longer a favorite.";
      std::fprintf(stderr, "ao3: favorite %s\n", e->favorite ? "on" : "off");  // (never the fic's name)
      ao3Changed(state);
      break;
    case BrStatus:
      go(state, Page::Ao3BookStatus);
      break;
    case BrQr:
      go(state, Page::Ao3Qr);
      break;
    case BrSeries:
      buildSeries(state, state.ao3BookPath);
      state.seriesReturn = Page::Ao3Book;
      go(state, Page::Series);
      break;
    case BrLater:
      if (state.ao3.laterPosition(state.ao3BookPath)) {
        state.ao3.removeLater(state.ao3BookPath);
        state.ao3BookNote = "Taken off the For Later List.";
      } else if (state.ao3.addLater(state.ao3BookPath)) {
        state.ao3BookNote = "Marked for Later: number " + std::to_string(state.ao3.later.size()) + " in the queue.";
      } else {
        state.ao3BookNote = "The For Later list is full (10). Take one off first.";
      }
      state.ao3.saveLater();
      ao3Changed(state);
      break;
    case BrReindex: {
      if (!fileExists(state.ao3BookPath)) {
        state.ao3BookNote = "The file isn't there any more (index again to tidy the list).";
        state.app->invalidate(ui::RefreshHint::Fast);
        break;
      }
      const bool ok = state.ao3.reindex(state.ao3BookPath);
      state.ao3BookNote = ok ? "Read again: its details are up to date." : "Couldn't read it as an AO3 fic.";
      ao3Changed(state);
      break;
    }
    case BrRemoveRecent: {  // off Recents and the home carousel (unless pinned); the book stays
      auto& recent = state.settings.recent;
      recent.erase(std::remove(recent.begin(), recent.end(), state.ao3BookPath), recent.end());
      if (state.settings.lastBook == state.ao3BookPath) state.settings.lastBook.clear();
      state.settings.keepOffHome(state.ao3BookPath);  // not back on Home as one of the newest books
      state.settings.save();
      buildCarousel(state);
      std::fprintf(stderr, "dashboard: removed a book from Recents\n");
      go(state, Page::Dashboard);
      break;
    }
    case BrDelete:  // the same full wipe as the File Browser's, after asking
      state.confirmOpen = true;
      state.confirmKind = kConfirmBook;
      state.confirmPath = state.ao3BookPath;
      state.app->invalidate(ui::RefreshHint::Full);
      break;
  }
}

void handleAo3SetStatus(const ui::ActionEvent& event, void* user) {
  auto& state = *static_cast<State*>(user);
  if (cindro3::Ao3Entry* e = ao3Book(state)) {
    e->status = event.value;
    if (state.ao3.laterPosition(state.ao3BookPath)) {  // a new status takes it off the For Later list
      state.ao3.removeLater(state.ao3BookPath);
      e->status = event.value;
      state.ao3.saveLater();
    }
    std::fprintf(stderr, "ao3: status set to %d\n", e->status);
    state.ao3BookNote = std::string("Status: ") + cindro3::ao3StatusLabel(e->status) + ".";
    state.ao3.saveMarks();
    ao3Rebuild(state);
  }
  go(state, Page::Ao3Book);
}

// Sort & Filter rows: open a picker, step a choice, or clear one (× buttons).
void handleAo3FilterRow(const ui::ActionEvent& event, void* user) {
  auto& state = *static_cast<State*>(user);
  cindro3::Ao3Filter& p = state.ao3Pending;
  const int v = event.value;
  if (v >= kFilterClear) {
    switch (v - kFilterClear) {
      case FrFandom: p.clearFandom(); break;
      case FrRelationship:
        p.relationship.clear();
        p.relationshipNone = false;
        break;
      case FrTitle: p.titleInitials = 0; break;
      case FrAuthor: p.authorInitials = 0; break;
      case FrStatus: p.clearStatus(); break;
      case FrText: p.text.clear(); break;
      case FrTag: p.tag.clear(); break;
      case FrCharacter: p.character.clear(); break;
      default: break;
    }
    state.app->invalidate(ui::RefreshHint::Fast);
    return;
  }
  switch (v) {
    case FrClearAll: p.clearAll(); break;
    case FrFandom:
    case FrRelationship:
    case FrCharacter:
      if (v == FrRelationship && p.fandom.empty()) return;
      state.ao3PickKind = v == FrRelationship ? State::PickKind::Relationship
                          : v == FrCharacter  ? State::PickKind::Character
                                              : State::PickKind::Fandom;
      buildAo3Pick(state);
      state.listPage = 0;
      go(state, Page::Ao3Pick);
      return;
    case FrTitle:
    case FrAuthor:
      state.ao3LettersForTitle = v == FrTitle;
      go(state, Page::Ao3Letters);
      return;
    case FrStatus: go(state, Page::Ao3StatusFilter); return;
    case FrText:
      openKeyboard(state, "Find Text or Tag",
                   "Words (any one is enough), \"a phrase\" in quotes, -word to leave out.", p.text);
      return;
    case FrSort: p.sort = cindro3::ao3NextSort(p.sort); break;
    case FrOrder: p.ascending = !p.ascending; break;
    default: break;
  }
  state.app->invalidate(ui::RefreshHint::Fast);
}

// --- The Dashboard (AvesO3's RecentBooksActivity: For Later, New Chapters, WIPs, Recents) ------

const char* const kDashTabs[] = {"For Later", "New Chapters", "WIPs", "Recents"};
const char* const kDashTabsShort[] = {"Later", "New", "WIPs", "Recents"};
const char* const kDashEmpty[] = {"No books marked for later. Long-press a fic in the AO3 Library and tap Mark for Later.",
                                  "No fics with new chapters.", "No WIPs waiting for a chapter.", "No recent books yet."};
constexpr int kDashTabCount = 4;

// The books on one tab (paths), in AvesO3's order.
std::vector<std::string> dashBooks(State& state, int tab) {
  ensureAo3(state);
  std::vector<std::string> out;
  if (tab == 0) {  // the For Later queue, oldest first
    for (const std::string& p : state.ao3.later)
      if (fileExists(p)) out.push_back(p);
  } else if (tab == 1 || tab == 2) {  // fics by status: New Chapter Available / Waiting for Chapter
    const int want = tab == 1 ? cindro3::kNewChapter : cindro3::kWaiting;
    for (size_t i : cindro3::ao3View(state.ao3, cindro3::Ao3Filter()))  // by title
      if (state.ao3.entries[i].status == want) out.push_back(state.ao3.entries[i].fic.path);
  } else {
    for (const std::string& p : state.settings.recent)
      if (!p.empty() && fileExists(p)) out.push_back(p);
  }
  return out;
}

// Opens on the first tab that has something (as AvesO3), else stays on the one you chose.
void buildDashboard(State& state) {
  if (state.dashTab < 0) {
    state.dashTab = kDashTabCount - 1;
    for (int tab = 0; tab < kDashTabCount; ++tab)
      if (!dashBooks(state, tab).empty()) {
        state.dashTab = tab;
        break;
      }
  }
  state.dashRows = dashBooks(state, state.dashTab);
  std::fprintf(stderr, "dashboard: %s, %zu books\n", kDashTabs[state.dashTab], state.dashRows.size());
}

// A book that isn't in the AO3 Library: its title and how far you've read.
int16_t dashPlainHeight() { return static_cast<int16_t>(cindro3::textLines().title + cindro3::textLines().small + P(14)); }

void dashboardScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  headerAndMargins(screen, "Dashboard");
  pixelButton(screen, "Home", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  // The tabs, the chosen one bold and underlined (small, so four fit, as AvesO3's tab bar).
  const int16_t tabH = listRowHeight(), rule = cindro3::screenScale().line(1);
  const ui::Rect bar = screen.takeTop(tabH);
  // Each as wide as its name and its share of the room left over; the chosen one is big if that fits.
  const char* const* tabs = kDashTabs;
  const auto nameW = [&](int i, ui::FontId font) { return t.measureText(font, tabs[i], textStyle(font)).width; };
  int names = 0;
  const auto measure = [&] {
    names = 0;
    for (int i = 0; i < kDashTabCount; ++i) names += nameW(i, i == state.dashTab ? kCardTitleSlot : ui::FONT_SLOT_SMALL);
    return names + kDashTabCount * P(8) <= bar.width;
  };
  if (!measure()) {  // big text on a small Kindle
    tabs = kDashTabsShort;
    measure();
  }
  const int bigger = state.dashTab >= 0 ? nameW(state.dashTab, ui::FONT_SLOT_TITLE) - nameW(state.dashTab, kCardTitleSlot) : 0;
  const bool big = names + bigger + kDashTabCount * P(8) <= bar.width;
  const int spare = std::max(0, bar.width - names - (big ? bigger : 0));
  int tabX = bar.x;
  for (int i = 0; i < kDashTabCount; ++i) {
    const bool on = i == state.dashTab;
    const ui::FontId font = !on ? ui::FONT_SLOT_SMALL : big ? ui::FONT_SLOT_TITLE : kCardTitleSlot;
    const int end = i + 1 == kDashTabCount ? bar.right() : tabX + nameW(i, font) + spare / kDashTabCount;
    const ui::Rect tab{static_cast<int16_t>(tabX), bar.y, static_cast<int16_t>(end - tabX), tabH};
    tabX = end;
    screen.frame().hit(tab, ActionDashTab, static_cast<int16_t>(i));
    textIn(t, tab, tabs[i], font, ui::TextAlign::Center);
    if (on) t.fill(ui::Rect{tab.x, static_cast<int16_t>(tab.y + tabH - 4 * rule), tab.width, static_cast<int16_t>(4 * rule)},
                   ui::Paint::solid(ui::Color::Black));
  }
  t.fill(ui::Rect{bar.x, static_cast<int16_t>(bar.y + tabH - rule), bar.width, rule}, ui::Paint::solid(ui::Color::Black));
  screen.spacer(P(8));
  const int total = static_cast<int>(state.dashRows.size());
  if (total == 0) {
    ui::TextStyle st = textStyle(ui::FONT_SLOT_SMALL);
    st.maxLines = 3;
    const ui::Rect body = screen.body();
    t.text(ui::Rect{body.x, body.y, body.width, static_cast<int16_t>(cindro3::textLines().small * 3)},
           kDashEmpty[state.dashTab], st);
    return;
  }
  // Cards for AO3 Library books, a simple row for others; as many as fit on a page.
  const ui::Rect area = screen.body();
  const auto heightOf = [&](int i) -> int16_t {
    const cindro3::Ao3Entry* e = state.ao3.find(state.dashRows[static_cast<size_t>(i)]);
    return e && e->kind != cindro3::Ao3Entry::Failed ? ao3CardHeight(state, *e, area.width) : dashPlainHeight();
  };
  std::vector<int> starts(1, 0);
  for (int i = 0, used = 0; i < total; ++i) {
    const int h = heightOf(i);
    if (used > 0 && used + h > area.height) {
      starts.push_back(i);
      used = 0;
    }
    used += h;
  }
  state.listPages = static_cast<int>(starts.size());
  state.listPage = std::max(0, std::min(state.listPage, state.listPages - 1));
  const int end = state.listPage + 1 < state.listPages ? starts[static_cast<size_t>(state.listPage + 1)] : total;
  for (int i = starts[static_cast<size_t>(state.listPage)]; i < end; ++i) {
    const std::string& path = state.dashRows[static_cast<size_t>(i)];
    const ui::Rect card = screen.takeTop(heightOf(i));
    screen.frame().hit(card, ActionDashPick, static_cast<int16_t>(i), ui::InputDefault | ui::InputLongPress);
    const cindro3::Ao3Entry* e = state.ao3.find(path);
    if (e && e->kind != cindro3::Ao3Entry::Failed) {
      drawAo3Card(state, card, *e);
      continue;
    }
    const cindro3::BookProgress p = progressOf(state, path);
    const int16_t lt = cindro3::textLines().title, ls = cindro3::textLines().small;
    textIn(t, ui::Rect{card.x, static_cast<int16_t>(card.y + P(4)), card.width, lt}, displayTitle(state, path), ui::FONT_SLOT_TITLE);
    textIn(t, ui::Rect{card.x, static_cast<int16_t>(card.y + P(4) + lt), card.width, ls},
           p.permille > 0 ? percentText(p.permille) + " read" : std::string("Not Started"), ui::FONT_SLOT_SMALL);
    t.fill(ui::Rect{card.x, static_cast<int16_t>(card.y + card.height - rule), card.width, rule}, ui::Paint::solid(ui::Color::Black));
  }
}

// --- End of Book (AvesO3's Ao3EndOfBookActivity) and its Series list -------------------------
// Turning past a fic's last page: its title, "Book 2 of Series" and author; "End of Book" for a
// completed fic or "Current End Reached." for a work in progress (which becomes Finished or Waiting
// for Chapter); Series (the other parts in your library), the AO3 Library, Home; and CindrO3's
// kudos reminder at the bottom. Back returns to the last page.

void endOfBookScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  const cindro3::Ao3Entry* e = state.ao3.find(state.reader->path());
  headerAndMargins(screen, "The End");
  pixelButton(screen, "Back to the Story", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  pixelButton(screen, "Home", ActionGoHome, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  pixelButton(screen, "Back to the AO3 Library", ActionAo3Library, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  if (e && !e->fic.series.empty()) {
    pixelButton(screen, "Series", ActionSeries, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
    screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  }
  // The kudos reminder, in a light grey box.
  const ui::Rect body = screen.body();
  static const char* const kKudos = "Remember to leave kudos and a comment on the AO3 story page. :)";
  ui::TextStyle kudos = textStyle(ui::FONT_SLOT_SMALL, ui::TextAlign::Center);
  kudos.maxLines = 3;
  const int16_t pad = P(12);
  const int16_t kh = static_cast<int16_t>(ui::measureWrappedText(t, kKudos, kudos, static_cast<int16_t>(body.width - 2 * pad)).height + 2 * pad);
  const ui::Rect box = takeBottom(screen, kh);
  t.fill(box, ui::Paint::solid(ui::Color::Black), static_cast<uint8_t>(P(10)));
  const int16_t line = cindro3::screenScale().line(1.5);
  const ui::Rect inside{static_cast<int16_t>(box.x + line), static_cast<int16_t>(box.y + line),
                        static_cast<int16_t>(box.width - 2 * line), static_cast<int16_t>(box.height - 2 * line)};
  t.fill(inside, ui::Paint::solid(ui::Color::White), static_cast<uint8_t>(P(9)));  // (grey only adds dots)
  t.fill(inside, ui::Paint::dither(ui::Color::LightGray), static_cast<uint8_t>(P(9)));
  t.text(ui::Rect{static_cast<int16_t>(box.x + pad), static_cast<int16_t>(box.y + pad), static_cast<int16_t>(box.width - 2 * pad),
                  static_cast<int16_t>(box.height - 2 * pad)},
         kKudos, kudos);
  screen.spacer(P(12), ui::LayoutAnchor::Bottom);

  // The book.
  const std::string title = e && !e->fic.title.empty() ? e->fic.title : state.reader->title();
  ui::TextStyle big = textStyle(ui::FONT_SLOT_TITLE);
  big.maxLines = 2;
  const int16_t th = ui::measureWrappedText(t, title.c_str(), big, body.width).height;
  t.text(screen.takeTop(th, P(8)), title.c_str(), big);
  if (e && !e->fic.series.empty()) {
    const std::string series = (e->fic.seriesPart > 0 ? "Book " + std::to_string(e->fic.seriesPart) + " of " : "") + e->fic.series;
    textIn(t, screen.takeTop(cindro3::textLines().body, P(4)), series, ui::FONT_SLOT_BODY);
  }
  const std::string author = e ? e->fic.author : state.reader->author();
  if (!author.empty()) textIn(t, screen.takeTop(cindro3::textLines().body), "by " + author, ui::FONT_SLOT_BODY);
  screen.spacer(P(40));
  const bool complete = !e || e->fic.complete;
  textIn(t, screen.takeTop(cindro3::textLines().title, P(8)), complete ? "End of Book" : "Current End Reached.",
         ui::FONT_SLOT_TITLE, ui::TextAlign::Center);
  if (!complete)
    textIn(t, screen.takeTop(cindro3::textLines().small), "It's waiting for a chapter: it's in your Dashboard's WIPs.",
           ui::FONT_SLOT_SMALL, ui::TextAlign::Center);
}

// Turning past the last page of an AO3 Library book: Finished (complete) or Waiting for Chapter (a
// work in progress), off the For Later list; fics get the End of Book screen.
void reachedEnd(State& state) {
  ensureAo3(state);
  cindro3::Ao3Entry* e = state.ao3.find(state.reader->path());
  if (!e || e->kind == cindro3::Ao3Entry::Failed) return;
  const int status = e->kind == cindro3::Ao3Entry::Fic && !e->fic.complete ? cindro3::kWaiting : cindro3::kFinished;
  if (state.ao3.laterPosition(e->fic.path)) {
    state.ao3.removeLater(e->fic.path);
    state.ao3.saveLater();
  }
  if (e->status != status) {
    e->status = status;
    state.ao3.saveMarks();
  }
  std::fprintf(stderr, "reader: the end of the book (%s)\n", status == cindro3::kFinished ? "finished" : "waiting for a chapter");
  if (e->kind == cindro3::Ao3Entry::Fic) go(state, Page::EndOfBook);
}

// The series: its parts in your library, in order, with what's next marked. Tap one to read it.
void buildSeries(State& state, const std::string& path) {
  state.seriesRows.clear();
  state.seriesPath = path;
  const cindro3::Ao3Entry* me = state.ao3.find(path);
  if (!me || me->fic.series.empty()) return;
  for (size_t i = 0; i < state.ao3.entries.size(); ++i) {
    const cindro3::Ao3Entry& e = state.ao3.entries[i];
    if (e.kind == cindro3::Ao3Entry::Fic && cindro3::sameText(e.fic.series, me->fic.series)) state.seriesRows.push_back(i);
  }
  std::stable_sort(state.seriesRows.begin(), state.seriesRows.end(), [&](size_t a, size_t b) {
    return state.ao3.entries[a].fic.seriesPart < state.ao3.entries[b].fic.seriesPart;
  });
}

void seriesScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  const cindro3::Ao3Entry* me = state.ao3.find(state.seriesPath);
  headerAndMargins(screen, me ? me->fic.series.c_str() : "Series");
  pixelButton(screen, "Back", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  if (state.seriesRows.empty() || !me) {
    drawLine(screen, "No books found in this series.", ui::FONT_SLOT_BODY);
    return;
  }
  // What's next: the first part after this one that's in your library.
  std::string next;
  for (size_t i : state.seriesRows) {
    const cindro3::Ao3Fic& f = state.ao3.entries[i].fic;
    if (f.seriesPart > me->fic.seriesPart) {
      next = "Next: Book " + std::to_string(f.seriesPart) + ", " + f.title;
      break;
    }
  }
  drawLine(screen, next.empty() ? "You've reached the last part in your library." : next.c_str(), ui::FONT_SLOT_SMALL);
  const ui::Rect area = screen.body();
  int used = 0;
  for (size_t k = 0; k < state.seriesRows.size(); ++k) {
    const cindro3::Ao3Entry& e = state.ao3.entries[state.seriesRows[k]];
    const int16_t h = ao3CardHeight(state, e, area.width);
    if (used + h > area.height) break;  // (a series rarely fills a page)
    used += h;
    const ui::Rect card = screen.takeTop(h);
    screen.frame().hit(card, ActionSeriesPick, static_cast<int16_t>(k));
    drawAo3Card(state, card, e);
  }
  (void)t;
}

// Every book's bookmarks, reached from the home screen. Tap one to open that book at that place.
void allBookmarksScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  headerAndMargins(screen, "Bookmarks");
  // Always there (also closes the delete dialog), so the list can never trap you.
  pixelButton(screen, "Home", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  const int total = static_cast<int>(state.allBookmarks.size());
  drawLine(screen,
           total == 0 ? "No bookmarks yet. Add them while reading, from the reader settings."
                      : "All your books. Tap to jump there, long-press to delete.",
           ui::FONT_SLOT_SMALL);
  const int16_t rowH = bookmarkRowHeight();
  const int16_t iconSize = static_cast<int16_t>(cindro3::textLines().body);  // pixel art: a full line, so its pixels read
  const int16_t labelW = P(190);  // fits "Ch 12  100%"
  const int16_t rule = cindro3::screenScale().line(1);
  const int perPage = std::max(1, screen.body().height / rowH);
  state.listPages = std::max(1, (total + perPage - 1) / perPage);
  state.listPage = std::max(0, std::min(state.listPage, state.listPages - 1));
  for (int i = state.listPage * perPage; i < total && i < (state.listPage + 1) * perPage; ++i) {
    const GlobalBookmark& g = state.allBookmarks[static_cast<size_t>(i)];
    const ui::Rect row = screen.takeTop(rowH);
    if (!state.confirmOpen)
      screen.frame().hit(row, ActionPickAllBookmark, static_cast<int16_t>(i), ui::InputDefault | ui::InputLongPress);
    cindro3::drawIcon(t, cindro3::IconId::Book, row.x, static_cast<int16_t>(row.y + (rowH - iconSize) / 2), iconSize);
    const int16_t textX = static_cast<int16_t>(row.x + iconSize + P(14));
    // The book, then (smaller) its chapter and the page's first words; how far, on the right.
    cindro3::Bookmark shown = g.mark;
    shown.words = bookmarkChapter(g.mark) + (g.mark.words.empty() ? "" : "  \xC2\xB7  \xE2\x80\x9C" + g.mark.words + "\xE2\x80\x9D");
    const cindro3::TextLines& l = cindro3::textLines();
    const int16_t top = static_cast<int16_t>(row.y + (rowH - l.body - l.small) / 2);
    const int16_t textW = static_cast<int16_t>(row.x + row.width - textX - labelW);
    textIn(t, ui::Rect{textX, top, textW, l.body}, g.title.empty() ? "(untitled)" : g.title, ui::FONT_SLOT_BODY);
    textIn(t, ui::Rect{textX, static_cast<int16_t>(top + l.body), textW, l.small}, shown.words, ui::FONT_SLOT_SMALL);
    textIn(t, ui::Rect{static_cast<int16_t>(row.x + row.width - labelW), row.y, labelW, rowH}, percentText(g.mark.permille),
           ui::FONT_SLOT_SMALL, ui::TextAlign::Right);
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule},
           ui::Paint::solid(ui::Color::Black));
  }
  if (state.confirmOpen) drawDeleteConfirm(screen, state);
}

// The reader: the page, and a quiet status line at the bottom (chapter on the left, page and how far
// through the book on the right).
void readerScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  cindro3::Reader& reader = *state.reader;
  cindro3::Panel& panel = *state.panel;
  const int16_t W = viewW(state), H = viewH(state);
  if (state.orientation == 0) {
    reader.draw(panel.buffer(), W, H, static_cast<int16_t>(panel.rowBytes()));
  } else {  // turned: drawn into a picture of the turned size, then copied onto the panel turned
    const int16_t rb = static_cast<int16_t>((W + 7) / 8);
    state.rotatedPage.assign(static_cast<size_t>(rb) * H, 0xFF);
    reader.draw(state.rotatedPage.data(), W, H, rb);
    cindro3::blitRotated(state.orientation, state.rotatedPage.data(), W, H, panel.buffer(), panel.width(), panel.height());
  }
  ui::DisplayTarget& t = *state.target;
  if (currentPageBookmarked(state)) {  // a small tab in the top-right corner marks a bookmarked page
    t.fill(ui::Rect{static_cast<int16_t>(W - P(46)), 0, P(16), P(40)}, ui::Paint::solid(ui::Color::Black));
  }
  const int16_t barH = statusBarHeight(state);  // also selects the status font (slot 4)
  const ui::Rect bar{P(26), static_cast<int16_t>(H - barH), static_cast<int16_t>(W - P(52)), barH};
  if (state.pinching && state.pendingSize >= 0) {
    // While pinching, the whole status line shows the size the book will take when the fingers lift.
    char size[32];
    std::snprintf(size, sizeof(size), "Text size  %d pt", kTextSizes[state.pendingSize]);
    textIn(t, bar, size, kStatusSlot, ui::TextAlign::Center);
    (void)screen;
    return;
  }
  // The status line, as you set it up (Settings > Reader > Status bar; AvesO3's Customise Status
  // Bar): the title on the left (or "‹ Back" after following a note), then the page in the chapter,
  // the book's percent, time left, battery and clock on the right; a progress bar along the bottom.
  const cindro3::Settings& s = state.settings;
  const int16_t barPx = s.sbProgressBar == 2 ? 0 : static_cast<int16_t>(P(2 + 2 * s.sbBarThickness));
  const ui::Rect text{bar.x, bar.y, bar.width, static_cast<int16_t>(bar.height - (barPx ? barPx + P(6) : 0))};
  std::string right;
  const auto add = [&](const std::string& part) {
    if (!part.empty()) right += (right.empty() ? "" : "   ") + part;
  };
  if (s.sbChapterPages) add(std::to_string(reader.page() + 1) + " / " + std::to_string(reader.pagesInChapter()));
  if (s.sbBookPercent) add(std::to_string(static_cast<int>(reader.progress() * 100 + 0.5)) + "%");
  add(timeLeftText(state));
  // The battery: a small drawn battery, filled to the charge, then its percent (far right).
  const int battery = s.sbBattery ? cindro3::batteryPercent() : -1;
  int16_t batteryW = 0;
  if (battery >= 0) {
    const std::string pct = std::to_string(battery) + "%";
    const int16_t tw = static_cast<int16_t>(t.measureText(kStatusSlot, pct.c_str(), textStyle(kStatusSlot)).width);
    const int16_t ih = static_cast<int16_t>(t.lineHeight(kStatusSlot) / 2), iw = static_cast<int16_t>(ih * 2);
    batteryW = static_cast<int16_t>(iw + P(8) + tw + P(6));
    const int16_t x0 = static_cast<int16_t>(text.x + text.width - batteryW);
    const int16_t y0 = static_cast<int16_t>(text.y + (text.height - ih) / 2);
    const int16_t ln = std::max<int16_t>(1, cindro3::screenScale().line(1));
    outlineBox(t, ui::Rect{x0, y0, iw, ih}, false, ln, 2);
    t.fill(ui::Rect{static_cast<int16_t>(x0 + iw), static_cast<int16_t>(y0 + ih / 4), static_cast<int16_t>(ln * 2), static_cast<int16_t>(ih / 2)},
           ui::Paint::solid(ui::Color::Black));
    t.fill(ui::Rect{static_cast<int16_t>(x0 + 2 * ln), static_cast<int16_t>(y0 + 2 * ln),
                    static_cast<int16_t>((iw - 4 * ln) * std::min(100, battery) / 100), static_cast<int16_t>(ih - 4 * ln)},
           ui::Paint::solid(ui::Color::Black));
    textIn(t, ui::Rect{static_cast<int16_t>(x0 + iw + P(8)), text.y, static_cast<int16_t>(tw + P(6)), text.height}, pct, kStatusSlot);
  }
  std::string clock;
  if (s.sbClock) {
    const std::time_t now = std::time(nullptr);
    char hm[8];
    std::strftime(hm, sizeof(hm), "%H:%M", std::localtime(&now));
    clock = hm;
    if (s.sbClock == 1) add(clock);
  }
  std::string left = !state.linkBack.empty() ? "\xE2\x80\xB9 Back to Where You Were"
                     : s.sbTitle == 0       ? reader.title()
                     : s.sbTitle == 1       ? reader.chapterTitle()
                                            : "";
  if (s.sbClock == 2) left = clock + (left.empty() ? "" : "   " + left);
  const int16_t rightW = std::min<int16_t>(static_cast<int16_t>(text.width * 3 / 4),
                                           static_cast<int16_t>(t.measureText(kStatusSlot, right.c_str(), textStyle(kStatusSlot)).width + P(4)));
  const int16_t rightEnd = static_cast<int16_t>(text.x + text.width - batteryW - (batteryW ? P(12) : 0));
  textIn(t, ui::Rect{text.x, text.y, static_cast<int16_t>(rightEnd - text.x - rightW - P(16)), text.height}, left, kStatusSlot);
  textIn(t, ui::Rect{static_cast<int16_t>(rightEnd - rightW), text.y, rightW, text.height}, right, kStatusSlot,
         ui::TextAlign::Right);
  if (barPx) {  // read part black, the rest a thin grey line
    const double done = s.sbProgressBar == 0 ? reader.progress()
                                             : (reader.page() + 1.0) / std::max(1, reader.pagesInChapter());
    const int16_t by = static_cast<int16_t>(bar.y + bar.height - barPx - P(4));
    const int16_t w = static_cast<int16_t>(bar.width * std::max(0.0, std::min(1.0, done)));
    t.fill(ui::Rect{bar.x, static_cast<int16_t>(by + barPx / 2), bar.width, 1}, ui::Paint::solid(ui::Color::Black));
    t.fill(ui::Rect{bar.x, by, w, barPx}, ui::Paint::solid(ui::Color::Black));
  }
  (void)screen;
}

// --- The reader menu: AvesO3 / CrossPoint's toolbar menu, resized for the Kindle -----------------
// A bottom sheet over the page (middle tap, or swipe up from the bottom edge): the chapter scrub
// row (‹ progress track ›: tap or drag to jump), the chapter and where you are in it, and the tools
// Contents | Text | More. Text and More open as taller panels with a row per setting (name left,
// value right; − / + steps where there are several values). Every change shows on the page behind
// at once. A swipe down, or a tap on the page above, puts it away (with a full refresh).

enum ReaderPanel { PanelToolbar = 0, PanelText = 1, PanelMore = 2, PanelContents = 3 };
constexpr int kContentsRows = 8;  // chapters per page of the Contents panel, at most
enum ReaderRow : int16_t {
  RowFont, RowSize, RowSpacing, RowMargins, RowAlign, RowParagraphs, RowHyphenation,  // Text
  RowBookmarks, RowBookmarkToggle, RowNightMode, RowFrontlight, RowOrientation,  // More
  RowAutoTurn, RowStatus, RowFileBrowser, RowHome, RowGoToPercent, RowLinkBack,
  RowParaSpacing, RowEmbedded, RowImages,  // Text (0.29.0)
};

std::vector<ReaderRow> readerPanelRows(State& state, int panel) {
  if (panel == PanelText)
    return {RowFont,  RowSize,        RowParagraphs, RowParaSpacing, RowSpacing,
            RowMargins, RowAlign, RowHyphenation, RowEmbedded,    RowImages};
  std::vector<ReaderRow> rows;
  if (!state.bookmarks.empty()) rows.push_back(RowBookmarks);
  if (!state.linkBack.empty()) rows.push_back(RowLinkBack);  // after following a footnote or link
  rows.insert(rows.end(), {RowBookmarkToggle, RowGoToPercent, RowNightMode, RowFrontlight, RowOrientation, RowAutoTurn});
  ensureAo3(state);
  if (state.reader->isOpen() && state.ao3.find(state.reader->path())) rows.push_back(RowStatus);  // AO3 Library books
  rows.insert(rows.end(), {RowFileBrowser, RowHome});
  return rows;
}

bool rowSteps(ReaderRow r) {
  return r == RowSize || r == RowSpacing || r == RowMargins || r == RowAlign || r == RowOrientation ||
         r == RowParaSpacing || r == RowImages ||
         r == RowAutoTurn || r == RowStatus;
}

const char* readerRowName(ReaderRow r) {
  switch (r) {
    case RowFont: return "Reading Font";
    case RowSize: return "Font Size";
    case RowSpacing: return "Line Spacing";
    case RowMargins: return "Margins";
    case RowAlign: return "Paragraph Alignment";
    case RowParagraphs: return "Paragraph Style";
    case RowHyphenation: return "Hyphenation";
    case RowParaSpacing: return "Paragraph Spacing";
    case RowEmbedded: return "Embedded Styles";
    case RowImages: return "Pictures";
    case RowBookmarks: return "Bookmarks";
    case RowNightMode: return "Night Mode";
    case RowFrontlight: return "Frontlight";
    case RowOrientation: return "Orientation";
    case RowAutoTurn: return "Auto Turn Pages";
    case RowStatus: return "Book Status";
    case RowFileBrowser: return "File Browser";
    case RowHome: return "Go Home";
    case RowBookmarkToggle: return "Bookmark This Page";
    case RowGoToPercent: return "Go to %";
    case RowLinkBack: return "Back to Where You Were";
  }
  return "";
}

std::string readerRowValue(State& state, ReaderRow r) {
  const cindro3::Settings& s = state.settings;
  switch (r) {
    case RowFont: return s.readerFont.empty() ? "Default" : s.readerFont;
    case RowSize: return std::to_string(kTextSizes[textSizeIndex(s.readerSizePt)]) + " pt";
    case RowSpacing: return kSpacingNames[s.readerLineSpacing];
    case RowMargins: return kMarginNames[s.readerMargins];
    case RowAlign: return kAlignNames[s.readerAlign];
    case RowParagraphs: return s.readerBookStyle ? "Book's Own" : "Indented";
    case RowHyphenation: return s.readerHyphenation ? "On" : "Off";
    case RowParaSpacing: {
      static const char* const kNames[] = {"None", "Normal", "Extra"};
      return kNames[s.readerParaSpacing];
    }
    case RowEmbedded: return s.readerEmbedded ? "On" : "Off";
    case RowImages: {
      static const char* const kNames[] = {"Show", "Placeholder", "Hide"};
      return kNames[s.readerImages];
    }
    case RowBookmarks: return std::to_string(state.bookmarks.size());
    case RowBookmarkToggle: return currentPageBookmarked(state) ? "On" : "Off";
    case RowNightMode: return s.nightMode ? "On" : "Off";
    case RowFrontlight: return state.light->on() ? "On" : "Off";
    case RowOrientation: return kOrientNames[s.readerOrientation];
    case RowAutoTurn:
      return state.autoTurn == 0 ? std::string("Off") : std::to_string(kAutoTurnRates[state.autoTurn]) + " per minute";
    case RowStatus: {
      const cindro3::Ao3Entry* e = state.ao3.find(state.reader->path());
      return e ? cindro3::ao3StatusLabel(e->status) : "";
    }
    default: return "";
  }
}

int16_t readerToolRowHeight() { return static_cast<int16_t>(cindro3::textLines().body + P(40)); }

// The part of the sheet that's always there: the grabber, a panel's title, the tool row and the gaps.
int readerMenuFrame(const State& state) {
  const ui::ThemeTokens& t = state.menuApp->theme();
  return t.spaceLg + cindro3::paneGrabberHeight() + t.spaceLg + t.spaceMd + cindro3::textLines().title + t.spaceMd +
         t.spaceMd + readerToolRowHeight() + t.spaceMd;
}

// How the open panel's rows fit the screen (some of the page always stays in view above it, to tap to
// put the menu away): at their usual height; a little lower if that fits them all; else on pages, with
// ‹ › beside the title. The chapters keep their height and take as many pages as they need.
struct PanelFit {
  int16_t rowH;
  int rows, perPage, pages;
};
PanelFit readerPanelFit(State& state) {
  const bool contents = state.readerPanel == PanelContents;
  const int rows = std::max(1, contents ? static_cast<int>(state.toc.size())
                                        : static_cast<int>(readerPanelRows(state, state.readerPanel).size()));
  const int room = viewH(state) - P(60) - readerMenuFrame(state);
  int rowH = listRowHeight();
  if (!contents && rows * rowH > room) rowH = std::max({room / rows, cindro3::textLines().body + P(4), static_cast<int>(P(44))});
  int perPage = std::max(1, std::min(rows, room / rowH));
  if (contents) perPage = std::min(perPage, kContentsRows);
  return {static_cast<int16_t>(rowH), rows, perPage, (rows + perPage - 1) / perPage};
}

// How tall the sheet is: the toolbar from its content; a panel from its rows.
int16_t readerMenuHeight(State& state) {
  const ui::ThemeTokens& t = state.menuApp->theme();
  const cindro3::TextLines& l = cindro3::textLines();
  if (state.readerPanel == PanelToolbar)
    return static_cast<int16_t>(readerMenuFrame(state) - l.title - t.spaceMd + P(48) + t.spaceLg + l.small + t.spaceMd);
  const PanelFit fit = readerPanelFit(state);
  return static_cast<int16_t>(readerMenuFrame(state) + fit.perPage * fit.rowH);
}

// Contents | Text | More, the open panel outlined (as AvesO3's tool row).
void readerToolRow(App::ScreenType& screen, State& state) {
  ui::DisplayTarget& t = *state.target;
  const int16_t h = readerToolRowHeight();
  const ui::Rect row = screen.takeTop(h);
  const char* const names[] = {"Contents", "Text", "More"};
  const cindro3::IconId icons[] = {cindro3::IconId::Contents, cindro3::IconId::Fonts, cindro3::IconId::More};
  const int16_t w = static_cast<int16_t>(row.width / 3);
  // The icons and names, all in smaller letters if one of them is too wide for its third of the row.
  const int16_t icon = static_cast<int16_t>(cindro3::textLines().body * 3 / 4);
  bool roomy = true;
  for (const char* name : names)
    if (t.measureText(ui::FONT_SLOT_TITLE, name, textStyle(ui::FONT_SLOT_TITLE)).width + icon + P(10) > w - P(44)) roomy = false;
  for (int i = 0; i < 3; ++i) {
    const ui::Rect slot{static_cast<int16_t>(row.x + w * i), row.y, w, h};
    screen.frame().hit(slot, ActionMenuTool, static_cast<int16_t>(i));
    const bool on = (i == 0 && state.readerPanel == PanelContents) || (i == 1 && state.readerPanel == PanelText) ||
                    (i == 2 && state.readerPanel == PanelMore);
    if (on)
      outlineBox(t, ui::Rect{static_cast<int16_t>(slot.x + P(10)), static_cast<int16_t>(slot.y + P(8)),
                             static_cast<int16_t>(slot.width - P(20)), static_cast<int16_t>(slot.height - P(16))},
                 false, cindro3::screenScale().line(2), (slot.height - P(16)) / 2);
    // AvesO3's tool icon, then its name.
    const ui::FontId font = roomy ? (on ? ui::FONT_SLOT_TITLE : ui::FONT_SLOT_BODY) : (on ? kCardTitleSlot : ui::FONT_SLOT_SMALL);
    const int16_t nameW = static_cast<int16_t>(t.measureText(font, names[i], textStyle(font)).width);
    const int16_t x0 = static_cast<int16_t>(slot.x + (slot.width - (icon + P(10) + nameW)) / 2);
    cindro3::drawIcon(t, icons[i], x0, static_cast<int16_t>(slot.y + (h - icon) / 2), icon);
    textIn(t, ui::Rect{static_cast<int16_t>(x0 + icon + P(10)), slot.y, static_cast<int16_t>(nameW + P(4)), h}, names[i], font);
  }
}

// A small triangle pointing left or right, centred in `r` (the chapter step buttons).
void sideTriangle(ui::DisplayTarget& t, ui::Rect r, bool right) {
  const int h = r.height / 2, w = h / 2, x0 = r.x + (r.width - w) / 2, y0 = r.y + (r.height - h) / 2;
  for (int i = 0; i <= w; ++i) {
    const int len = h * (right ? (w - i) : i) / std::max(1, w);
    t.fill(ui::Rect{static_cast<int16_t>(x0 + i), static_cast<int16_t>(y0 + (h - len) / 2), 1, static_cast<int16_t>(std::max(1, len))},
           ui::Paint::solid(ui::Color::Black));
  }
}

// A panel's title, with its page and ‹ › at the right when it has more than one.
void readerPanelHead(App::ScreenType& screen, ui::DisplayTarget& t, std::string title, int page, int pages) {
  const ui::Rect head = screen.takeTop(cindro3::textLines().title, screen.theme().spaceMd);
  if (pages > 1) title += "  (" + std::to_string(page + 1) + " of " + std::to_string(pages) + ")";
  textIn(t, ui::Rect{head.x, head.y, static_cast<int16_t>(head.width - (pages > 1 ? 2 * P(64) : 0)), head.height}, title,
         ui::FONT_SLOT_TITLE);
  if (pages <= 1) return;
  const int16_t b = std::min<int16_t>(head.height, P(56));
  const ui::Rect prev{static_cast<int16_t>(head.x + head.width - 2 * b - P(12)), head.y, b, b};
  const ui::Rect next{static_cast<int16_t>(head.x + head.width - b), head.y, b, b};
  boxButton(screen, t, prev, "", ActionMenuTocPage, -1);
  boxButton(screen, t, next, "", ActionMenuTocPage, 1);
  sideTriangle(t, prev, false);
  sideTriangle(t, next, true);
}

void readerMenuScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  const ui::ThemeTokens& theme = screen.theme();
  ui::DisplayTarget& t = *state.target;
  cindro3::Reader& reader = *state.reader;
  ui::SheetProps sheet;
  sheet.anchor = ui::SheetEdge::Bottom;
  sheet.grabberHeight = cindro3::paneGrabberHeight();
  sheet.grabberWidth = P(72);
  sheet.ruleWidth = cindro3::screenScale().line(2);
  sheet.grabberMargin = theme.spaceLg;
  sheet.grabberInset = static_cast<int16_t>(theme.spaceLg + theme.spaceMd);
  screen.sheet(sheet, state.menuTop > 0 ? static_cast<int16_t>(viewH(state) - state.menuTop) : 0);
  screen.insetContent(ui::Insets{0, cindro3::paneSideMargin(), 0, cindro3::paneSideMargin()});
  const cindro3::TextLines& l = cindro3::textLines();

  if (state.readerPanel == PanelToolbar) {
    screen.spacer(theme.spaceMd);
    // ‹ [progress track: tap or drag to jump] ›
    const int16_t b = P(48);
    const ui::Rect band = screen.takeTop(b, theme.spaceLg);
    const ui::Rect prev{band.x, band.y, b, b}, next{static_cast<int16_t>(band.x + band.width - b), band.y, b, b};
    boxButton(screen, t, prev, "", ActionMenuChapter, -1);
    boxButton(screen, t, next, "", ActionMenuChapter, 1);
    sideTriangle(t, prev, false);
    sideTriangle(t, next, true);
    const int16_t gap = P(16), trackX = static_cast<int16_t>(band.x + b + gap);
    const int16_t trackW = static_cast<int16_t>(band.width - 2 * (b + gap)), trackY = static_cast<int16_t>(band.y + b / 2);
    const int16_t line = std::max<int16_t>(2, cindro3::screenScale().line(2));
    t.fill(ui::Rect{trackX, static_cast<int16_t>(trackY - line / 2), trackW, line}, ui::Paint::solid(ui::Color::Black));
    const int permille = state.pendingScrub >= 0 ? state.pendingScrub : static_cast<int>(reader.progress() * 1000 + 0.5);
    const int16_t knob = P(22), knobX = static_cast<int16_t>(trackX + (trackW - 1) * std::max(0, std::min(1000, permille)) / 1000);
    t.fill(ui::Rect{static_cast<int16_t>(knobX - knob / 2), static_cast<int16_t>(trackY - knob / 2), knob, knob},
           ui::Paint::solid(ui::Color::Black), static_cast<uint8_t>(knob / 2));
    screen.frame().hit(ui::Rect{trackX, band.y, trackW, band.height}, ActionMenuScrub, 0, ui::InputTouch | ui::InputDrag);
    // The chapter (left), its page and the book's percent (right).
    const ui::Rect meta = screen.takeTop(l.small, theme.spaceMd);
    char info[64];
    if (state.pendingScrub >= 0) std::snprintf(info, sizeof(info), "Go to %d%%", (state.pendingScrub + 5) / 10);
    else std::snprintf(info, sizeof(info), "Page %d of %d   %d%%", reader.page() + 1, std::max(1, reader.pagesInChapter()),
                       static_cast<int>(reader.progress() * 100 + 0.5));
    const int16_t infoW = static_cast<int16_t>(t.measureText(ui::FONT_SLOT_SMALL, info, textStyle(ui::FONT_SLOT_SMALL)).width);
    std::string chapter = reader.chapterTitle();
    if (chapter.empty()) chapter = reader.title();
    t.text(ui::Rect{meta.x, meta.y, static_cast<int16_t>(meta.width - infoW - P(16)), meta.height}, chapter.c_str(),
           textStyle(ui::FONT_SLOT_SMALL));
    t.text(meta, info, textStyle(ui::FONT_SLOT_SMALL, ui::TextAlign::Right));
    readerToolRow(screen, state);
    return;
  }

  if (state.readerPanel == PanelContents) {
    // The chapters, a page at a time; the one you're in, bold.
    const int total = static_cast<int>(state.toc.size());
    const PanelFit fit = readerPanelFit(state);
    state.tocPage = std::max(0, std::min(state.tocPage, fit.pages - 1));
    readerPanelHead(screen, t, "Contents", state.tocPage, fit.pages);
    const int16_t rowH = fit.rowH, rule = cindro3::screenScale().line(1);
    if (total == 0) {
      labelIn(t, screen.takeTop(rowH), "This book has no table of contents.", ui::FONT_SLOT_BODY);
    } else {
      const int here = reader.position().chapter;
      for (int i = state.tocPage * fit.perPage; i < total && i < (state.tocPage + 1) * fit.perPage; ++i) {
        const TocRow& e = state.toc[static_cast<size_t>(i)];
        const ui::Rect row = screen.takeTop(rowH);
        screen.frame().hit(row, ActionMenuToc, static_cast<int16_t>(i));
        const int16_t indent = static_cast<int16_t>(P(24) * std::min(e.depth, 3));
        textIn(t, ui::Rect{static_cast<int16_t>(row.x + indent), row.y, static_cast<int16_t>(row.width - indent), rowH},
               e.title.empty() ? "(untitled)" : e.title, e.chapter == here ? ui::FONT_SLOT_TITLE : ui::FONT_SLOT_BODY);
        t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
      }
      for (int k = std::min(total - state.tocPage * fit.perPage, fit.perPage); k < fit.perPage; ++k) screen.takeTop(rowH);
    }
    screen.spacer(theme.spaceMd);
    readerToolRow(screen, state);
    return;
  }

  // A panel: its title, its rows, then the tool row as the switcher.
  const PanelFit fit = readerPanelFit(state);
  state.panelPage = std::max(0, std::min(state.panelPage, fit.pages - 1));
  readerPanelHead(screen, t, state.readerPanel == PanelText ? "Text" : "More", state.panelPage, fit.pages);
  const int16_t rowH = fit.rowH, rule = cindro3::screenScale().line(1);
  const std::vector<ReaderRow> all = readerPanelRows(state, state.readerPanel);
  for (int i = state.panelPage * fit.perPage; i < (state.panelPage + 1) * fit.perPage; ++i) {
    const ui::Rect row = screen.takeTop(rowH);
    if (i >= static_cast<int>(all.size())) continue;  // (the last page keeps the sheet's height)
    const ReaderRow r = all[static_cast<size_t>(i)];
    const std::string value = readerRowValue(state, r);
    if (rowSteps(r)) {
      // Name, then − value + (steps, not a slider: each tap is one size / spacing / ...).
      const int16_t bh = static_cast<int16_t>(rowH - (rowH < listRowHeight() ? P(6) : P(16))), bw = static_cast<int16_t>(bh * 3 / 2);
      const int16_t valueW = static_cast<int16_t>(row.width * 45 / 100);
      const int16_t by = static_cast<int16_t>(row.y + (rowH - bh) / 2);
      const ui::Rect minus{static_cast<int16_t>(row.x + row.width - valueW), by, bw, bh};
      const ui::Rect plus{static_cast<int16_t>(row.x + row.width - bw), by, bw, bh};
      const ui::Rect nameAt{row.x, row.y, static_cast<int16_t>(row.width - valueW), rowH};
      const char* name = readerRowName(r);
      if (r == RowAlign && t.measureText(ui::FONT_SLOT_SMALL, name, textStyle(ui::FONT_SLOT_SMALL)).width > nameAt.width)
        name = "Alignment";
      labelIn(t, nameAt, name, ui::FONT_SLOT_BODY);
      boxButton(screen, t, minus, "\xE2\x88\x92", ActionMenuStep, static_cast<int16_t>(r * 2));
      boxButton(screen, t, plus, "+", ActionMenuStep, static_cast<int16_t>(r * 2 + 1));
      textIn(t, ui::Rect{static_cast<int16_t>(minus.x + bw), row.y, static_cast<int16_t>(plus.x - minus.x - bw), rowH}, value,
             ui::FONT_SLOT_SMALL, ui::TextAlign::Center);
    } else {
      screen.frame().hit(row, ActionMenuRow, static_cast<int16_t>(r));
      nameAndValue(t, row, readerRowName(r), value);
    }
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
  }
  screen.spacer(theme.spaceMd);
  readerToolRow(screen, state);
}

// --- The pull-down pane (pane.h) ---------------------------------------------------------------

void paneScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  const cindro3::PaneActions actions{ActionPaneTile, ActionBrightness, ActionBrightnessStep, ActionWarmth,
                                    ActionWarmthStep};
  cindro3::buildPane(screen, state.settings, *state.light, *state.radios, state.hardware, state.paneBottom, actions);
}

void handlePaneTile(const ui::ActionEvent& event, void* user) {
  auto& state = *static_cast<State*>(user);
  state.paneApp->clearTapFlash();  // otherwise the tapped tile stays drawn filled until the next repaint
  switch (static_cast<cindro3::PaneTile>(event.value)) {
    case cindro3::TileNightMode:
      // Inverts the whole screen; the next refresh is a full one so no ghost of the old polarity stays.
      state.settings.nightMode = !state.settings.nightMode;
      state.panel->setInverted(state.settings.nightMode);
      state.settings.save();
      state.fullRefreshNext = true;
      break;
    case cindro3::TileBacklight:
      state.light->toggle();  // off remembers the level, on brings it back
      break;
    case cindro3::TileWifi:  // with Bluetooth also off, this is Airplane Mode (radios.h)
      state.radios->setWifi(!state.radios->wifi());
      break;
    case cindro3::TileBluetooth:
      state.radios->setBluetooth(!state.radios->bluetooth());
      break;
  }
}

// Slider positions arrive as 0..1000 along the bar; the Kindle has 25 levels (0..24).
int levelFromPermille(int permille) { return (permille * cindro3::Frontlight::kMaxLevel + 500) / 1000; }

void handleBrightness(const ui::ActionEvent& event, void* user) {
  auto& state = *static_cast<State*>(user);
  if (event.dragPermille >= 0) state.light->setBrightness(levelFromPermille(event.dragPermille));
}
void handleBrightnessStep(const ui::ActionEvent& event, void* user) {
  auto& state = *static_cast<State*>(user);
  state.paneApp->clearTapFlash();
  state.light->setBrightness(state.light->brightness() + event.value);
}
void handleWarmth(const ui::ActionEvent& event, void* user) {
  auto& state = *static_cast<State*>(user);
  if (event.dragPermille >= 0) state.light->setWarmth(levelFromPermille(event.dragPermille));
}
void handleWarmthStep(const ui::ActionEvent& event, void* user) {
  auto& state = *static_cast<State*>(user);
  state.paneApp->clearTapFlash();
  state.light->setWarmth(state.light->warmth() + event.value);
}

// --- Touch test and Fonts ----------------------------------------------------------------------

// Long presses go into the log (handy on the device, and the tests look for them).
void logGesture(const ui::InputSnapshot& s) {
  if (s.longPress) std::fprintf(stderr, "gesture: long press at %d, %d\n", s.touchX, s.touchY);
}

// The Fonts screen: every font family on the Kindle, each name drawn in its own font. For the
// interface (the app's menus and buttons) or for reading (books).
void fontsScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& target = *state.target;
  const bool reading = state.fontsFor == FontsFor::Reading;
  headerAndMargins(screen, reading ? "Reading Font" : "Fonts");
  pixelButton(screen, "Back", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);

  const auto& families = state.library->families();
  const int total = static_cast<int>(families.size()) + 1;  // row 0: the default
  const ui::Rect noteRect = screen.takeTop(static_cast<int16_t>(target.lineHeight(ui::FONT_SLOT_SMALL) + P(8)));
  const int perPage = rowsPerPage(screen.body().height);
  const int pages = (total + perPage - 1) / perPage;
  state.fontPage = std::max(0, std::min(state.fontPage, pages - 1));

  char note[128];
  if (state.fontNote[0]) std::snprintf(note, sizeof(note), "%s", state.fontNote);
  else if (pages > 1) std::snprintf(note, sizeof(note), "%d fonts. Page %d of %d: swipe up or down for more.", total, state.fontPage + 1, pages);
  else std::snprintf(note, sizeof(note), "%d fonts. Tap one to use it.", total);
  target.text(noteRect, note, textStyle(ui::FONT_SLOT_SMALL));

  const int16_t rowH = listRowHeight();
  const int16_t labelW = static_cast<int16_t>(  // as wide as "In Use" or the longest place a font is from
      P(12) + std::max(target.measureText(ui::FONT_SLOT_TITLE, "In Use", textStyle(ui::FONT_SLOT_TITLE)).width,
                       target.measureText(ui::FONT_SLOT_SMALL, "Your Fonts", textStyle(ui::FONT_SLOT_SMALL)).width));
  const int16_t rule = cindro3::screenScale().line(1);
  const cindro3::FontFamily* first = reading ? defaultReadingFamily(state) : state.library->find("Pixelify Sans");
  const std::string& chosen = reading ? state.settings.readerFont : state.settings.uiFont;
  for (int i = state.fontPage * perPage; i < total && i < (state.fontPage + 1) * perPage; ++i) {
    const ui::Rect row = screen.takeTop(rowH);
    screen.frame().hit(row, ActionPickFont, static_cast<int16_t>(i - 1));
    const cindro3::FontFamily* family = i == 0 ? first : &families[static_cast<size_t>(i - 1)];
    std::string name = i == 0 ? (reading ? "Default (" + (first ? first->name : std::string("?")) + ")"
                                         : std::string("CindrO3 Default (Pixelify Sans)"))
                              : families[static_cast<size_t>(i - 1)].name;
    const bool inUse = i == 0 ? chosen.empty() : chosen == families[static_cast<size_t>(i - 1)].name;
    ui::FontId font = ui::FONT_SLOT_BODY;
    if (family && state.fonts->usePreview(target, kPreviewSlot, *family, cindro3::UiFonts::kBodyPx)) font = kPreviewSlot;
    else name += " (Can't Be Used)";
    if (i == 0 && !reading && target.measureText(font, name.c_str(), textStyle(font)).width > row.width - labelW)
      name = "CindrO3 Default";
    textIn(target, ui::Rect{row.x, row.y, static_cast<int16_t>(row.width - labelW), rowH}, name, font);
    const ui::Rect label{static_cast<int16_t>(row.x + row.width - labelW), row.y, labelW, rowH};
    if (inUse) textIn(target, label, "In Use", ui::FONT_SLOT_TITLE, ui::TextAlign::Right);
    else textIn(target, label, i == 0 ? "CindrO3" : families[static_cast<size_t>(i - 1)].source, ui::FONT_SLOT_SMALL, ui::TextAlign::Right);
    target.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule},
                ui::Paint::solid(ui::Color::Black));
  }
  state.fontPages = pages;
}

// Settings, laid out as AvesO3's: a tab per category, then a row per setting with its value on the
// right; tap a row to change it (or open its picker). Only tabs with settings the Kindle app has
// so far are shown.
void go(State& state, Page page);

enum SettingRow { SetInterfaceFont, SetHomeScreen, SetNightMode, SetReadingFont, SetTextSize, SetTextSmaller, SetTextBigger,
                  SetStatusBar, SetHomeBackground, SetHomePicture, SetSleepScreen, SetPinLock, SetChangePin, SetHomeBooks, SetAo3Folder, SetNeverIndex,
                  SetHideFinished, SetAutoIndex };
struct SettingsTab {
  const char* name;
  std::vector<SettingRow> rows;
};
const std::vector<SettingsTab>& settingsTabs() {
  static const std::vector<SettingsTab> tabs = {
      {"Display", {SetInterfaceFont, SetTextSize, SetHomeScreen, SetHomeBooks, SetHomeBackground, SetHomePicture, SetSleepScreen,
                   SetNightMode, SetPinLock, SetChangePin}},  // PIN Lock here (a design choice; AvesO3 has a Controls tab)
      {"Reader", {SetReadingFont, SetStatusBar}},
      {"Library", {SetAo3Folder, SetNeverIndex, SetHideFinished, SetAutoIndex}},  // AvesO3's AO3 Library settings
  };
  return tabs;
}

void settingsScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  headerAndMargins(screen, "Settings");
  // Back and the User Manual (made from HOWTO.md when the app is packaged, so it's always current)
  // side by side in one band at the bottom.
  if (fileExists(state.manualPath)) {
    const ui::Rect band = screen.take(ui::LayoutAnchor::Bottom, screen.theme().rowHeight, screen.theme().spaceSm);
    const int16_t gap = P(12), half = static_cast<int16_t>((band.width - gap) / 2);
    pixelButtonIn(screen, ui::Rect{band.x, band.y, half, band.height}, "Back", ActionBack);
    pixelButtonIn(screen, ui::Rect{static_cast<int16_t>(band.x + band.width - half), band.y, half, band.height}, "User Manual",
                  ActionManual);
  } else {
    pixelButton(screen, "Back", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  }
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  const auto& tabs = settingsTabs();
  state.settingsTab = std::max(0, std::min(state.settingsTab, static_cast<int>(tabs.size()) - 1));
  const int16_t rowH = listRowHeight();
  const int16_t rule = cindro3::screenScale().line(1);

  // The tab bar: the chosen tab in bold, underlined thickly.
  const ui::Rect bar = screen.takeTop(rowH);
  const int16_t tabW = static_cast<int16_t>(bar.width / static_cast<int>(tabs.size()));
  for (size_t i = 0; i < tabs.size(); ++i) {
    const ui::Rect tab{static_cast<int16_t>(bar.x + tabW * static_cast<int>(i)), bar.y, tabW, bar.height};
    screen.frame().hit(tab, ActionSettingsTab, static_cast<int16_t>(i));
    const bool on = static_cast<int>(i) == state.settingsTab;
    // The chosen tab in the bold header font (the body font has no bold of its own).
    labelIn(t, ui::Rect{tab.x, tab.y, tab.width, rowH}, tabs[i].name, on ? ui::FONT_SLOT_TITLE : ui::FONT_SLOT_BODY,
           ui::TextAlign::Center);
    if (on) t.fill(ui::Rect{tab.x, static_cast<int16_t>(tab.y + rowH - 4 * rule), tab.width, static_cast<int16_t>(4 * rule)},
                   ui::Paint::solid(ui::Color::Black));
  }
  t.fill(ui::Rect{bar.x, static_cast<int16_t>(bar.y + rowH - rule), bar.width, rule}, ui::Paint::solid(ui::Color::Black));
  screen.spacer(P(12));

  const int16_t valueW = static_cast<int16_t>(screen.body().width * 45 / 100);
  const auto& settings = tabs[static_cast<size_t>(state.settingsTab)].rows;
  const int16_t settingH = fittedRowHeight(screen.body().height, static_cast<int>(settings.size()));
  for (SettingRow r : settings) {
    const ui::Rect row = screen.takeTop(settingH);
    if (r == SetTextSize) {
      // Interface text size, right under the font: A- and A+ either side of its name. Smaller text
      // fits more on a screen (more fics on an AO3 Library page).
      const int size = state.settings.uiTextSize;
      labelIn(t, ui::Rect{row.x, row.y, static_cast<int16_t>(row.width - valueW), settingH}, "Interface Text Size",
              ui::FONT_SLOT_BODY);
      const int16_t bh = static_cast<int16_t>(settingH - P(14)), bw = static_cast<int16_t>(bh * 3 / 2);
      const int16_t by = static_cast<int16_t>(row.y + (settingH - bh) / 2);
      const int16_t right = static_cast<int16_t>(row.x + row.width);
      const ui::Rect bigger{static_cast<int16_t>(right - bw), by, bw, bh};
      const ui::Rect smaller{static_cast<int16_t>(right - valueW), by, bw, bh};
      boxButton(screen, t, smaller, "A\xE2\x88\x92", ActionSettingsRow, SetTextSmaller, false, ui::FONT_SLOT_SMALL);
      boxButton(screen, t, bigger, "A+", ActionSettingsRow, SetTextBigger);
      textIn(t, ui::Rect{static_cast<int16_t>(smaller.x + bw), row.y, static_cast<int16_t>(bigger.x - smaller.x - bw), settingH},
             cindro3::UiFonts::textSizeName(size), ui::FONT_SLOT_SMALL, ui::TextAlign::Center);
      t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + settingH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
      continue;
    }
    screen.frame().hit(row, ActionSettingsRow, static_cast<int16_t>(r));
    const char* name = "";
    std::string value;
    switch (r) {
      case SetInterfaceFont:
        name = "Interface Font";
        value = state.settings.uiFont.empty() ? "CindrO3 Default" : state.settings.uiFont;
        break;
      case SetHomeScreen:
        name = "Home Screen";
        value = state.settings.homeTheme == "list" ? "List" : "Carousel";
        break;
      case SetHomeBooks:
        name = "Books on Home";
        value = state.settings.hideHomeBooks ? "Hidden" : "Shown";
        break;
      case SetAo3Folder:
        name = "AO3 Folder";
        value = state.settings.ao3Folder.empty() ? "Whole Kindle" : folderLabel(state, state.settings.ao3Folder);
        break;
      case SetNeverIndex:
        name = "Never Index";
        value = state.settings.neverIndex.empty() ? "None" : std::to_string(state.settings.neverIndex.size()) +
                                                                 (state.settings.neverIndex.size() == 1 ? " Folder" : " Folders");
        break;
      case SetHideFinished:
        name = "Hide Finished Fics";
        value = state.settings.hideFinished ? "On" : "Off";
        break;
      case SetAutoIndex:
        name = "Index on Open";
        value = state.settings.autoIndex ? "On" : "Off";
        break;
      case SetNightMode:
        name = "Night Mode";
        value = state.settings.nightMode ? "On" : "Off";
        break;
      case SetReadingFont:
        name = "Reading Font";
        value = state.settings.readerFont.empty() ? "Default" : state.settings.readerFont;
        break;
      case SetHomeBackground:
        name = "Home Background";
        {
          static const char* const kHomeBg[] = {"Book Cover", "Random Picture", "Chosen Picture", "None"};
          value = kHomeBg[state.settings.homeBackground];
        }
        break;
      case SetHomePicture: {
        name = "Choose Picture";
        const std::string& p = state.settings.homePicture;
        value = p.empty() ? "None Yet" : p.substr(p.rfind('/') + 1);
        break;
      }
      case SetSleepScreen: {
        static const char* const kSleep[] = {"Blank", "Math-Made Cover", "Random Sleep BG"};
        name = "Sleep Screen";
        value = kSleep[state.settings.sleepScreen];
        break;
      }
      case SetStatusBar:
        name = "Status Bar";
        value = "Customise";
        break;
      case SetPinLock:
        name = "PIN Lock";
        value = state.settings.pinLock ? "On" : "Off";
        break;
      case SetChangePin:
        name = "Set / Change PIN";
        value = state.settings.pinHash.empty() ? "Not Set" : "Set";
        break;
      default:
        break;
    }
    nameAndValue(t, row, name, value);
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + settingH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
  }
}

// The interface font, installed again (at the current text size): your chosen one, else CindrO3's.
bool installUiFont(State& state) {
  if (!state.settings.uiFont.empty())
    if (const cindro3::FontFamily* f = state.library->find(state.settings.uiFont))
      if (state.fonts->installFamily(*state.target, *f)) return true;
  return state.fonts->installDefault(*state.target, state.fontDir);
}

void measureLayout(State& state);
ui::ThemeTokens kindleTheme(ui::DisplayTarget& target);

// New fonts or sizes mean new line heights: the header, buttons and panes are re-measured.
void retheme(State& state) {
  state.app->setTheme(kindleTheme(*state.target));
  state.paneApp->setTheme(kindleTheme(*state.target));
  state.menuApp->setTheme(kindleTheme(*state.target));
  measureLayout(state);
  state.ao3CardHeights.clear();
  state.app->invalidate(ui::RefreshHint::Full);
}

void setTextSize(State& state, int size) {
  state.settings.uiTextSize = size;
  cindro3::UiFonts::textSize() = size;
  installUiFont(state);
  state.settings.save();
  std::fprintf(stderr, "fonts: interface text size %s\n", cindro3::UiFonts::textSizeName(size));
  retheme(state);
}

// Settings > Display > Choose picture: the pictures in the Kindle's sleep folders.
void picturesScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  headerAndMargins(screen, "Choose Picture");
  pixelButton(screen, "Back", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  const int total = static_cast<int>(state.pictureList.size());
  if (total == 0) {
    ui::TextStyle st = textStyle(ui::FONT_SLOT_SMALL);
    st.maxLines = 4;
    const ui::Rect body = screen.body();
    t.text(ui::Rect{body.x, body.y, body.width, static_cast<int16_t>(cindro3::textLines().small * 4)},
           "No pictures yet. Copy PNG or JPEG pictures into the Kindle's \"sleep\" folder over USB.", st);
    return;
  }
  drawLine(screen, "Tap one for the home background.", ui::FONT_SLOT_SMALL);
  const int16_t rowH = listRowHeight(), rule = cindro3::screenScale().line(1);
  const int perPage = rowsPerPage(screen.body().height);
  state.listPages = std::max(1, (total + perPage - 1) / perPage);
  state.listPage = std::max(0, std::min(state.listPage, state.listPages - 1));
  for (int i = state.listPage * perPage; i < total && i < (state.listPage + 1) * perPage; ++i) {
    const std::string& p = state.pictureList[static_cast<size_t>(i)];
    const ui::Rect row = screen.takeTop(rowH);
    screen.frame().hit(row, ActionPicturePick, static_cast<int16_t>(i));
    textIn(t, row, p.substr(p.rfind('/') + 1), p == state.settings.homePicture ? ui::FONT_SLOT_TITLE : ui::FONT_SLOT_BODY);
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
  }
}

// Settings > Reader > Status bar (AvesO3's Customise Status Bar): a row per part; tap to change.
struct StatusBarRow {
  const char* name;
  int cindro3::Settings::*field;
  std::vector<const char*> values;
};
const std::vector<StatusBarRow>& statusBarRows() {
  static const std::vector<StatusBarRow> rows = {
      {"Title", &cindro3::Settings::sbTitle, {"Book", "Chapter", "Hide"}},
      {"Chapter Page Count", &cindro3::Settings::sbChapterPages, {"Hide", "Show"}},
      {"Book Progress", &cindro3::Settings::sbBookPercent, {"Hide", "Show"}},
      {"Time Left", &cindro3::Settings::sbTimeLeft, {"Off", "In Chapter", "In Book"}},
      {"Progress Bar", &cindro3::Settings::sbProgressBar, {"Book", "Chapter", "Hide"}},
      {"Progress Bar Thickness", &cindro3::Settings::sbBarThickness, {"Thin", "Medium", "Thick"}},
      {"Battery", &cindro3::Settings::sbBattery, {"Hide", "Show"}},
      {"Clock", &cindro3::Settings::sbClock, {"Hide", "Right", "Left"}},
  };
  return rows;
}

void statusBarScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  headerAndMargins(screen, "Status Bar");
  pixelButton(screen, "Back", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  drawLine(screen, "What the line under the page shows. Tap a row to change it.", ui::FONT_SLOT_SMALL);
  if (state.settings.sbTimeLeft && state.settings.readerMsPerPage <= 0)
    drawLine(screen, "Time left appears once you've turned a few pages.", ui::FONT_SLOT_SMALL);
  const auto& rows = statusBarRows();
  const int16_t rowH = fittedRowHeight(screen.body().height, static_cast<int>(rows.size())), rule = cindro3::screenScale().line(1);
  for (size_t i = 0; i < rows.size(); ++i) {
    const ui::Rect row = screen.takeTop(rowH);
    screen.frame().hit(row, ActionStatusBarRow, static_cast<int16_t>(i));
    const int v = state.settings.*(rows[i].field);
    nameAndValue(t, row, rows[i].name,
                 rows[i].values[static_cast<size_t>(std::max(0, std::min(v, static_cast<int>(rows[i].values.size()) - 1)))]);
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
  }
}

void openFonts(State& state, FontsFor what, bool fromSettings) {
  state.fontsFor = what;
  state.fontsFromSettings = fromSettings;
  state.fontNote[0] = '\0';
  state.fontPage = 0;
  go(state, Page::Fonts);
}

void handleSettingsRow(const ui::ActionEvent& event, void* user) {
  auto& state = *static_cast<State*>(user);
  switch (static_cast<SettingRow>(event.value)) {
    case SetInterfaceFont:
      openFonts(state, FontsFor::Interface, true);
      return;
    case SetReadingFont:
      openFonts(state, FontsFor::Reading, true);
      return;
    case SetStatusBar:
      go(state, Page::StatusBar);
      return;
    case SetAo3Folder:
    case SetNeverIndex:
      state.folderPickNever = static_cast<SettingRow>(event.value) == SetNeverIndex;
      state.folderPickPath = state.indexRoot;
      if (!state.folderPickNever && !state.settings.ao3Folder.empty()) {  // start in (the folder above) the current one
        const size_t slash = state.settings.ao3Folder.rfind('/');
        if (slash != std::string::npos && slash > state.indexRoot.size()) state.folderPickPath = state.settings.ao3Folder.substr(0, slash);
      }
      go(state, Page::FolderPicker);
      return;
    case SetHideFinished:
      state.settings.hideFinished = !state.settings.hideFinished;
      state.settings.save();
      if (state.ao3Loaded) ao3Rebuild(state);
      break;
    case SetAutoIndex:
      state.settings.autoIndex = !state.settings.autoIndex;
      state.settings.save();
      break;
    case SetHomeBooks:  // privacy: Home without any books on it
      state.settings.hideHomeBooks = !state.settings.hideHomeBooks;
      state.settings.save();
      buildCarousel(state);
      std::fprintf(stderr, "settings: books on Home %s\n", state.settings.hideHomeBooks ? "hidden" : "shown");
      break;
    case SetHomeBackground:
      state.settings.homeBackground = (state.settings.homeBackground + 1) % 4;  // cover, random, chosen, none
      state.settings.save();
      break;
    case SetHomePicture:
      state.pictureList = cindro3::picturesIn(state.pictureFolders);
      state.listPage = 0;
      go(state, Page::Pictures);
      return;
    case SetSleepScreen:
      state.settings.sleepScreen = (state.settings.sleepScreen + 1) % 3;  // blank, generated art, random picture
      state.settings.save();
      break;
    case SetTextSmaller:
    case SetTextBigger: {
      const int to = cindro3::UiFonts::clampSize(state.settings.uiTextSize + (event.value == SetTextBigger ? 1 : -1));
      if (to != state.settings.uiTextSize) setTextSize(state, to);
      return;
    }
    case SetTextSize:
      return;
    case SetPinLock:  // as AvesO3: no PIN yet sets one; otherwise the PIN turns it on or off
    case SetChangePin: {
      const bool hasPin = !state.settings.pinHash.empty();
      const bool verify = static_cast<SettingRow>(event.value) == SetPinLock && hasPin;
      state.pin.start(verify ? cindro3::PinEntry::Mode::Verify : cindro3::PinEntry::Mode::Setup, hasPin);
      state.pinDeletePath.clear();
      state.pinReturn = Page::Settings;
      state.pinFromWake = false;
      go(state, Page::PinLock);
      return;
    }
    case SetHomeScreen:
      state.settings.homeTheme = state.settings.homeTheme == "list" ? "carousel" : "list";
      state.settings.save();
      break;
    case SetNightMode:
      // As the reader pane's tile: the whole screen inverts, with a full refresh so no ghost stays.
      state.settings.nightMode = !state.settings.nightMode;
      state.panel->setInverted(state.settings.nightMode);
      state.settings.save();
      state.app->invalidate(ui::RefreshHint::Full);
      return;
  }
  state.app->invalidate(ui::RefreshHint::Fast);
}

// --- Navigation --------------------------------------------------------------------------------

void noticeScreen(App::ScreenType& screen, void* user);
void pinScreen(App::ScreenType& screen, void* user);
void goToPercentScreen(App::ScreenType& screen, void* user);
void linkBack(State& state);

App::ScreenFn screenFor(Page page) {
  switch (page) {
    case Page::Fonts: return fontsScreen;
    case Page::Library: return libraryScreen;
    case Page::Reader: return readerScreen;
    case Page::Bookmarks: return bookmarksScreen;
    case Page::AllBookmarks: return allBookmarksScreen;
    case Page::Ao3Library: return ao3LibraryScreen;
    case Page::Ao3Indexing: return ao3IndexingScreen;
    case Page::Settings: return settingsScreen;
    case Page::Ao3Filter: return ao3FilterScreen;
    case Page::Ao3Pick: return ao3PickScreen;
    case Page::Ao3Letters: return ao3LettersScreen;
    case Page::Ao3StatusFilter: return ao3StatusFilterScreen;
    case Page::Keyboard: return keyboardScreen;
    case Page::Ao3Book: return ao3BookScreen;
    case Page::Ao3BookStatus: return ao3BookStatusScreen;
    case Page::Notice: return noticeScreen;
    case Page::Dashboard: return dashboardScreen;
    case Page::EndOfBook: return endOfBookScreen;
    case Page::Series: return seriesScreen;
    case Page::GoToPercent: return goToPercentScreen;
    case Page::StatusBar: return statusBarScreen;
    case Page::Pictures: return picturesScreen;
    case Page::Ao3Qr: return ao3QrScreen;
    case Page::WebLink: return webLinkScreen;
    case Page::PictureView: return pictureViewScreen;
    case Page::FolderPicker: return folderPickerScreen;
    case Page::PinLock: return pinScreen;
    case Page::Opening: return openingScreen;
    case Page::Home: break;
  }
  return homeScreen;
}

const char* pageName(Page page) {
  switch (page) {
    case Page::Fonts: return "fonts";
    case Page::Library: return "library";
    case Page::Reader: return "reader";
    case Page::Settings: return "settings";
    case Page::Ao3Library: return "ao3";
    case Page::Dashboard: return "dashboard";
    default: return "home";
  }
}

void setReaderPanel(State& state, int panel);

// The open book's table of contents (the Contents screen and the reader menu's Contents panel).
void buildToc(State& state) {
  state.toc.clear();
  const int n = state.reader->isOpen() ? state.reader->tocCount() : 0;
  for (int i = 0; i < n; ++i) {
    TocRow row;
    if (state.reader->tocEntry(i, &row.title, &row.chapter, &row.depth)) state.toc.push_back(row);
  }
}

// Turns the whole screen (drawing, touches, layout) to orientation `o` (rotation.h).
void setScreenOrientation(State& state, int o) {
  if (o == state.orientation) return;
  state.orientation = o;
  state.target->setOrientation(cindro3::uiOrientation(o));
  const ui::DeviceContext device = state.target->deviceContext();
  state.app->setDevice(device);
  state.paneApp->setDevice(device);
  state.menuApp->setDevice(device);
  if (state.rotateTouch) state.rotateTouch(o);
  measureLayout(state);
  std::memset(state.panel->buffer(), 0xFF, static_cast<size_t>(state.panel->rowBytes()) * state.panel->height());
  state.fullRefreshNext = true;
  std::fprintf(stderr, "reader: orientation %d (%d x %d)\n", o, viewW(state), viewH(state));
}

// The reader is shown in your reading orientation; every other screen stays upright.
void applyOrientation(State& state) {
  const int o = state.page == Page::Reader ? state.settings.readerOrientation : 0;
  if (o == state.orientation) return;
  setScreenOrientation(state, o);
  if (state.page == Page::Reader && state.reader->isOpen()) {
    applyReaderStyle(state);  // the page is a new shape: lay the book out again, same place
    saveProgress(state);
  }
  if (state.menuOpen) setReaderPanel(state, state.readerPanel);  // the menu re-measures in the new shape
  state.app->invalidate(ui::RefreshHint::Full);
}

// Shows `page`. Every new screen gets a full refresh, so nothing of the last one stays behind.
void go(State& state, Page page) {
  state.confirmOpen = false;  // any pending delete dialog is dismissed when the screen changes
  if (page != Page::Ao3Library) state.ao3SortOpen = state.ao3PaneOpen = false;  // and the library's pane / drop-down
  if (page == Page::Home) {
    buildCarousel(state);
    if ((state.page != Page::Home || state.homeBgKey.empty()) && state.settings.homeBackground == 1) {  // a new one each visit
      const std::vector<std::string> pics = cindro3::picturesIn(state.pictureFolders);
      state.homeRandomPick = pics.empty() ? std::string() : pics[static_cast<size_t>(std::rand()) % pics.size()];
      state.homeArtSeed = static_cast<uint32_t>(std::rand());
    }
  }
  if (page == Page::Library) {
    state.listNote.clear();
    if (state.page != Page::Library) state.listPage = state.settings.libraryPage;
  }
  if (page == Page::Bookmarks) state.listPage = 0;
  if (page == Page::AllBookmarks) {
    buildAllBookmarks(state);
    state.listPage = 0;
  }
  if (page == Page::Dashboard) {
    if (state.page != Page::Dashboard && state.page != Page::Ao3Book && state.page != Page::Ao3BookStatus &&
        state.page != Page::Opening && state.page != Page::Reader)
      state.dashTab = -1;  // from Home: the first tab with something on it
    buildDashboard(state);
  }
  if (page == Page::Ao3Library) {
    ensureAo3(state);
    ao3Rebuild(state);  // (it opens where you were: the screen keeps ao3Scroll in range)
  }
  state.page = page;
  applyOrientation(state);  // the reader in your reading orientation; everything else upright
  state.app->setScreen(screenFor(page), &state, ui::RefreshHint::Full);
  state.app->invalidate(ui::RefreshHint::Full);
  // Only main screens are a place to reopen the app on (not sub-screens, dialogs or progress).
  if (page == Page::Home || page == Page::Fonts || page == Page::Library || page == Page::Reader ||
      page == Page::Settings || page == Page::Ao3Library || page == Page::Dashboard) {
    state.settings.screen = pageName(page);
    state.settings.save();
  }
}

void openFolder(State& state, const std::string& path) {
  state.folder.open(path);
  state.settings.libraryFolder = path == state.booksRoot ? "" : path.substr(state.booksRoot.size() + 1);
  state.settings.libraryPage = state.listPage = 0;
  state.settings.save();
}

// Opens a book where it was left (the "Opening..." screen is already showing).
// A book the reader couldn't open: say so plainly (not a silent jump back, which looks like a bug),
// note it in the failures log, and take it out of the AO3 Library. The file stays on the Kindle.
void bookWontOpen(State& state, const std::string& path, const std::string& why) {
  ensureAo3(state);
  state.ao3.noteUnopenable(path, why.empty() ? std::string("unknown problem") : why);
  state.ao3.save();
  ao3Rebuild(state);
  const size_t slash = path.rfind('/');
  state.noticeTitle = "Couldn't open this book";
  std::string reason = why.empty() ? std::string("The reason isn't known.") : why;
  if (reason.back() != '.') reason += '.';
  state.noticeText = "\"" + path.substr(slash == std::string::npos ? 0 : slash + 1) + "\" couldn't be opened. " + reason +
                     " It's been taken out of the AO3 Library and noted in cindro3/ao3/failures.log. "
                     "The file is still on your Kindle.";
  std::fprintf(stderr, "reader: a book couldn't be opened; noted and taken out of the AO3 Library\n");
  go(state, Page::Notice);
}

// PIN Lock's screen, laid out like the Kindle's own passcode screen: a padlock, what to do ("Enter
// PIN"), a dot for each digit, and a small phone-style number pad: 1-9, then Exit (or Cancel) / 0 /
// delete. Sized from the screen, so the keys are a comfortable fingertip on any Kindle.
void pinScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  const int W = viewW(state), H = viewH(state);
  // Sized from the screen, not the menus' unit: a key is 1/16 of the height (about 9 mm on a
  // Paperwhite: small, so the pad is hard to read over your shoulder, but still a fingertip);
  // everything else in proportion (u = one "keypad pixel").
  const double u = kPinKeyFraction * H / 62.0;
  const auto K = [u](double x) { return static_cast<int>(x * u + 0.5); };
  t.fill(ui::Rect{0, 0, static_cast<int16_t>(W), static_cast<int16_t>(H)}, ui::Paint::solid(ui::Color::White));
  // A digit's dot in pixel art, 5 x 5 blocks centred on (x, y): solid once typed, an outline while
  // empty; the corners are left out, so it reads as a round pixel dot.
  const auto pixelDot = [&](int x, int y, int b, bool filled) {
    static const char* const kFilled[5] = {".###.", "#####", "#####", "#####", ".###."};
    static const char* const kEmpty[5] = {".###.", "#...#", "#...#", "#...#", ".###."};
    const char* const* rows = filled ? kFilled : kEmpty;
    for (int r = 0; r < 5; ++r)
      for (int c = 0; c < 5; ++c)
        if (rows[r][c] == '#')
          t.fill(ui::Rect{static_cast<int16_t>(x - 5 * b / 2 + c * b), static_cast<int16_t>(y - 5 * b / 2 + r * b),
                          static_cast<int16_t>(b), static_cast<int16_t>(b)},
                 ui::Paint::solid(ui::Color::Black));
  };
  // The pad: three eighths of the width (narrow keys, for privacy), near the bottom (where the
  // thumbs are).
  const int gap = K(10), keyH = K(62);
  const int keyW = (W * 3 / 8 - 2 * gap) / 3, padW = 3 * keyW + 2 * gap, padH = 4 * keyH + 3 * gap;
  const int padX = (W - padW) / 2, padY = H - K(56) - padH;
  for (int i = 0; i < 12; ++i) {
    const ui::Rect key{static_cast<int16_t>(padX + (i % 3) * (keyW + gap)), static_cast<int16_t>(padY + (i / 3) * (keyH + gap)),
                       static_cast<int16_t>(keyW), static_cast<int16_t>(keyH)};
    if (i == 9) {  // bottom left: leave (unlocking: Exit closes the app; otherwise: Back)
      const char* leave = state.pin.mode == cindro3::PinEntry::Mode::Unlock ? "Exit" : "Back";
      if (t.measureText(ui::FONT_SLOT_SMALL, leave, textStyle(ui::FONT_SLOT_SMALL)).width <= key.width)
        labelIn(t, key, leave, ui::FONT_SLOT_BODY, ui::TextAlign::Center);
      else  // (it has no box, so big text can use the gaps beside it too)
        textIn(t, ui::Rect{static_cast<int16_t>(key.x - gap), key.y, static_cast<int16_t>(key.width + 2 * gap), key.height}, leave,
               ui::FONT_SLOT_SMALL, ui::TextAlign::Center);
      screen.frame().hit(key, ActionPinKey, kPinLeave);
    } else if (i == 11) {
      const int16_t s = static_cast<int16_t>(key.height * 3 / 4);
      cindro3::drawIcon(t, cindro3::IconId::Delete, static_cast<int16_t>(key.x + (key.width - s) / 2),
                        static_cast<int16_t>(key.y + (key.height - s) / 2), s);
      screen.frame().hit(key, ActionPinKey, kPinDelete);
    } else {
      const int digit = i == 10 ? 0 : i + 1;
      const int iconPx = std::max(1, (key.height * 3 / 4 + 5) / 16);  // the delete key's icon pixel, so the keys match it
      outlineBox(t, key, false, static_cast<int16_t>(iconPx), 2 * iconPx);
      const char label[2] = {static_cast<char>('0' + digit), 0};
      textIn(t, key, label, kKeypadSlot, ui::TextAlign::Center);
      screen.frame().hit(key, ActionPinKey, static_cast<int16_t>(digit));
    }
  }
  // Above it, centred in the space left: the padlock, the message, the dots.
  const int lockH = K(64), titleH = t.lineHeight(ui::FONT_SLOT_TITLE);
  const int dotB = std::max(1, (lockH + 5) / 16), dotR = 5 * dotB / 2;  // dot blocks = the padlock's pixels
  const int stackH = lockH + K(22) + titleH + K(30) + 2 * dotR;
  int y = std::max<int>(K(20), (padY - stackH) / 2);
  const int cx = W / 2;
  cindro3::drawIcon(t, cindro3::IconId::Padlock, static_cast<int16_t>(cx - lockH / 2), static_cast<int16_t>(y),
                    static_cast<int16_t>(lockH));  // pixel art, with a heart for a keyhole
  y += lockH + K(22);
  textIn(t, ui::Rect{0, static_cast<int16_t>(y), static_cast<int16_t>(W), static_cast<int16_t>(titleH)}, state.pin.message,
         ui::FONT_SLOT_TITLE, ui::TextAlign::Center);
  y += titleH + K(30) + dotR;
  for (int i = 0; i < static_cast<int>(cindro3::PinEntry::kLength); ++i) {
    const int x = cx + (2 * i - 3) * K(17);
    pixelDot(x, y, dotB, i < static_cast<int>(state.pin.digits.size()));
  }
}

// Screens with a Back button (or Cancel / OK doing Back), where an edge swipe does Back too. Not
// the home screen, the page of a book (its swipes turn pages), "Opening..." or the PIN pad.
bool hasBackButton(Page page) {
  return page != Page::Home && page != Page::Reader && page != Page::Opening && page != Page::PinLock;
}
// A swipe that starts at the left edge (the left tenth) going right, or at the bottom edge (the
// bottom twelfth, about 12 mm on a Paperwhite) going up.
bool fromLeftEdge(const ui::InputSnapshot& snap, cindro3::GestureClassifier& gestures, int screenW) {
  return snap.swipeRight && gestures.swipeStartX() >= 0 && gestures.swipeStartX() < screenW / 10;
}
bool fromBottomEdge(const ui::InputSnapshot& snap, cindro3::GestureClassifier& gestures, int screenH) {
  return snap.next && gestures.swipeStartY() >= screenH - screenH / 12;
}

// Asks for the PIN before anything else shows (on starting, and on waking). Where you were comes
// back once it's right.
void lockApp(State& state, bool fromWake, uint32_t now) {
  if (!(state.page == Page::PinLock && state.pin.mode == cindro3::PinEntry::Mode::Unlock))
    state.pinReturn = state.page == Page::PinLock ? Page::Settings : state.page;  // (setting a PIN: back to Settings)
  state.paneOpen = state.menuOpen = false;
  state.pin.start(cindro3::PinEntry::Mode::Unlock, true);
  state.pinDeletePath.clear();  // a delete waiting for its PIN is dropped (the book is kept)
  state.pinFromWake = fromWake;
  state.pinIdleUntil = now + kPinIdleMs;
  cleanTwice(state);  // no ghost of the sleep screen behind the pad
  go(state, Page::PinLock);
  std::fprintf(stderr, "pin: locked, asking for the PIN\n");
}

void handlePinKey(const ui::ActionEvent& event, void* user) {
  auto& state = *static_cast<State*>(user);
  using Mode = cindro3::PinEntry::Mode;
  using Result = cindro3::PinEntry::Result;
  if (event.value == kPinDelete) {
    state.pin.backspace();
  } else if (event.value == kPinLeave) {
    if (!state.pinDeletePath.empty()) std::fprintf(stderr, "pin: delete cancelled, the book is kept\n");
    state.pinDeletePath.clear();
    if (state.pin.mode == Mode::Unlock) state.exit = true;  // locked: the only way out is closing the app
    else go(state, state.pinReturn);
    return;
  } else if (event.value >= 0 && event.value <= 9) {
    std::string salt, hash;
    const Result r = state.pin.press(static_cast<char>('0' + event.value), state.settings.pinSalt, state.settings.pinHash,
                                     &salt, &hash);
    if (r == Result::Unlocked) {
      std::fprintf(stderr, "pin: unlocked\n");
      state.pinFromWake = false;
      cleanTwice(state);  // no ghost of the PIN pad
      go(state, state.pinReturn);
      return;
    }
    if (r == Result::Verified && !state.pinDeletePath.empty()) {  // the PIN for deleting a book
      const std::string book = state.pinDeletePath;
      state.pinDeletePath.clear();
      std::fprintf(stderr, "pin: right PIN, deleting the book\n");
      wipeBook(state, book);
      cleanTwice(state);  // no ghost of the PIN pad
      go(state, state.pinReturn);
      return;
    }
    if (r == Result::Verified) {  // PIN Lock turned on or off
      state.settings.pinLock = !state.settings.pinLock;
      state.settings.save();
      std::fprintf(stderr, "pin: PIN Lock %s\n", state.settings.pinLock ? "on" : "off");
      go(state, state.pinReturn);
      return;
    }
    if (r == Result::Saved) {  // as AvesO3: a new PIN turns the lock on
      state.settings.pinSalt = salt;
      state.settings.pinHash = hash;
      state.settings.pinLock = true;
      state.settings.save();
      std::fprintf(stderr, "pin: a new PIN is set; PIN Lock on\n");
      go(state, state.pinReturn);
      return;
    }
    if (state.pin.wrong && state.pin.digits.empty()) std::fprintf(stderr, "pin: %s\n", state.pin.message);
  }
  state.app->invalidate(ui::RefreshHint::Fast);
}

void noticeScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  headerAndMargins(screen, state.noticeTitle.c_str());
  pixelButton(screen, "OK", ActionNoticeOk, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(20));
  ui::TextStyle st = textStyle(ui::FONT_SLOT_BODY);
  st.maxLines = 12;
  const ui::Rect body = screen.body();
  screen.target().text(ui::Rect{body.x, body.y, body.width, static_cast<int16_t>(body.height / 2)}, state.noticeText.c_str(), st);
}

void openBook(State& state, const std::string& path) {
  std::string why;
  cindro3::Reader& reader = *state.reader;
  if (!reader.open(path, state.dataDir, &why)) {
    std::fprintf(stderr, "reader: can't open a book: %s\n", reader.problem().c_str());
    bookWontOpen(state, path, why.empty() ? reader.problem() : why);
    return;
  }
  applyReaderStyle(state);
  adoptRecordOfUpdatedBook(state, path);
  const cindro3::BookProgress progress = progressOf(state, path);
  // Normally resume where we left off; when opened from a bookmark, land on the bookmark instead.
  const cindro3::ReadingPosition target =
      state.hasOpenAt ? state.openAt : cindro3::ReadingPosition{progress.chapter, progress.character};
  state.hasOpenAt = false;
  if (!reader.goTo(target)) {
    std::fprintf(stderr, "reader: no pages (%s)\n", reader.problem().c_str());
    const std::string problem = reader.problem();
    reader.close();
    bookWontOpen(state, path, "no pages that can be shown" + (problem.empty() ? std::string() : ": " + problem));
    return;
  }
  if (path != state.manualPath) {  // the manual isn't one of your books: not in Recents or reopened
    state.settings.lastBook = path;
    // Books whose files are gone (deleted outside CindrO3) don't use up places in the history.
    auto& recent = state.settings.recent;
    recent.erase(std::remove_if(recent.begin(), recent.end(), [](const std::string& p) { return !fileExists(p); }), recent.end());
    state.settings.touchRecent(path);
    state.carouselAt = 0;  // the carousel's order just changed: Home starts from its front again
  }
  state.linkBack.clear();
  ensureAo3(state);
  // A book opened before it was indexed (found in the File Browser, or copied on since the last
  // pass) is indexed now, so the AO3 Library lists it. (Mid-pass, the pass gets to it.)
  if (path != state.manualPath && !state.ao3.find(path) && !state.ao3.busy()) {
    state.ao3.reindex(path);
    state.ao3.save();
    ao3Rebuild(state);
    std::fprintf(stderr, "ao3: indexed a book on opening it\n");
  }
  // As on AvesO3, opening an unread fic makes it Reading.
  if (cindro3::Ao3Entry* e = state.ao3.find(path)) {
    if (e->status == cindro3::kUnread) {  // any book the AO3 Library lists
      e->status = cindro3::kReading;
      state.ao3.saveMarks();
    }
  }
  state.bookmarks = cindro3::loadBookmarks(bookProgressPath(state, path));
  state.pagesSinceFull = 0;
  saveProgress(state);
  go(state, Page::Reader);
}

void startOpening(State& state, const std::string& path) {
  // Where it was opened from, for the swipe back from page one (Reader / Opening: keep the last).
  if (state.page != Page::Reader && state.page != Page::Opening) state.readerReturn = state.page;
  state.pendingOpen = path;
  go(state, Page::Opening);
}

void pickEntry(State& state, int index) {
  const std::vector<cindro3::LibraryEntry>& items = state.folder.entries();
  if (index < 0 || index >= static_cast<int>(items.size())) return;
  const cindro3::LibraryEntry entry = items[static_cast<size_t>(index)];
  if (entry.folder) {
    openFolder(state, entry.path);
    go(state, Page::Library);
  } else {
    startOpening(state, entry.path);
  }
}

void back(State& state) {
  if (state.confirmOpen) {  // Back while the delete dialog is up just closes it (like No)
    state.confirmOpen = false;
    state.confirmBookmark = -1;
    state.app->clearTapFlash();  // otherwise Back stays drawn pressed until the next repaint
    state.app->invalidate(ui::RefreshHint::Full);
    return;
  }
  switch (state.page) {
    case Page::Library:
      if (state.folder.path() != state.booksRoot) {
        openFolder(state, state.folder.path().substr(0, state.folder.path().rfind('/')));
        go(state, Page::Library);
        return;
      }
      go(state, Page::Ao3Library);  // the File Browser lives in the AO3 Library
      return;
    case Page::Fonts:
      if (state.fontsFromSettings) go(state, Page::Settings);
      else go(state, state.fontsFor == FontsFor::Reading && state.reader->isOpen() ? Page::Reader : Page::Home);
      return;
    case Page::Bookmarks:
      go(state, state.reader->isOpen() ? Page::Reader : Page::Home);
      return;
    case Page::Ao3Indexing:
      state.ao3.stop();
      state.ao3.save();
      go(state, Page::Ao3Library);
      return;
    case Page::Ao3Library:
      state.ao3PaneOpen = false;
      if (state.ao3SortOpen) {
        state.ao3SortOpen = false;
        state.app->invalidate(ui::RefreshHint::Full);
        return;
      }
      if (!state.ao3History.empty()) {  // back to the list before the last fandom / tag tap
        state.ao3Filter = state.ao3History.back().first;
        state.ao3Scroll = state.ao3History.back().second;
        state.ao3History.pop_back();
        state.ao3Filter.save(state.ao3.viewPath());
        ao3Rebuild(state);
        std::fprintf(stderr, "ao3: back to the previous list: %zu books\n", state.ao3Rows.size());
        state.app->invalidate(ui::RefreshHint::Full);
        return;
      }
      go(state, Page::Home);
      return;
    case Page::Ao3Filter:  // leaves the library as it was (nothing applied)
      go(state, Page::Ao3Library);
      return;
    case Page::Ao3Book:
      go(state, state.ao3BookReturn);
      return;
    case Page::Ao3Pick:
    case Page::Ao3Letters:
    case Page::Ao3StatusFilter:
    case Page::Keyboard:  // Cancel: the text stays as it was
      go(state, Page::Ao3Filter);
      return;
    case Page::Ao3BookStatus:
      go(state, Page::Ao3Book);
      return;
    case Page::EndOfBook:
      go(state, Page::Reader);  // the last page again
      return;
    case Page::Series:
      go(state, state.seriesReturn);
      return;
    case Page::Ao3Qr:
      go(state, Page::Ao3Book);
      return;
    case Page::FolderPicker:
      if (state.folderPickPath.size() > state.indexRoot.size()) {  // Back goes up a folder first
        state.folderPickPath = state.folderPickPath.substr(0, state.folderPickPath.rfind('/'));
        state.listPage = 0;
        state.app->invalidate(ui::RefreshHint::Fast);
      } else {
        go(state, Page::Settings);
      }
      return;
    case Page::WebLink:
    case Page::PictureView:
      go(state, state.reader->isOpen() ? Page::Reader : Page::Home);
      return;
    case Page::GoToPercent:
      go(state, Page::Reader);
      return;
    case Page::StatusBar:
    case Page::Pictures:
      go(state, Page::Settings);
      return;
    case Page::Notice:
      go(state, state.readerReturn == Page::Reader ? Page::Home : state.readerReturn);
      return;
    case Page::PinLock:  // setting a PIN: Cancel. Locked: no way past but the PIN.
      if (state.pin.mode != cindro3::PinEntry::Mode::Unlock) go(state, state.pinReturn);
      return;
    default:
      go(state, Page::Home);
  }
}

// --- Theme -------------------------------------------------------------------------------------

// Lyra's look on any screen: a tall header with a 3 px rule, outlined rounded buttons that fill
// light gray when touched. Sizes are Lyra's metrics in design pixels, through P().
ui::ThemeTokens kindleTheme(ui::DisplayTarget& target) {
  const cindro3::Scale& s = cindro3::screenScale();
  ui::ThemeTokens t = ui::themeTokensForLineHeight(target.lineHeight(ui::FONT_SLOT_BODY));
  const int title = target.lineHeight(ui::FONT_SLOT_TITLE);
  const int small = target.lineHeight(ui::FONT_SLOT_SMALL);
  cindro3::textLines() = cindro3::TextLines{static_cast<int16_t>(small),
                                          static_cast<int16_t>(target.lineHeight(ui::FONT_SLOT_BODY)),
                                          static_cast<int16_t>(title)};
  t.spaceXs = P(2);
  t.spaceSm = P(4);
  t.spaceMd = P(8);
  t.spaceLg = P(16);
  t.headerHeight = static_cast<int16_t>(title + small + P(31));
  t.headerSidePadding = P(18);  // Lyra headerSidePadding
  t.headerUnderline = static_cast<uint8_t>(s.line(3));  // Lyra headerUnderlineSize
  t.rowHeight = cindro3::fitText(64, cindro3::textLines().body, 24);  // Lyra menuRowHeight, or taller for big text
  t.minTouchSize = t.rowHeight;
  t.listInset = P(20);  // Lyra contentSidePadding
  t.controlRadius = static_cast<uint8_t>(P(14));
  ui::BoxStyle normal;
  normal.border = ui::Paint::solid(ui::Color::Black);
  normal.borderWidth = static_cast<uint8_t>(s.line(1.5));
  normal.radius = static_cast<uint8_t>(P(6));  // Lyra cornerRadius
  t.button.normal = normal;
  ui::BoxStyle pressed = normal;
  pressed.background = ui::Paint::dither(ui::Color::LightGray);
  t.button.selected = pressed;
  t.button.active = pressed;
  t.button.focused = pressed;
  t.button.explicitlySet = true;
  return t;
}

void measureLayout(State& state) {
  // The AO3 square's letters: the small font scaled to its quarters (each 3/4 of a small line), so
  // they sit inside with room to spare at every interface text size.
  if (state.fonts) {
    state.fonts->useSmallPlain(*state.target, kSquareSlot, cindro3::UiFonts::kSmallPx * cindro3::UiFonts::textScale() * 0.8);
    // A wide font's "EPUB" (the longest thing written in a square) sets them smaller still.
    const int room = ao3SquareSize() - 2 * cindro3::screenScale().line(2) - P(4);
    const int epub = state.target->measureText(kSquareSlot, "EPUB", textStyle(kSquareSlot)).width;
    if (epub > room)
      state.fonts->useSmallPlain(*state.target, kSquareSlot,
                                 cindro3::UiFonts::kSmallPx * cindro3::UiFonts::textScale() * 0.8 * room / epub);
    state.fonts->useBoldAt(*state.target, kCardTitleSlot, cindro3::UiFonts::kSmallPx * cindro3::UiFonts::textScale());
    // The PIN pad's digits: sized to its keys (a share of the screen), not the interface text size.
    const int tall = std::max(state.panel->width(), state.panel->height());
    state.fonts->useBoldAt(*state.target, kKeypadSlot, tall * kPinKeyFraction * 0.5 / (P(100) / 100.0));
  }
  state.openBand = state.app->theme().headerHeight;
  state.paneBottom =
      cindro3::paneBottom(state.app->theme(), state.target->lineHeight(ui::FONT_SLOT_SMALL), state.hardware);
  state.menuTop = state.menuApp ? static_cast<int16_t>(viewH(state) - readerMenuHeight(state)) : 0;
}

// Remembers the brightness to come back to (the Kindle keeps the level itself, but not while the
// light is off). Saved when the pane closes and when the app closes.
void rememberLight(State& state) {
  const int level = state.light->brightness();
  if (level != state.settings.lightLevel) {
    state.settings.lightLevel = level;
    state.settings.save();
  }
}

// Uses the font picked on the Fonts screen, and remembers it.
void applyFont(State& state) {
  const int index = state.pickedFont;
  state.pickedFont = kNoPick;
  const auto& families = state.library->families();
  if (state.fontsFor == FontsFor::Reading) {
    state.settings.readerFont = index < 0 || index >= static_cast<int>(families.size())
                                    ? std::string()
                                    : families[static_cast<size_t>(index)].name;
    state.settings.save();
    std::fprintf(stderr, "fonts: reading in %s\n", readingFamily(state) ? readingFamily(state)->name.c_str() : "?");
    if (state.reader->isOpen()) {
      applyReaderStyle(state);
      saveProgress(state);
    }
    if (state.reader->isOpen() && !state.fontsFromSettings) {
      go(state, Page::Reader);
    } else {
      state.app->invalidate(ui::RefreshHint::Fast);
    }
    return;
  }
  bool ok = false;
  if (index < 0) {
    ok = state.fonts->installDefault(*state.target, state.fontDir);
    if (ok) state.settings.uiFont.clear();
  } else if (index < static_cast<int>(families.size())) {
    ok = state.fonts->installFamily(*state.target, families[static_cast<size_t>(index)]);
    if (ok) state.settings.uiFont = families[static_cast<size_t>(index)].name;
  }
  if (!ok) {
    std::snprintf(state.fontNote, sizeof(state.fontNote), "That font can't be used. Try another one.");
    state.app->invalidate(ui::RefreshHint::Fast);
    return;
  }
  state.fontNote[0] = '\0';
  std::fprintf(stderr, "fonts: now using %s\n", state.settings.uiFont.empty() ? "CindrO3's own" : state.settings.uiFont.c_str());
  state.settings.save();
  retheme(state);
}

// The reader menu: redraw the page under the open menu (every change shows at once), then the menu.
void refreshUnderMenu(State& state) {
  state.app->invalidate(ui::RefreshHint::Full);
  state.menuApp->invalidate(ui::RefreshHint::Full);
}

void setReaderPanel(State& state, int panel) {
  state.readerPanel = panel;
  state.panelPage = 0;
  state.menuTop = static_cast<int16_t>(viewH(state) - readerMenuHeight(state));
  refreshUnderMenu(state);  // a full refresh as the sheet changes size, so nothing ghosts
  cleanTwice(state);
}

// A text setting changed: save it and lay the book out again, live under the menu.
void applyTextChange(State& state) {
  state.settings.save();
  applyReaderStyle(state);
  saveProgress(state);
  refreshUnderMenu(state);
}

void handleMenuTool(const ui::ActionEvent& e, void* u) {
  auto& state = *static_cast<State*>(u);
  state.menuApp->clearTapFlash();
  if (e.value == 0 && state.readerPanel != PanelContents) {  // the chapters, from the one you're in
    buildToc(state);
    const int here = state.reader->position().chapter;
    state.tocPage = 0;
    state.readerPanel = PanelContents;  // (what readerPanelFit() measures)
    const int perPage = readerPanelFit(state).perPage;
    for (size_t i = 0; i < state.toc.size(); ++i)
      if (state.toc[i].chapter <= here) state.tocPage = static_cast<int>(i) / perPage;
    setReaderPanel(state, PanelContents);
    return;
  }
  const int panel = e.value == 0 ? PanelContents : e.value == 1 ? PanelText : PanelMore;
  setReaderPanel(state, state.readerPanel == panel ? PanelToolbar : panel);  // the open one again: back to the toolbar
}

void handleMenuToc(const ui::ActionEvent& e, void* u) {
  auto& state = *static_cast<State*>(u);
  if (e.value < 0 || e.value >= static_cast<int>(state.toc.size())) return;
  if (state.reader->goTo({state.toc[static_cast<size_t>(e.value)].chapter, 0})) saveProgress(state);
  state.closeMenu = true;  // to the chapter, with a full refresh
}

void handleMenuTocPage(const ui::ActionEvent& e, void* u) {
  auto& state = *static_cast<State*>(u);
  state.menuApp->clearTapFlash();
  (state.readerPanel == PanelContents ? state.tocPage : state.panelPage) += e.value;
  state.menuApp->invalidate(ui::RefreshHint::Fast);
}

void handleMenuChapter(const ui::ActionEvent& e, void* u) {
  auto& state = *static_cast<State*>(u);
  state.menuApp->clearTapFlash();
  if (e.value > 0 ? state.reader->nextChapter() : state.reader->previousChapter()) {
    saveProgress(state);
    refreshUnderMenu(state);
  }
}

void handleMenuScrub(const ui::ActionEvent& e, void* u) {
  auto& state = *static_cast<State*>(u);
  if (e.dragPermille < 0) return;
  state.pendingScrub = e.dragPermille;  // shown at once; the book jumps when the finger lifts
  state.menuApp->invalidate(ui::RefreshHint::Fast);
}

void handleMenuRow(const ui::ActionEvent& e, void* u) {
  auto& state = *static_cast<State*>(u);
  state.menuApp->clearTapFlash();
  switch (static_cast<ReaderRow>(e.value)) {
    case RowFont:
      state.closeMenu = true;
      openFonts(state, FontsFor::Reading, false);
      return;
    case RowBookmarks:
      state.closeMenu = true;
      go(state, Page::Bookmarks);
      return;
    case RowHyphenation:
      state.settings.readerHyphenation = state.settings.readerHyphenation ? 0 : 1;
      applyTextChange(state);
      return;
    case RowParagraphs:  // the book's own, or indented with no gaps (printed-book style)
      state.settings.readerBookStyle = state.settings.readerBookStyle ? 0 : 1;
      applyTextChange(state);
      return;
    case RowEmbedded:  // the chapters' own <style> blocks
      state.settings.readerEmbedded = state.settings.readerEmbedded ? 0 : 1;
      applyTextChange(state);
      return;
    case RowBookmarkToggle:
      toggleCurrentBookmark(state);
      // The first bookmark adds the Bookmarks row (the last one's end takes it away): the sheet grows or
      // shrinks with it, or its tool row would be pushed off the screen.
      state.menuTop = static_cast<int16_t>(viewH(state) - readerMenuHeight(state));
      cleanTwice(state);
      refreshUnderMenu(state);  // the corner tab appears or goes
      return;
    case RowNightMode:
      state.settings.nightMode = !state.settings.nightMode;
      state.panel->setInverted(state.settings.nightMode);
      state.settings.save();
      state.fullRefreshNext = true;
      refreshUnderMenu(state);
      return;
    case RowFrontlight:
      state.light->toggle();  // off remembers the level, on brings it back
      if (state.light->needsApply()) state.light->apply();
      state.menuApp->invalidate(ui::RefreshHint::Fast);
      return;
    case RowFileBrowser:
      state.closeMenu = true;
      go(state, Page::Library);
      return;
    case RowGoToPercent:
      state.closeMenu = true;
      state.pendingPercent = static_cast<int>(state.reader->progress() * 100 + 0.5);
      go(state, Page::GoToPercent);
      return;
    case RowLinkBack:
      linkBack(state);
      refreshUnderMenu(state);
      return;
    case RowHome:
      state.closeMenu = true;
      go(state, Page::Home);
      return;
    default:
      return;
  }
}

void applyOrientation(State& state);

void handleMenuStep(const ui::ActionEvent& e, void* u) {
  auto& state = *static_cast<State*>(u);
  state.menuApp->clearTapFlash();
  cindro3::Settings& s = state.settings;
  const int dir = e.value % 2 ? 1 : -1;
  const auto step = [&](int& value, int count) {
    const int to = std::max(0, std::min(count - 1, value + dir));
    const bool changed = to != value;
    value = to;
    return changed;
  };
  switch (static_cast<ReaderRow>(e.value / 2)) {
    case RowSize: {
      int index = textSizeIndex(s.readerSizePt);
      if (step(index, kTextSizeCount)) {
        s.readerSizePt = kTextSizes[index];
        applyTextChange(state);
      }
      return;
    }
    case RowSpacing:
      if (step(s.readerLineSpacing, 5)) applyTextChange(state);
      return;
    case RowMargins:
      if (step(s.readerMargins, 5)) applyTextChange(state);
      return;
    case RowAlign:
      if (step(s.readerAlign, 4)) applyTextChange(state);
      return;
    case RowParaSpacing:
      if (step(s.readerParaSpacing, 3)) applyTextChange(state);
      return;
    case RowImages:
      if (step(s.readerImages, 3)) applyTextChange(state);
      return;
    case RowOrientation:
      s.readerOrientation = (s.readerOrientation + dir + 4) % 4;  // round and round
      s.save();
      applyOrientation(state);
      return;
    case RowAutoTurn:
      if (step(state.autoTurn, kAutoTurnCount)) {
        state.lastAutoTurnMs = 0;
        state.menuApp->invalidate(ui::RefreshHint::Fast);
      }
      return;
    case RowStatus:
      if (cindro3::Ao3Entry* entry = state.ao3.find(state.reader->path())) {
        int status = entry->status == cindro3::kForLater ? cindro3::kUnread : entry->status;
        if (step(status, cindro3::kNewChapter + 1)) {
          entry->status = status;
          state.ao3.saveMarks();
          state.menuApp->invalidate(ui::RefreshHint::Fast);
        }
      }
      return;
    default:
      return;
  }
}

// The web address in a link's target, or "". The book engine joins every link onto the chapter's
// folder and folds its double slashes, so "https://ao3.org/x" arrives as "OEBPS/https:/ao3.org/x".
std::string webAddressIn(const std::string& target) {
  for (const char* scheme : {"https:/", "http:/"}) {
    const size_t at = target.find(scheme);
    if (at == std::string::npos) continue;
    std::string rest = target.substr(at + std::strlen(scheme));
    while (!rest.empty() && rest[0] == '/') rest.erase(0, 1);
    return rest.empty() ? std::string() : std::string(scheme) + "/" + rest;
  }
  return "";
}

// A picture from the book, full screen (a tap on it in the page). Turned with the reader; any tap
// goes back to the page.
void pictureViewScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  cindro3::Panel& panel = *state.panel;
  const int16_t W = viewW(state), H = viewH(state);
  bool drawn;
  if (state.orientation == 0) {
    drawn = state.reader->drawPictureFull(state.pictureIndex, panel.buffer(), W, H, static_cast<int16_t>(panel.rowBytes()));
  } else {
    const int16_t rb = static_cast<int16_t>((W + 7) / 8);
    state.rotatedPage.assign(static_cast<size_t>(rb) * H, 0xFF);
    drawn = state.reader->drawPictureFull(state.pictureIndex, state.rotatedPage.data(), W, H, rb);
    cindro3::blitRotated(state.orientation, state.rotatedPage.data(), W, H, panel.buffer(), panel.width(), panel.height());
  }
  if (!drawn) std::fprintf(stderr, "reader: the picture couldn't be drawn (%zu on the page)\n", state.reader->pictures().size());
  screen.frame().hit(ui::Rect{0, 0, W, H}, ActionBack);
}

// A folder as the picker and Settings show it: "Kindle" for the top of the drive, else its path
// from there ("Kindle › Fics › Finished").
std::string folderLabel(const State& state, const std::string& folder) {
  if (folder.size() <= state.indexRoot.size()) return "Kindle";
  std::string rest = folder.substr(state.indexRoot.size() + 1), out = "Kindle";
  size_t at = 0;
  while (at <= rest.size()) {
    const size_t slash = rest.find('/', at);
    out += " \xE2\x80\xBA " + rest.substr(at, slash == std::string::npos ? std::string::npos : slash - at);
    if (slash == std::string::npos) break;
    at = slash + 1;
  }
  return out;
}

// Settings > Library > AO3 Folder / Never Index: the folders in one folder of the Kindle. Tap a name
// to look inside, "‹ Up" (or Back) to go up. AO3 Folder: "Use This Folder" or "Whole Kindle". Never
// Index: tick the folders indexing should skip.
void folderPickerScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  const bool never = state.folderPickNever;
  headerAndMargins(screen, never ? "Never Index" : "AO3 Folder");
  if (never) {
    pixelButton(screen, "Done", ActionFolderUse, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  } else {
    pixelButton(screen, "Whole Kindle", ActionFolderWhole, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
    pixelButton(screen, "Use This Folder", ActionFolderUse, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  }
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  const std::string& here = state.folderPickPath;
  drawLine(screen, folderLabel(state, here).c_str(), ui::FONT_SLOT_SMALL);
  drawLine(screen, never ? "Tick the folders to skip. Tap a name to look inside."
                         : "Tap a name to look inside, then Use This Folder.",
           ui::FONT_SLOT_SMALL);
  // The subfolders (not hidden ones, readers' notes or, at the top, the Kindle's system folders).
  state.folderPickRows.clear();
  const bool top = here.size() <= state.indexRoot.size();
  if (DIR* d = opendir(here.c_str())) {
    while (dirent* entry = readdir(d)) {
      const std::string name = entry->d_name;
      if (name.empty() || name[0] == '.') continue;
      if (name.size() > 4 && name.compare(name.size() - 4, 4, ".sdr") == 0) continue;
      if (name == "System Volume Information" || name == "$RECYCLE.BIN") continue;
      if (top && cindro3::Ao3Library::isSystemFolder(name)) continue;
      const std::string path = here + "/" + name;
      struct stat st;
      if (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) state.folderPickRows.push_back(path);
    }
    closedir(d);
  }
  std::sort(state.folderPickRows.begin(), state.folderPickRows.end());
  const int16_t rowH = listRowHeight(), rule = cindro3::screenScale().line(1);
  if (!top) {  // up a folder
    const ui::Rect row = screen.takeTop(rowH);
    screen.frame().hit(row, ActionFolderRow, -1);
    textIn(t, row, "\xE2\x80\xB9 Up", ui::FONT_SLOT_BODY);
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
  }
  const int total = static_cast<int>(state.folderPickRows.size());
  if (total == 0) drawLine(screen, "No folders in here.", ui::FONT_SLOT_BODY);
  const int perPage = rowsPerPage(screen.body().height);
  state.listPages = std::max(1, (total + perPage - 1) / perPage);
  state.listPage = std::max(0, std::min(state.listPage, state.listPages - 1));
  for (int i = state.listPage * perPage; i < total && i < (state.listPage + 1) * perPage; ++i) {
    const std::string& path = state.folderPickRows[static_cast<size_t>(i)];
    const ui::Rect row = screen.takeTop(rowH);
    int16_t x = row.x;
    if (never) {  // the tick box: its own target, so a tap on the name still goes inside
      const int box = rowH * 3 / 5;
      const bool ticked = std::find(state.settings.neverIndex.begin(), state.settings.neverIndex.end(), path) !=
                          state.settings.neverIndex.end();
      tickBox(state, x, row.y + (rowH - box) / 2, box, ticked);
      screen.frame().hit(ui::Rect{row.x, row.y, static_cast<int16_t>(box + P(16)), rowH}, ActionFolderTick, static_cast<int16_t>(i));
      x = static_cast<int16_t>(x + box + P(16));
    }
    const int16_t icon = static_cast<int16_t>(rowH * 3 / 5);
    cindro3::drawIcon(t, cindro3::IconId::Folder, x, static_cast<int16_t>(row.y + (rowH - icon) / 2), icon);
    const ui::Rect name{static_cast<int16_t>(x + icon + P(10)), row.y, static_cast<int16_t>(row.x + row.width - x - icon - P(10)), rowH};
    textIn(t, name, path.substr(path.rfind('/') + 1), ui::FONT_SLOT_BODY);
    screen.frame().hit(ui::Rect{x, row.y, static_cast<int16_t>(row.x + row.width - x), rowH}, ActionFolderRow, static_cast<int16_t>(i));
    t.fill(ui::Rect{row.x, static_cast<int16_t>(row.y + rowH - rule), row.width, rule}, ui::Paint::solid(ui::Color::Black));
  }
}

// Footnotes and links in a book: follow one (remembering where you were), and come back.
bool followLinkAt(State& state, int x, int y) {
  const int slop = P(14);  // a fingertip is bigger than a note mark
  // The nearest link within reach, not the first: a contents page stacks its links a line apart,
  // so a tap's reach can touch the line above too.
  const cindro3::Reader::Link* best = nullptr;
  long bestDistance = 0;
  for (const cindro3::Reader::Link& l : state.reader->links()) {
    const int dx = x < l.x ? l.x - x : x > l.x + l.width ? x - (l.x + l.width) : 0;
    const int dy = y < l.y ? l.y - y : y > l.y + l.height ? y - (l.y + l.height) : 0;
    if (dx > slop || dy > slop) continue;
    const long distance = static_cast<long>(dx) * dx + static_cast<long>(dy) * dy;
    if (!best || distance < bestDistance) {
      best = &l;
      bestDistance = distance;
    }
  }
  if (best) {
    const cindro3::Reader::Link& l = *best;
    const cindro3::ReadingPosition here = state.reader->position();
    if (!state.reader->follow(l)) {  // not in the book: a web address gets a QR code, anything else stays
      std::string url = webAddressIn(l.target);
      if (url.empty()) return false;
      if (!l.fragment.empty()) url += "#" + l.fragment;
      state.webUrl = url;
      std::fprintf(stderr, "reader: a link to the web, shown as a QR code\n");
      go(state, Page::WebLink);
      return true;
    }
    if (state.linkBack.size() >= 16) state.linkBack.erase(state.linkBack.begin());
    state.linkBack.push_back(here);
    saveProgress(state);
    std::fprintf(stderr, "reader: followed a link (%zu to go back)\n", state.linkBack.size());
    state.app->invalidate(ui::RefreshHint::Full);
    return true;
  }
  return false;
}

void linkBack(State& state) {
  if (state.linkBack.empty()) return;
  const cindro3::ReadingPosition at = state.linkBack.back();
  state.linkBack.pop_back();
  if (state.reader->goTo(at)) saveProgress(state);
  std::fprintf(stderr, "reader: back from a link\n");
  state.app->invalidate(ui::RefreshHint::Full);
}

// The Go to % screen (AvesO3's EpubReaderPercentSelectionActivity): steps of 1 and 10, a track to
// tap or drag, then Go.
void goToPercentScreen(App::ScreenType& screen, void* user) {
  auto& state = *static_cast<State*>(user);
  ui::DisplayTarget& t = *state.target;
  headerAndMargins(screen, "Go to %");
  pixelButton(screen, "Cancel", ActionBack, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(9), ui::LayoutAnchor::Bottom);
  pixelButton(screen, "Go", ActionPercentGo, 0, ui::StateNormal, ui::LayoutAnchor::Bottom);
  screen.spacer(P(40));
  const int pct = std::max(0, std::min(100, state.pendingPercent));
  textIn(t, screen.takeTop(static_cast<int16_t>(cindro3::textLines().title * 2), P(30)), std::to_string(pct) + "%",
         ui::FONT_SLOT_TITLE, ui::TextAlign::Center);
  // The track: tap or drag anywhere along it.
  const ui::Rect band = screen.takeTop(P(64), P(30));
  const int16_t line = std::max<int16_t>(2, cindro3::screenScale().line(2)), knob = P(28);
  const int16_t y = static_cast<int16_t>(band.y + band.height / 2);
  t.fill(ui::Rect{band.x, static_cast<int16_t>(y - line / 2), band.width, line}, ui::Paint::solid(ui::Color::Black));
  const int16_t kx = static_cast<int16_t>(band.x + (band.width - 1) * pct / 100);
  t.fill(ui::Rect{static_cast<int16_t>(kx - knob / 2), static_cast<int16_t>(y - knob / 2), knob, knob},
         ui::Paint::solid(ui::Color::Black), static_cast<uint8_t>(knob / 2));
  screen.frame().hit(band, ActionPercentTrack, 0, ui::InputTouch | ui::InputDrag);
  // -10  -1  +1  +10
  const int16_t rowH = screen.theme().rowHeight, gap = P(12);
  const ui::Rect row = screen.takeTop(rowH);
  const int16_t w = static_cast<int16_t>((row.width - 3 * gap) / 4);
  const char* labels[] = {"\xE2\x88\x92" "10", "\xE2\x88\x92" "1", "+1", "+10"};
  const int16_t steps[] = {-10, -1, 1, 10};
  for (int i = 0; i < 4; ++i)
    boxButton(screen, t, ui::Rect{static_cast<int16_t>(row.x + (w + gap) * i), row.y, w, rowH}, labels[i], ActionPercentStep, steps[i]);
}

// Turns a page (forward or back). A full refresh every few pages clears e-ink ghosting.
long long steadyMs();

void turnPage(State& state, bool forward) {
  cindro3::Reader& reader = *state.reader;
  // Your reading speed (for time left): the time between page turns, ignoring very quick flicks and
  // breaks, as a running average. Saved now and then.
  const long long t = steadyMs();
  if (forward && state.lastTurnMs > 0) {
    const long long dt = t - state.lastTurnMs;
    if (dt >= 2000 && dt <= 5 * 60000) {
      int& avg = state.settings.readerMsPerPage;
      avg = avg <= 0 ? static_cast<int>(dt) : static_cast<int>(avg * 0.8 + dt * 0.2);
      if (++state.turnsSinceSave >= 10) {
        state.turnsSinceSave = 0;
        state.settings.save();
      }
    }
  }
  state.lastTurnMs = t;
  if (!(forward ? reader.next() : reader.previous())) {
    if (forward && reader.atEnd()) reachedEnd(state);  // past the last page
    return;
  }
  saveProgress(state);
  if (++state.pagesSinceFull >= kFullRefreshEvery) {
    state.pagesSinceFull = 0;
    state.app->invalidate(ui::RefreshHint::Full);
  } else {
    state.app->invalidate(ui::RefreshHint::Fast);
  }
}

// --- Host test scripts -------------------------------------------------------------------------

// --- Sleep and wake ---------------------------------------------------------------------------

// The Blank sleep screen's words, centred: "CindrO3", twice the title size, over "Kindles are for
// fanfics." (Meant as "Cindr♡3"; it's an O because the default pixel font has no ♡.) Only the app's
// name: nothing about what you were reading. Drawn on the screen only, not into the saved sleep
// background, so the wake scene is unchanged. The big title borrows the font-list preview slot (all
// eight slots are taken; that one is set again before every preview).
void drawSleepTitle(State& state) {
  ui::DisplayTarget& t = *state.target;
  const int W = state.panel->width(), H = state.panel->height();
  ui::FontId big = ui::FONT_SLOT_TITLE;
  if (state.fonts) {
    state.fonts->useBoldAt(t, kPreviewSlot, cindro3::UiFonts::kTitlePx * cindro3::UiFonts::textScale() * 2);
    big = kPreviewSlot;
  }
  const int lh = t.lineHeight(big), bh = t.lineHeight(ui::FONT_SLOT_BODY), lineGap = P(10);
  const int y = (H - (lh + lineGap + bh)) / 2;
  textIn(t, ui::Rect{0, static_cast<int16_t>(y), static_cast<int16_t>(W), static_cast<int16_t>(lh)}, "CindrO3", big,
         ui::TextAlign::Center);
  textIn(t, ui::Rect{0, static_cast<int16_t>(y + lh + lineGap), static_cast<int16_t>(W), static_cast<int16_t>(bh)},
         "Kindles are for fanfics.", ui::FONT_SLOT_BODY, ui::TextAlign::Center);
}

// The power button (or the sleep timer, or the cover): save the place, then replace the whole screen
// with the sleep background, with a full refresh, so nothing of the page stays visible while the
// Kindle sleeps (privacy). The background is blank for now; the sleep-image folder will feed it later.
void goToSleep(State& state, uint32_t now) {
  if (state.reader->isOpen()) saveProgress(state);
  setScreenOrientation(state, 0);  // the sleep and wake screens are always upright
  state.power = State::Power::Asleep;
  state.lockStartY = -1;
  state.asleepSince = state.lastStateCheck = now;
  const size_t bytes = static_cast<size_t>(state.panel->rowBytes()) * static_cast<size_t>(state.panel->height());
  state.sleepBackground.assign(bytes, 0xFF);  // blank (white; Night Mode shows it inverted, like everything)
  state.sleepBackgroundBlank = true;
  if (state.settings.sleepScreen != 0) {
    // Opt-in (blank is the private default): generated art, or a random picture from the sleep
    // folders (generated art when there are none). Nothing to do with what you're reading.
    const int W = state.panel->width(), H = state.panel->height();
    cindro3::Cover picture, filled;
    const std::vector<std::string> pics =
        state.settings.sleepScreen == 2 ? cindro3::picturesIn(state.pictureFolders) : std::vector<std::string>();
    if (pics.empty() || !cindro3::loadPicture(pics[static_cast<size_t>(std::rand()) % pics.size()], W, H, &picture)) {
      cindro3::CoverSeed seed;
      seed.style = seed.detail = static_cast<uint32_t>(std::rand());
      cindro3::generateCover(seed, W, H, &picture);
    }
    cropToFill(picture, W, H, &filled);
    cindro3::drawGray(state.sleepBackground.data(), W, H, state.panel->rowBytes(), filled, 0, 0);
    state.sleepBackgroundBlank = false;
    std::fprintf(stderr, "power: sleep screen %s\n", pics.empty() ? "generated art" : "a picture");
  }
#ifndef CINDRO3_KINDLE
  // Computer tests only (never in the Kindle build): pretend the sleep picture is solid black or busy
  // stripes, to check the wake slider's white border (CINDRO3_SLEEP_TEST=black|stripes).
  if (const char* test = std::getenv("CINDRO3_SLEEP_TEST")) {
    const std::string kind = test;
    for (size_t i = 0; i < bytes; ++i) {
      state.sleepBackground[i] = kind == "black" ? 0x00 : (i / static_cast<size_t>(state.panel->rowBytes()) / 6) % 2 ? 0x33 : 0xCC;
    }
    state.sleepBackgroundBlank = false;
  }
#endif
  std::copy(state.sleepBackground.begin(), state.sleepBackground.end(), state.panel->buffer());
  if (state.sleepBackgroundBlank) drawSleepTitle(state);  // Blank: just the app's name, centred
  state.panel->present(cindro3::Refresh::Full);
  std::fprintf(stderr, "power: asleep, screen blanked\n");
}

// The wake screen's pixel art (a design choice, 2026-11-25: every picture as whimsical pixel art, like the
// Favorite heart). Drawn on a coarse grid of `u`-sized blocks: '#' ink, 'o' paper, '+' grey (a
// checkerboard of blocks), '.' clear.
// A mildly ornate sword, point down: a pommel with a gem, a wrapped grip, a crossguard with curled
// ends and a gem, and a blade with a shaded fuller.
constexpr int kSwordRows = 52, kSwordGuardRow = 14, kSwordMidCol = 10;  // 21 blocks wide
constexpr const char* kSword[kSwordRows] = {
    ".........###.........",
    "........#ooo#........",
    ".......#oo#oo#.......",
    ".......#o###o#.......",
    ".......#oo#oo#.......",
    "........#ooo#........",
    ".........###.........",
    "........#####........",
    "........##oo#........",
    "........#oo##........",
    "........##oo#........",
    "........#oo##........",
    ".##.....#####.....##.",
    "#oo#####ooooo#####oo#",
    "#o#ooooooo#ooooooo#o#",
    ".#.######ooo######.#.",
    "........#####........",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    ".......#oo+oo#.......",
    "........#o+o#........",
    "........#o+o#........",
    ".........#+#.........",
    ".........#o#.........",
    "..........#..........",
};
// Twinkling stars: each swaps between big and small as the water flows.
constexpr const char* kTwinkleBig[7] = {"...#...", "...#...", "..#o#..", "##ooo##", "..#o#..", "...#...", "...#..."};
constexpr const char* kTwinkleSmall[7] = {".......", ".......", "...#...", "..#o#..", "...#...", ".......", "......."};

void drawBlocks(ui::DisplayTarget& t, const char* const* rows, int count, int x, int y, int u) {
  for (int r = 0; r < count; ++r)
    for (int c = 0; rows[r][c]; ++c) {
      const char ch = rows[r][c];
      if (ch == '.') continue;
      const bool ink = ch == '#' || (ch == '+' && (r + c) % 2 == 0);
      t.fill(ui::Rect{static_cast<int16_t>(x + c * u), static_cast<int16_t>(y + r * u), static_cast<int16_t>(u),
                      static_cast<int16_t>(u)},
             ui::Paint::solid(ink ? ui::Color::Black : ui::Color::White));
    }
}

// The wake slider, drawn over the sleep background by Raincloud's rule (outline.h): the UI on white,
// then the background around it with a 4-pixel white border. Compact, at the bottom edge where the
// swipe starts: "Swipe Up / Adventure Awaits" in the interface font; a crescent moon and stars fixed in
// the sky; and a sword standing in still water (its hilt above the surface, ripples around the
// blade). Swiping up pulls the sword out of the water (`rise`, 0 = resting .. 1 = the tip clears the
// surface, reached exactly when the swipe is long enough to unlock). Works like the Kindle's own.
void drawWakeScreen(State& state, double rise, int phase) {
  ui::DisplayTarget& t = *state.target;
  cindro3::Panel& panel = *state.panel;
  const int16_t W = static_cast<int16_t>(panel.width()), H = static_cast<int16_t>(panel.height());
  const ui::Color ink = ui::Color::Black, paper = ui::Color::White;
  t.fill(ui::Rect{0, 0, W, H}, ui::Paint::solid(paper));
  // One block of the pixel art: about 8 screen pixels on a Paperwhite. Everything sits on its grid.
  const int u = std::max<int>(2, P(6));
  const auto snap = [u](int v) { return v - ((v % u) + u) % u; };
  const auto block = [&](int x, int y, ui::Color c) {
    t.fill(ui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(u), static_cast<int16_t>(u)},
           ui::Paint::solid(c));
  };
  const int cx = snap(W / 2);
  const int horizon = snap(H - P(110));     // the water line, near the bottom edge where the thumb goes
  const int restGuard = snap(horizon - P(44));  // resting: the hilt and a hand's width of blade above water
  const int tipBelowGuard = (kSwordRows - 1 - kSwordGuardRow) * u;
  const int travel = restGuard + tipBelowGuard - (horizon - u);  // fully up: the tip just clears the water
  const double up = std::max(0.0, std::min(1.0, rise));
  const int guardY = snap(restGuard - static_cast<int>(up * travel));
  const int swordTopAtMost = restGuard - travel - kSwordGuardRow * u;  // the pommel, fully drawn
  // The sky: a blocky crescent moon off to one side (clear of the sword's path), outlined in ink and
  // pale inside like the other pictures, and twinkling stars.
  constexpr int kMoon = 14;  // blocks across
  const int r = kMoon * u / 2, moonX = snap(cx + P(170)), moonY = snap(swordTopAtMost + P(40));
  const auto inMoon = [](int gx, int gy) {
    if (gx < 0 || gy < 0 || gx >= kMoon || gy >= kMoon) return false;
    const double x = gx + 0.5 - kMoon / 2.0, y = gy + 0.5 - kMoon / 2.0, half = kMoon / 2.0;
    const double ix = x - kMoon * 0.32, iy = y + kMoon * 0.12;
    return x * x + y * y <= half * half && ix * ix + iy * iy > (half * 0.92) * (half * 0.92);
  };
  for (int gy = 0; gy < kMoon; ++gy)
    for (int gx = 0; gx < kMoon; ++gx) {
      if (!inMoon(gx, gy)) continue;
      const bool edge = !inMoon(gx - 1, gy) || !inMoon(gx + 1, gy) || !inMoon(gx, gy - 1) || !inMoon(gx, gy + 1);
      block(moonX - r + gx * u, moonY - r + gy * u, edge ? ink : paper);
    }
  const struct { int dx, dy; } stars[] = {{-P(170), -P(10)}, {-P(110), P(70)}, {P(110), P(90)}, {-P(60), -P(60)}};
  for (int i = 0; i < 4; ++i) {
    const bool big = (phase / 2 + i) % 3 != 0;  // each takes its turn to dim
    drawBlocks(t, big ? kTwinkleBig : kTwinkleSmall, 7, snap(cx + stars[i].dx) - 3 * u, snap(moonY + stars[i].dy) - 3 * u, u);
  }
  // The water's far ripples (behind the sword), the sword, the water hiding what's under the surface,
  // then the near ripples (in front of it).
  // The ripples flow the whole time: rings are born at the blade, drift outward a step each frame
  // (`phase`) and fade as they spread (solid, then a checker of blocks, then sparser); pulling the
  // sword out stirs the water, so they spread wider. Each ring is one block wide.
  constexpr int kRings = 3, kSteps = 4;  // rings on the water; frames for a ring to move one place out
  const double reach = P(186) + up * P(56), first = P(46);
  const auto ring = [&](int k, int half) {
    const double f = (k + static_cast<double>(phase % kSteps) / kSteps) / kRings;  // 0 = newborn .. 1 = edge
    const double rx = first + f * (reach - first), ry = rx * 17 / 100 + P(2);
    const int shade = f < 0.34 ? 0 : f < 0.67 ? 1 : 2;
    for (int y = snap(horizon - static_cast<int>(ry) - u); y <= horizon + ry + u; y += u) {
      const bool far = y + u / 2 <= horizon;
      if ((half == 1 && !far) || (half == 2 && far)) continue;
      for (int x = snap(cx - static_cast<int>(rx) - u); x <= cx + rx + u; x += u) {
        const double dx = x + u / 2.0 - cx, dy = y + u / 2.0 - horizon;
        const double ro = (dx * dx) / ((rx + u / 2.0) * (rx + u / 2.0)) + (dy * dy) / ((ry + u / 2.0) * (ry + u / 2.0));
        const double ri = (dx * dx) / ((rx - u / 2.0) * (rx - u / 2.0)) + (dy * dy) / ((ry - u / 2.0) * (ry - u / 2.0));
        if (ro > 1.0 || ri < 1.0) continue;
        const int gx = x / u, gy = y / u;
        if (shade == 1 && (gx & 1) && (gy & 1)) continue;
        if (shade == 2 && ((gx + gy) & 1)) continue;
        block(x, y, ink);
      }
    }
  };
  for (int k = 0; k < kRings; ++k) ring(k, 1);
  drawBlocks(t, kSword, kSwordRows, cx - kSwordMidCol * u, guardY - kSwordGuardRow * u, u);
  t.fill(ui::Rect{static_cast<int16_t>(cx - P(80)), static_cast<int16_t>(horizon + u), static_cast<int16_t>(2 * P(80)),
                  static_cast<int16_t>(H - horizon - u)},
         ui::Paint::solid(paper));
  for (int k = 0; k < kRings; ++k) ring(k, 2);
  // The words, centred above the sky, in the interface font.
  const int16_t titleH = static_cast<int16_t>(t.lineHeight(ui::FONT_SLOT_TITLE) + P(6));
  const int16_t bodyH = static_cast<int16_t>(t.lineHeight(ui::FONT_SLOT_BODY) + P(6));
  const int16_t textY = static_cast<int16_t>(std::min(swordTopAtMost, moonY - r) - P(40) - titleH - bodyH);
  textIn(t, ui::Rect{0, textY, W, titleH}, "Swipe Up", ui::FONT_SLOT_TITLE, ui::TextAlign::Center);
  textIn(t, ui::Rect{0, static_cast<int16_t>(textY + titleH), W, bodyH}, "Adventure Awaits", ui::FONT_SLOT_BODY,
         ui::TextAlign::Center);
  // Lay the sleep background back in around it (a white border keeps it visible on any picture).
  if (!state.sleepBackgroundBlank &&
      state.sleepBackground.size() == static_cast<size_t>(panel.rowBytes()) * static_cast<size_t>(H)) {
    cindro3::composeOutlined(panel.buffer(), state.sleepBackground.data(), W, H, panel.rowBytes(),
                            std::max<int>(4, P(3)));
  }
}

// The power service's state: "active" while awake (anything else — screenSaver, readyToSuspend,
// suspended — is asleep or falling asleep), "" if unreadable.
std::string powerState(State& state, bool host) {
  if (host) return state.simPowerd;
#ifdef CINDRO3_KINDLE
  return cindro3::powerdState();
#else
  return "";
#endif
}

// Waking (and unlocking): the wake screen must not blast light in a dark room. On a Kindle without a
// light sensor, put the light back at *your* brightness and warmth (the one set in the app), whatever
// the Kindle picked on waking. On one with a sensor, follow the Kindle — its auto-brightness may be on
// (dimming for the dark) — unless it would wake brighter than your setting. The PIN screen, when there
// is one, follows the same rule.
void keepYourLight(State& state, const char* when) {
  const int kindle = state.light->kindleLevel(), yours = state.light->wantedLevel();
  if (kindle == yours) return;  // nothing to fix
  if (state.light->hasLightSensor() && kindle >= 0 && kindle < yours) {
    std::fprintf(stderr, "light: %s, following the Kindle's %d (it has a light sensor; yours is %d)\n", when, kindle, yours);
    return;
  }
  state.light->reassert();
  std::fprintf(stderr, "light: %s, kept at your brightness %d (the Kindle had %d)\n", when, yours, kindle);
}

// Woken but not unlocked in time: back to sleep. Pressing the power button toggles, so it's only
// pressed if the Kindle is really awake.
void sleepAgain(State& state, uint32_t now, bool host) {
  goToSleep(state, now);
  const std::string ps = powerState(state, host);
  if (ps != "active") {  // asleep or falling asleep (or unknown): pressing would *wake* it
    std::fprintf(stderr, "power: already %s, not pressing the power button\n", ps.empty() ? "unknown" : ps.c_str());
  } else if (host) {
    std::fprintf(stderr, "power: pressing the power button (back to sleep)\n");
    state.simPowerd = "screenSaver";
  } else {
#ifdef CINDRO3_KINDLE
    cindro3::pressPowerButton();
#endif
  }
}

// Woken up: show the wake screen and wait (up to kWakeSwipeMs) for a swipe up from the bottom.
void showWakeScreen(State& state, cindro3::GestureClassifier& gestures, uint32_t now) {
  keepYourLight(state, "waking");
  state.lightRecheckAt = now + 800;  // the Kindle may set its own level a moment after waking
  if (state.settings.pinLock) {  // as the Kindle with a passcode: straight to the PIN, no swipe
    state.power = State::Power::Awake;
    gestures.cancel();
    lockApp(state, true, now);
    std::fprintf(stderr, "power: awake, asking for the PIN\n");
    return;
  }
  state.power = State::Power::Locked;
  state.lockUntil = now + kWakeSwipeMs;
  state.lockStartY = -1;
  gestures.cancel();  // nothing from before sleep carries over
  state.wakeDragY = -1;
  state.wakePhase = 0;
  state.wakeNextFrame = now + kWakeFlowMs;
  drawWakeScreen(state, 0.0, 0);
  state.panel->present(cindro3::Refresh::Full);
  std::fprintf(stderr, "power: awake, waiting for a swipe up\n");
}

// Milliseconds on a steady clock (for timing how long closing takes).
long long steadyMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

// Exit was tapped: answer at once with a goodbye page (a fast refresh), so it's clear the tap worked
// while the Kindle's own home screen starts up (that part takes a moment and is Amazon's).
void showClosing(State& state) {
  state.exitStartMs = steadyMs();
  ui::DisplayTarget& t = *state.target;
  const int16_t W = static_cast<int16_t>(state.panel->width()), H = static_cast<int16_t>(state.panel->height());
  t.fill(ui::Rect{0, 0, W, H}, ui::Paint::solid(ui::Color::White));
  const int16_t titleH = static_cast<int16_t>(t.lineHeight(ui::FONT_SLOT_TITLE) + P(8));
  textIn(t, ui::Rect{0, static_cast<int16_t>(H / 2 - titleH), W, titleH}, "Closing the book...", ui::FONT_SLOT_TITLE,
         ui::TextAlign::Center);
  state.panel->present(cindro3::Refresh::Fast);
  std::fprintf(stderr, "exit: closing\n");
}

#ifndef CINDRO3_KINDLE
// What the layout check calls the screen being drawn.
const char* layoutName(const State& state) {
  static const char* const kNames[] = {
      "Home", "Fonts", "File Browser", "Reader", "Bookmarks", "All Bookmarks", "AO3 Library", "Indexing", "Settings",
      "Sort & Filter", "Pick", "Letters", "Status Filter", "Keyboard", "Fic Menu", "Fic Status", "Notice", "Dashboard",
      "End of Book", "Series", "Go to %", "Status Bar", "Pictures", "AO3 QR", "Opening", "PIN", "Web Link", "Picture",
      "Folder Picker"};
  static_assert(sizeof(kNames) / sizeof(kNames[0]) == static_cast<size_t>(Page::FolderPicker) + 1, "a name for each Page");
  if (state.paneOpen) return "Pane";
  if (state.menuOpen) return state.readerPanel == PanelToolbar ? "Reader Menu" : state.readerPanel == PanelText ? "Reader Text" : "Reader More";
  if (state.confirmOpen) return "Delete?";
  if (state.page == Page::Ao3Library && state.ao3PaneOpen) return "Library Menu";
  if (state.page == Page::Ao3Library && state.ao3SortOpen) return "Library Sort";
  return kNames[static_cast<int>(state.page)];
}

// Plays one line of a host test script into the gesture classifier. "sleep" and "wake" pretend to be
// the Kindle's power service (power = 1 / 2); "wait MS" lets time pass with no touch.
// Places are screen pixels, or parts of the screen ("tap 50% 90%"); "press WORDS" and "longpress WORDS"
// touch the button (or anything else) that says so, wherever it is on this screen size.
bool playScriptLine(const std::string& line, cindro3::GestureClassifier& g, uint32_t& clock, int w, int h,
                    bool& releaseAfterPoll, int& power, const std::function<bool(const std::string&, int*, int*)>& find) {
  std::istringstream in(line);
  std::string cmd, arg;
  in >> cmd;
  int x = w / 2, y = h / 2;
  const auto place = [&](int& px, int& py) {  // two numbers, each with an optional % after it
    int v[2] = {px, py};
    for (int i = 0; i < 2; ++i) {
      std::string word;
      if (!(in >> word)) return false;
      v[i] = std::atoi(word.c_str());
      if (word.back() == '%') v[i] = v[i] * (i ? h - 1 : w - 1) / 100;
    }
    px = v[0];
    py = v[1];
    return true;
  };
  if (cmd == "press" || cmd == "longpress") {
    std::getline(in >> std::ws, arg);
    // ("press A | B": whichever is there, for a button that says less on a small screen.)
    const size_t bar = arg.find(" | ");
    if (!find(arg.substr(0, bar), &x, &y) && (bar == std::string::npos || !find(arg.substr(bar + 3), &x, &y))) {
      std::fprintf(stderr, "script: nothing on the screen says \"%s\"\n", arg.c_str());
      return false;
    }
    g.down(clock, x, y);
    clock += cmd == "press" ? 80 : 600;
    if (cmd == "press") g.up(clock);
    else releaseAfterPoll = true;
  } else if (cmd == "tap") {
    place(x, y);
    g.down(clock, x, y);
    clock += 80;
    g.up(clock);
  } else if (cmd == "hold") {
    // The finger stays down past the long-press time; the main loop sees it while still down
    // (as on the device), then the finger lifts.
    place(x, y);
    g.down(clock, x, y);
    clock += 600;
    releaseAfterPoll = true;
  } else if (cmd == "swipe") {
    in >> arg;
    place(x, y);  // optional start point: "swipe down 636 20" starts at the top edge
    const int d = 300;
    const int dx = arg == "left" ? -d : arg == "right" ? d : 0;
    const int dy = arg == "up" ? -d : arg == "down" ? d : 0;
    g.down(clock, x, y);
    clock += 150;
    g.move(x + dx, y + dy);
    g.up(clock);
  } else if (cmd == "down") {  // a finger held down (with "move" and "up": a drag over several turns)
    place(x, y);
    g.down(clock, x, y);
  } else if (cmd == "move") {
    place(x, y);
    clock += 100;
    g.move(x, y);
  } else if (cmd == "up") {
    clock += 50;
    g.up(clock);
  } else if (cmd == "sleep") {
    power = 1;
  } else if (cmd == "wake") {
    power = 2;
  } else if (cmd == "wakequiet") {  // the Kindle wakes but no wake event arrives (the bug this guards)
    power = 3;
  } else if (cmd == "settle") {  // the Kindle counts down into deep sleep (readyToSuspend), no event
    power = 5;
  } else if (cmd == "wakebright" || cmd == "wakesensor") {  // wake with the Kindle's light at N
    int level = 24;
    in >> level;
    power = cmd == "wakebright" ? 100 + level : 200 + level;
  } else if (cmd == "wait") {
    int ms = 0;
    in >> ms;
    clock += static_cast<uint32_t>(ms);
  }
  return true;
}
#endif

}  // namespace

int main(int argc, char** argv) {
  const bool host = argc >= 3 && std::strcmp(argv[1], "--host") == 0;
  std::unique_ptr<cindro3::Panel> panel;
  std::string error;
  if (host) {
    // A pretend screen; CINDRO3_SCREEN=WxH@DPI tries other Kindles (default: Paperwhite 2024).
    int w = 1272, h = 1696, dpi = 300;
    if (const char* screen = std::getenv("CINDRO3_SCREEN")) std::sscanf(screen, "%dx%d@%d", &w, &h, &dpi);
    panel = cindro3::openFilePanel(w, h, dpi, argv[2]);
  } else {
#ifdef CINDRO3_KINDLE
    panel = cindro3::openKindlePanel(&error);
#else
    error = "this build has no Kindle screen support; use --host OUT_PREFIX [SCRIPT]";
#endif
  }
  if (!panel) {
    std::fprintf(stderr, "cindro3: %s\n", error.c_str());
    return 1;
  }
  // Start-up, step by step, into cindro3.log (on the Kindle only): when a Kindle we've never tried
  // shows nothing, the last line says how far it got, and the first says what hardware it is.
  const long long startMs = steadyMs();
  auto startStep = [&](const char* what) {
    if (!host) std::fprintf(stderr, "start: %s (%lld ms)\n", what, steadyMs() - startMs);
  };
  if (!host) {
    std::fprintf(stderr, "start: %s\n", panel->describe().c_str());
    if (FILE* mem = std::fopen("/proc/meminfo", "r")) {  // its first line: MemTotal
      char line[128] = {};
      if (std::fgets(line, sizeof(line), mem)) std::fprintf(stderr, "start: %s", line);
      std::fclose(mem);
    }
  }

  std::memset(panel->buffer(), 0xFF, static_cast<size_t>(panel->rowBytes()) * panel->height());
#ifdef CINDRO3_KINDLE
  ui::DisplayTarget target(panel->buffer(), static_cast<int16_t>(panel->width()),
                           static_cast<int16_t>(panel->height()), static_cast<int16_t>(panel->rowBytes()));
#else  // the simulator's notes what it draws, to find what doesn't fit (layout_check.h)
  cindro3::CheckedTarget target(panel->buffer(), static_cast<int16_t>(panel->width()),
                                static_cast<int16_t>(panel->height()), static_cast<int16_t>(panel->rowBytes()));
  const bool checkLayouts = std::getenv("CINDRO3_CHECK_LAYOUT") != nullptr;
#endif
  // Everything is sized for this screen's dpi (scale.h).
  cindro3::screenScale() = cindro3::Scale(panel->dpi());
  const char* fontDirEnv = std::getenv("CINDRO3_FONTS");
  const std::string fontDir = fontDirEnv ? fontDirEnv : "fonts";
  cindro3::Settings settings;
  settings.load(host ? std::string(argv[2]) + "-settings.cfg" : cindro3::kindleSettingsPath());
  const std::string dataDir = host ? std::string(argv[2]) + "-data" : "/mnt/us/cindro3";
  const char* booksEnv = std::getenv("CINDRO3_BOOKS");
  const std::string booksRoot = host ? (booksEnv ? booksEnv : "out/books") : "/mnt/us/documents";

  // Every font on the Kindle (font_library.h). On a computer, CINDRO3_FONT_DIRS=dir1:dir2 stands in
  // for the Kindle's font folders.
  static cindro3::FontLibrary library;
  std::vector<cindro3::FontLibrary::Folder> folders;
  if (host) {
    folders.push_back({fontDir, "CindrO3", false});
    if (const char* dirs = std::getenv("CINDRO3_FONT_DIRS")) {
      std::stringstream list(dirs);
      std::string dir;
      while (std::getline(list, dir, ':')) {
        if (!dir.empty()) folders.push_back({dir, "Your Fonts", true});
      }
    }
  } else {
    folders = cindro3::FontLibrary::kindleFolders(fontDir);
  }
  startStep("fonts");
  library.scan(folders);
  std::fprintf(stderr, "fonts: %zu families (%d files skipped: no English letters, or unreadable)\n",
               library.families().size(), library.skippedFiles());

  // The app's font: the one chosen on the Fonts screen, else CindrO3's own.
  static cindro3::UiFonts fonts;
  cindro3::UiFonts::textSize() = settings.uiTextSize;
  fonts.installDefault(target, fontDir);
  if (!settings.uiFont.empty()) {
    const cindro3::FontFamily* chosen = library.find(settings.uiFont);
    if (!chosen || !fonts.installFamily(target, *chosen)) {
      std::fprintf(stderr, "fonts: %s isn't available, using CindrO3's own\n", settings.uiFont.c_str());
      fonts.installDefault(target, fontDir);
    }
  }

  ui::DeviceContext device = target.deviceContext();
  device.hasTouch = true;
  device.hasButtons = false;
  device.minTouchSize = P(47);
  App app(target, device);
  app.setTheme(kindleTheme(target));
  app.setClearColor(ui::Color::White);
  // The pull-down pane and the reader settings pane are small apps drawn over the screen.
  App pane(target, device), menu(target, device);
  pane.setTheme(kindleTheme(target));
  menu.setTheme(kindleTheme(target));

  startStep("reader");
  static cindro3::Reader reader;
  const char* hyphenEnv = std::getenv("CINDRO3_HYPHENATION");
  if (!reader.loadHyphenation(hyphenEnv ? hyphenEnv : "data/hyph-en-us.fibh")) {
    std::fprintf(stderr, "reader: no hyphenation patterns, lines won't hyphenate\n");
  }

  State state;
  state.panel = panel.get();
  state.app = &app;
  state.paneApp = &pane;
  state.menuApp = &menu;
  startStep("light and radios");
  cindro3::Frontlight light(!host);  // the real light on the Kindle, pretend levels on a computer
  state.light = &light;
  light.rememberOnLevel(settings.lightLevel);
  cindro3::Radios radios(!host);  // the real radios on the Kindle, pretend ones on a computer
  state.radios = &radios;
  // What this Kindle has, by FBInk's name for the model. The simulator pretends to be the model named
  // in CINDRO3_DEVICE (e.g. "PaperWhite 4"); without it, or on a model the table doesn't know, the pane
  // shows every control, as before.
  const char* deviceEnv = std::getenv("CINDRO3_DEVICE");
  state.hardware = cindro3::Hardware::forModel(host ? (deviceEnv ? deviceEnv : "") : panel->model());
  light.setHardware(state.hardware.frontlight, state.hardware.warmth);
  radios.setHasBluetooth(state.hardware.bluetooth);
  std::fprintf(stderr, "hardware: %s%s: light %s, warm light %s, Bluetooth %s\n",
               state.hardware.model.empty() ? "unknown model" : state.hardware.model.c_str(),
               state.hardware.known || state.hardware.model.empty() ? "" : " (not in the table)",
               state.hardware.frontlight ? "yes" : "no", state.hardware.warmth ? "yes" : "no",
               state.hardware.bluetooth ? "yes" : "no");
  state.settings = settings;
  state.target = &target;
  state.fonts = &fonts;
  state.library = &library;
  state.fontDir = fontDir;
  state.dataDir = dataDir;
  state.ao3.setFolder(dataDir);
  // Pictures for the home background and the sleep screen: the Kindle's sleep folders (CindrO3's);
  // the simulator uses CINDRO3_PICTURES.
  if (const char* pics = std::getenv("CINDRO3_PICTURES")) state.pictureFolders = {pics};
  else if (!host) state.pictureFolders = {"/mnt/us/sleep", "/mnt/us/.sleep"};
  std::srand(static_cast<unsigned>(std::time(nullptr)));
  const char* manualEnv = std::getenv("CINDRO3_MANUAL");  // the simulator's: out/manual.epub
  state.manualPath = manualEnv ? manualEnv : "data/manual.epub";
  state.booksRoot = booksRoot;
  // The AO3 Library indexes every readable book on the Kindle's drive (not just documents/), minus
  // system folders. The simulator indexes its books folder, or a pretend drive (CINDRO3_INDEX_ROOT).
  const char* indexEnv = std::getenv("CINDRO3_INDEX_ROOT");
  state.indexRoot = host ? (indexEnv ? indexEnv : booksRoot) : "/mnt/us";
  state.indexWholeDevice = !host || indexEnv;
  state.reader = &reader;
  cindro3::makeFolders(dataDir);
  panel->setInverted(state.settings.nightMode);
  measureLayout(state);

  app.on(ActionFonts, [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           openFonts(st, FontsFor::Interface, false);
         },
         &state);
  app.on(ActionPickFont, [](const ui::ActionEvent& e, void* u) { static_cast<State*>(u)->pickedFont = e.value; }, &state);
  app.on(ActionLibrary, [](const ui::ActionEvent&, void* u) { go(*static_cast<State*>(u), Page::Library); }, &state);
  app.on(ActionAo3Files, [](const ui::ActionEvent&, void* u) { go(*static_cast<State*>(u), Page::Library); }, &state);
  app.on(ActionSettings, [](const ui::ActionEvent&, void* u) { go(*static_cast<State*>(u), Page::Settings); }, &state);
  app.on(ActionSettingsTab,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           st.settingsTab = e.value;
           st.app->invalidate(ui::RefreshHint::Fast);
         },
         &state);
  app.on(ActionSettingsRow, handleSettingsRow, &state);
  app.on(ActionPickEntry, [](const ui::ActionEvent& e, void* u) { static_cast<State*>(u)->pickedEntry = e.value; }, &state);
  app.on(ActionPickBookmark, [](const ui::ActionEvent& e, void* u) { static_cast<State*>(u)->pickedBookmark = e.value; },
         &state);
  app.on(ActionPickToc, [](const ui::ActionEvent& e, void* u) { static_cast<State*>(u)->pickedToc = e.value; }, &state);
  app.on(ActionAllBookmarks, [](const ui::ActionEvent&, void* u) { go(*static_cast<State*>(u), Page::AllBookmarks); },
         &state);
  app.on(ActionPickAllBookmark,
         [](const ui::ActionEvent& e, void* u) { static_cast<State*>(u)->pickedAllBookmark = e.value; }, &state);
  app.on(ActionConfirmYes, [](const ui::ActionEvent&, void* u) { static_cast<State*>(u)->confirmChoice = 1; }, &state);
  app.on(ActionAo3Library,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           ensureAo3(st);
           // Settings > Library > Auto-Index on Library Open: from Home, index first (quick when
           // nothing changed); Done then shows the library.
           if (st.settings.autoIndex && st.page == Page::Home && !st.ao3.busy()) startIndexing(st);
           else go(st, Page::Ao3Library);
         },
         &state);
  app.on(ActionAo3Pick, [](const ui::ActionEvent& e, void* u) { static_cast<State*>(u)->pickedAo3 = e.value; }, &state);
  app.on(ActionFolderRow,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           if (e.value < 0) {
             if (st.folderPickPath.size() > st.indexRoot.size()) st.folderPickPath = st.folderPickPath.substr(0, st.folderPickPath.rfind('/'));
           } else if (e.value < static_cast<int>(st.folderPickRows.size())) {
             st.folderPickPath = st.folderPickRows[static_cast<size_t>(e.value)];
           }
           st.listPage = 0;
           st.app->invalidate(ui::RefreshHint::Fast);
         },
         &state);
  app.on(ActionFolderTick,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           if (e.value < 0 || e.value >= static_cast<int>(st.folderPickRows.size())) return;
           const std::string& path = st.folderPickRows[static_cast<size_t>(e.value)];
           auto& list = st.settings.neverIndex;
           const auto it = std::find(list.begin(), list.end(), path);
           if (it != list.end()) list.erase(it);
           else if (list.size() < cindro3::Settings::kMaxNeverIndex) list.push_back(path);
           st.settings.save();
           std::fprintf(stderr, "settings: never index %zu folders\n", list.size());
           st.app->invalidate(ui::RefreshHint::Fast);
         },
         &state);
  app.on(ActionFolderUse,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           if (!st.folderPickNever) {
             st.settings.ao3Folder = st.folderPickPath.size() <= st.indexRoot.size() ? std::string() : st.folderPickPath;
             st.settings.save();
             std::fprintf(stderr, "settings: AO3 folder %s\n", st.settings.ao3Folder.empty() ? "the whole Kindle" : "chosen");
           }
           go(st, Page::Settings);
         },
         &state);
  app.on(ActionFolderWhole,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           st.settings.ao3Folder.clear();
           st.settings.save();
           std::fprintf(stderr, "settings: AO3 folder the whole Kindle\n");
           go(st, Page::Settings);
         },
         &state);
  app.on(ActionAo3Index,
         [](const ui::ActionEvent&, void* u) { startIndexing(*static_cast<State*>(u)); },
         &state);
  app.on(ActionAo3Stop,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           st.ao3.stop();  // the loop notices, saves and shows what was found
         },
         &state);
  app.on(ActionAo3Done, [](const ui::ActionEvent&, void* u) { go(*static_cast<State*>(u), Page::Ao3Library); }, &state);
  app.on(ActionAo3Filter,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           st.ao3Pending = st.ao3Filter;  // edit a copy; Apply makes it count
           go(st, Page::Ao3Filter);
         },
         &state);
  app.on(ActionAo3FilterRow, handleAo3FilterRow, &state);
  app.on(ActionAo3Apply,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           st.ao3Pending.text = cindro3::sanitizeTextQuery(st.ao3Pending.text);
           st.ao3Filter = st.ao3Pending;
           st.ao3Filter.save(st.ao3.viewPath());
           st.ao3Scroll = 0;
           go(st, Page::Ao3Library);
           std::fprintf(stderr, "ao3: sort & filter applied: %zu of %zu books\n", st.ao3Rows.size(), ao3Listed(st));
         },
         &state);
  app.on(ActionAo3PickRow,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           if (e.value < 0 || e.value >= static_cast<int>(st.ao3Pick.size())) return;
           const Ao3PickRow& r = st.ao3Pick[static_cast<size_t>(e.value)];
           cindro3::Ao3Filter& p = st.ao3Pending;
           if (st.ao3PickKind == State::PickKind::Character) {
             p.character = r.kind == 2 ? r.value : "";
           } else if (st.ao3PickKind == State::PickKind::Relationship) {
             p.relationship = r.kind == 2 ? r.value : "";
             p.relationshipNone = r.kind == 1;
           } else if (!cindro3::sameText(p.fandom, r.value)) {
             p.clearFandom();  // a new fandom: its relationships start over
             p.fandom = r.value;
           }
           go(st, Page::Ao3Filter);
         },
         &state);
  app.on(ActionAo3Letter,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           uint64_t& mask = st.ao3LettersForTitle ? st.ao3Pending.titleInitials : st.ao3Pending.authorInitials;
           if (e.value == kLettersClear) mask = 0;
           else if (e.value >= 0 && e.value <= cindro3::kInitialOtherBit) mask ^= uint64_t{1} << e.value;
           st.app->invalidate(ui::RefreshHint::Fast);
         },
         &state);
  app.on(ActionAo3StatusTick,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           cindro3::Ao3Filter& p = st.ao3Pending;
           const int i = e.value;
           if (i == 0) p.combineAny = !p.combineAny;
           else if (i == 1) p.favoriteOnly = !p.favoriteOnly;
           else if (i <= 6) p.statusMask = static_cast<uint8_t>(p.statusMask ^ (1u << (i - 2)));
           else if (i == 7) p.publicationMask = static_cast<uint8_t>(p.publicationMask ^ cindro3::kPubWip);
           else if (i == 8) p.publicationMask = static_cast<uint8_t>(p.publicationMask ^ cindro3::kPubComplete);
           st.app->invalidate(ui::RefreshHint::Fast);
         },
         &state);
  app.on(ActionKey,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           if (e.value == kKeyBackspace) {
             while (!st.kbText.empty() && (static_cast<unsigned char>(st.kbText.back()) & 0xC0) == 0x80) st.kbText.pop_back();
             if (!st.kbText.empty()) st.kbText.pop_back();
           } else if (e.value > 0 && e.value < 128 && st.kbText.size() < 64) {
             st.kbText += static_cast<char>(e.value);
           }
           st.app->invalidate(ui::RefreshHint::Fast);
         },
         &state);
  app.on(ActionKeyDone,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           st.ao3Pending.text = cindro3::sanitizeTextQuery(st.kbText);
           go(st, Page::Ao3Filter);
         },
         &state);
  app.on(ActionAo3BookRow, handleAo3BookRow, &state);
  app.on(ActionAo3Pane,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           st.ao3PaneOpen = true;
           st.app->invalidate(ui::RefreshHint::Full);  // opening and closing clean the screen (no ghosts)
           cleanTwice(st);
         },
         &state);
  app.on(ActionAo3PaneClose,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           st.ao3PaneOpen = false;
           st.app->invalidate(ui::RefreshHint::Full);
           cleanTwice(st);
         },
         &state);
  app.on(ActionAo3Explicit,
         [](const ui::ActionEvent&, void* u) {  // the pane stays open: the button and the list above it change
           auto& st = *static_cast<State*>(u);
           st.settings.explicitOnly = !st.settings.explicitOnly;
           st.settings.save();
           ao3Rebuild(st);
           st.ao3Scroll = 0;
           std::fprintf(stderr, "ao3: explicit only %s: %zu books\n", st.settings.explicitOnly ? "on" : "off", st.ao3Rows.size());
           st.app->invalidate(ui::RefreshHint::Full);
         },
         &state);
  app.on(ActionDashboard, [](const ui::ActionEvent&, void* u) { go(*static_cast<State*>(u), Page::Dashboard); }, &state);
  app.on(ActionDashTab,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           st.dashTab = std::max(0, std::min(kDashTabCount - 1, static_cast<int>(e.value)));
           st.listPage = 0;
           buildDashboard(st);
           st.app->invalidate(ui::RefreshHint::Full);
         },
         &state);
  app.on(ActionDashPick, [](const ui::ActionEvent& e, void* u) { static_cast<State*>(u)->pickedDash = e.value; }, &state);
  app.on(ActionPicturePick,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           if (e.value < 0 || e.value >= static_cast<int>(st.pictureList.size())) return;
           st.settings.homePicture = st.pictureList[static_cast<size_t>(e.value)];
           st.settings.homeBackground = 2;  // Chosen picture
           st.settings.save();
           go(st, Page::Settings);
         },
         &state);
  app.on(ActionStatusBarRow,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           const auto& rows = statusBarRows();
           if (e.value < 0 || e.value >= static_cast<int>(rows.size())) return;
           int& v = st.settings.*(rows[static_cast<size_t>(e.value)].field);
           v = (v + 1) % static_cast<int>(rows[static_cast<size_t>(e.value)].values.size());  // round and round
           st.settings.save();
           if (st.reader->isOpen()) applyReaderStyle(st);  // the status line's height may change
           st.app->invalidate(ui::RefreshHint::Fast);
         },
         &state);
  app.on(ActionPercentStep,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           st.app->clearTapFlash();
           st.pendingPercent = std::max(0, std::min(100, st.pendingPercent + e.value));
           st.app->invalidate(ui::RefreshHint::Fast);
         },
         &state);
  app.on(ActionPercentTrack,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           if (e.dragPermille < 0) return;
           st.pendingPercent = (e.dragPermille + 5) / 10;
           st.app->invalidate(ui::RefreshHint::Fast);
         },
         &state);
  app.on(ActionPercentGo,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           if (st.reader->goToFraction(st.pendingPercent / 100.0)) saveProgress(st);
           std::fprintf(stderr, "reader: went to %d%%\n", st.pendingPercent);
           go(st, Page::Reader);
         },
         &state);
  app.on(ActionSeries,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           buildSeries(st, st.reader->path());
           st.seriesReturn = Page::EndOfBook;
           go(st, Page::Series);
         },
         &state);
  app.on(ActionSeriesPick,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           if (e.value >= 0 && e.value < static_cast<int>(st.seriesRows.size()))
             startOpening(st, st.ao3.entries[st.seriesRows[static_cast<size_t>(e.value)]].fic.path);
         },
         &state);
  app.on(ActionManual, [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           startOpening(st, st.manualPath);
         },
         &state);
  app.on(ActionNoticeOk, [](const ui::ActionEvent&, void* u) { back(*static_cast<State*>(u)); }, &state);
  app.on(ActionPinKey, handlePinKey, &state);
  app.on(ActionGoHome,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           st.ao3History.clear();
           go(st, Page::Home);
         },
         &state);
  app.on(ActionAo3SortMenu,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           st.ao3PaneOpen = false;  // the drop-down opens over the list
           st.ao3SortOpen = !st.ao3SortOpen;
           st.app->invalidate(ui::RefreshHint::Full);
         },
         &state);
  app.on(ActionAo3SortClose,
         [](const ui::ActionEvent&, void* u) {
           auto& st = *static_cast<State*>(u);
           st.ao3SortOpen = false;
           st.app->invalidate(ui::RefreshHint::Full);
         },
         &state);
  app.on(ActionAo3SortPick,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           const auto& choices = cindro3::ao3SortChoices();
           st.ao3SortOpen = false;
           if (e.value >= 0 && e.value < static_cast<int>(choices.size())) {
             st.ao3Filter.sort = choices[static_cast<size_t>(e.value)].sort;
             st.ao3Filter.ascending = choices[static_cast<size_t>(e.value)].ascending;
             st.ao3Filter.save(st.ao3.viewPath());
             ao3Rebuild(st);
             st.ao3Scroll = 0;
             std::fprintf(stderr, "ao3: sorted by %s\n", choices[static_cast<size_t>(e.value)].label);
           }
           st.app->invalidate(ui::RefreshHint::Full);
         },
         &state);
  app.on(ActionAo3Pill,
         [](const ui::ActionEvent& e, void* u) {
           auto& st = *static_cast<State*>(u);
           const int row = e.value / 8, pill = e.value % 8;
           if (row < 0 || row >= static_cast<int>(st.ao3Rows.size())) return;
           const cindro3::Ao3Fic& b = st.ao3.entries[st.ao3Rows[static_cast<size_t>(row)]].fic;
           cindro3::Ao3Filter next = st.ao3Filter;
           if (pill == 0) {  // the fandom
             next.clearFandom();
             next.fandom = b.fandom();
           } else if (pill - 1 < static_cast<int>(b.tags.size())) {
             next.tag = b.tags[static_cast<size_t>(pill - 1)];
           }
           if (next == st.ao3Filter) return;  // already showing just that: nothing to go back to
           st.ao3History.push_back({st.ao3Filter, st.ao3Scroll});  // so Back can return here
           st.ao3Filter = next;
           st.ao3Filter.save(st.ao3.viewPath());
           ao3Rebuild(st);
           st.ao3Scroll = 0;
           std::fprintf(stderr, "ao3: filtered by a %s: %zu books\n", pill == 0 ? "fandom" : "tag", st.ao3Rows.size());
           st.app->invalidate(ui::RefreshHint::Full);
         },
         &state);
  app.on(ActionAo3SetStatus, handleAo3SetStatus, &state);
  app.on(ActionConfirmNo, [](const ui::ActionEvent&, void* u) { static_cast<State*>(u)->confirmChoice = 0; }, &state);
  app.on(ActionCarousel, [](const ui::ActionEvent& e, void* u) { static_cast<State*>(u)->carouselTap = e.value; }, &state);
  app.on(ActionBack, [](const ui::ActionEvent&, void* u) { back(*static_cast<State*>(u)); }, &state);
  app.on(ActionExit, [](const ui::ActionEvent&, void* u) { static_cast<State*>(u)->exit = true; }, &state);

  pane.on(ActionPaneTile, handlePaneTile, &state);
  pane.on(ActionBrightness, handleBrightness, &state);
  pane.on(ActionBrightnessStep, handleBrightnessStep, &state);
  pane.on(ActionWarmth, handleWarmth, &state);
  pane.on(ActionWarmthStep, handleWarmthStep, &state);
  pane.setScreen(paneScreen, &state, ui::RefreshHint::Fast);

  menu.on(ActionMenuTool, handleMenuTool, &state);
  menu.on(ActionMenuChapter, handleMenuChapter, &state);
  menu.on(ActionMenuScrub, handleMenuScrub, &state);
  menu.on(ActionMenuRow, handleMenuRow, &state);
  menu.on(ActionMenuStep, handleMenuStep, &state);
  menu.on(ActionMenuToc, handleMenuToc, &state);
  menu.on(ActionMenuTocPage, handleMenuTocPage, &state);
  menu.setScreen(readerMenuScreen, &state, ui::RefreshHint::Fast);

  // Back where you were: the same screen, folder, list page and book page.
  state.fontPage = state.settings.fontsPage;
  state.folder.open(state.settings.libraryFolder.empty() ? booksRoot : booksRoot + "/" + state.settings.libraryFolder);
  if (state.folder.path() != booksRoot && state.folder.entries().empty()) state.folder.open(booksRoot);
  std::fprintf(stderr, "settings: %s; night mode %s, font %s, screen %s, fonts page %d, light level %d\n",
               state.settings.path.c_str(), state.settings.nightMode ? "on" : "off",
               state.settings.uiFont.empty() ? "CindrO3's own" : state.settings.uiFont.c_str(), state.settings.screen.c_str(),
               state.settings.fontsPage + 1, state.settings.lightLevel);
  startStep("first screen");
  const std::string startScreen = state.settings.screen;
  if (startScreen == "reader" && fileExists(state.settings.lastBook)) startOpening(state, state.settings.lastBook);
  else if (startScreen == "fonts") go(state, Page::Fonts);
  else if (startScreen == "settings") go(state, Page::Settings);
  else if (startScreen == "ao3") go(state, Page::Ao3Library);
  else if (startScreen == "dashboard") go(state, Page::Dashboard);
  else if (startScreen == "library") go(state, Page::Library);
  else go(state, Page::Home);
  if (state.settings.pinLock) lockApp(state, false, 0);  // the PIN first (a book opens only after it)

  cindro3::GestureClassifier gestures(cindro3::GestureThresholds::forDpi(panel->dpi()));

#ifdef CINDRO3_KINDLE
  cindro3::KindleInput input;
  if (!host) state.rotateTouch = [&input](int o) { input.setRotation(o); };
  if (!host) {
    startStep("touch");
    const auto q = panel->touchQuirks();
    if (!input.openTouch(panel->width(), panel->height(), q.swapAxes, q.mirrorX, q.mirrorY, &error)) {
      std::fprintf(stderr, "cindro3: %s\n", error.c_str());
      return 1;
    }
    startStep("power listeners");
    input.watchPower();
  }
#endif

  std::ifstream script;
  if (host && argc >= 4) script.open(argv[3]);
  uint32_t clock = 0;
  bool releaseAfterPoll = false;
  uint32_t lastRenderMs = 0, lastLightMs = 0, loopMs = 0;
  bool firstFrameShown = false;
  int16_t screenW = static_cast<int16_t>(panel->width()), screenH = static_cast<int16_t>(panel->height());

  // Opening from the Kindle library: its book titles can linger (and the Kindle may still be
  // finishing its last update as we start). Reset the screen as e-ink readers do — a black flash,
  // then the first screen in a full refresh and again a moment later (cleanTwice), so nothing of
  // the Kindle's screen ghosts through.
  if (!host) {
    startStep("black flash");
    std::memset(panel->buffer(), 0x00, static_cast<size_t>(panel->rowBytes()) * panel->height());
    panel->present(cindro3::Refresh::Full);
    cleanTwice(state);
  }

  if (app.handlerOverflowed() || pane.handlerOverflowed() || menu.handlerOverflowed()) {
    std::fprintf(stderr, "ui: too many action handlers for App's table: raise MaxHandlers in main.cpp\n");
    if (host) return 3;  // tests fail loudly instead of silently losing buttons
  }
  for (;;) {
    if (state.exit) {  // checked first, so no other frame is drawn before the goodbye
      showClosing(state);
      break;
    }
    // Draw whenever something changed: an open pane, otherwise the screen. While a slider is being
    // dragged, at most every 250 ms (e-ink can't keep up with more).
    App& active = state.paneOpen ? pane : state.menuOpen ? menu : app;
    const bool overlay = state.paneOpen || state.menuOpen;
    if (state.cleanAgainAt && steadyMs() >= state.cleanAgainAt && !gestures.isDown() && state.power == State::Power::Awake) {
      state.cleanAgainAt = 0;  // the second clean-up refresh after a pane moved
      state.fullRefreshNext = true;
      active.invalidate(ui::RefreshHint::Full);
    }
    const bool dragging = overlay && gestures.isDown() && active.touchActive();
    if (state.power == State::Power::Awake && (active.invalidated() || (overlay && state.fullRefreshNext)) &&
        !(dragging && loopMs - lastRenderMs < 250)) {
      lastRenderMs = loopMs;
      // The reader menu is drawn over the page: when the page changed under it (a live text change),
      // draw the page first, then the menu over it, in the same refresh.
      if (state.menuOpen && app.invalidated()) app.render();
      const ui::RefreshHint hint = active.refreshHint();
      active.render();
      if (&active == &app && state.page == Page::Home) {  // Raincloud: the picture around the interface
        if (const std::vector<uint8_t>* bg = homeBackground(state))
          cindro3::composeOutlined(panel->buffer(), bg->data(), panel->width(), panel->height(), panel->rowBytes(),
                                  std::max<int>(4, P(3)));
      }
      if (active.interactionOverflowed()) {
        std::fprintf(stderr, "ui: too many hit targets on one screen: raise App's MaxInteractions in main.cpp\n");
        if (host) return 3;
      }
      // Everything on the home screen gets a full refresh (no ghosts there; a design choice, 2026-11-25).
      const bool full = state.fullRefreshNext || hint == ui::RefreshHint::Full || hint == ui::RefreshHint::Clean ||
                        (state.page == Page::Home && !overlay);
      state.fullRefreshNext = false;
      panel->present(full ? cindro3::Refresh::Full : cindro3::Refresh::Fast);
      if (!firstFrameShown) {
        firstFrameShown = true;
        startStep("first frame shown");
      }
#ifndef CINDRO3_KINDLE
      if (checkLayouts) cindro3::checkLayout(target, &active.interactions(), layoutName(state), state.page == Page::Ao3Library);
#endif
      if (host) {
        std::printf("  light: %s, brightness %d%%, warmth %d%%\n", light.on() ? "on" : "off",
                    cindro3::Frontlight::percent(light.brightness()), cindro3::Frontlight::percent(light.warmth()));
        std::printf("  radios: wifi %s, bluetooth %s%s\n", radios.wifi() ? "on" : "off",
                    radios.bluetooth() ? "on" : "off", radios.airplane() ? ", Airplane Mode" : "");
        if (state.paneOpen)
          std::printf("  pane: %d sliders, %d tiles, %d px tall\n", cindro3::paneSlidersShown(state.hardware),
                      cindro3::paneTilesShown(state.hardware), state.paneBottom);
        if (state.page == Page::PinLock)
          std::printf("  pin: %s, %zu of 4\n", state.pin.message, state.pin.digits.size());
        if (state.page == Page::Reader && reader.isOpen()) {
          std::printf("  reader: chapter %d, page %d of %d, %d%%, %d pt\n", reader.position().chapter + 1,
                      reader.page() + 1, reader.pagesInChapter(), static_cast<int>(reader.progress() * 100 + 0.5),
                      kTextSizes[textSizeIndex(state.settings.readerSizePt)]);
        }
      }
    }
    if (!state.pendingOpen.empty() && state.page == Page::Opening) {  // "Opening..." is on screen: now do the work
      const std::string book = state.pendingOpen;
      state.pendingOpen.clear();
      openBook(state, book);
      continue;
    }

    // Wait for input (touches, and the power service's sleep / wake).
    int power = 0;  // 1 = going to sleep, 2 = waking up
    uint32_t now = 0;
    if (host) {
      std::string line;
      if (!script.is_open() || !std::getline(script, line)) break;
#ifndef CINDRO3_KINDLE
      const auto find = [&](const std::string& words, int* x, int* y) {
        if (target.find(words, x, y)) return true;
        for (const auto& l : target.lines()) std::fprintf(stderr, "script: on the screen: %s\n", l.text.c_str());
        return false;
      };
      if (!playScriptLine(line, gestures, clock, screenW, screenH, releaseAfterPoll, power, find)) return 4;
#endif
      now = clock;
      if (power >= 100) {  // wakebright / wakesensor: the Kindle woke with its light at a level of its own
        state.light->simulateWake(power % 100, power >= 200);
        power = 2;
      }
      if (power == 1) state.simPowerd = "screenSaver";
      if (power == 2 || power == 3) state.simPowerd = "active";
      if (power == 5) state.simPowerd = "readyToSuspend";
      if (power == 3 || power == 5) power = 0;  // changed state without telling us
    } else {
#ifdef CINDRO3_KINDLE
      // Keep indexing between passes, but only while awake: asleep, indexing waits (and a 0 ms wait
      // would spin the processor and drain the battery).
      const int wait = (state.power == State::Power::Awake && state.page == Page::Ao3Indexing && state.ao3.busy()) ? 0
                       : state.cleanAgainAt ? 100  // the second clean-up refresh is due soon
                       : gestures.isDown()                        ? 50
                       : state.power == State::Power::Locked ? 200
                       : state.power == State::Power::Asleep ? 500
                                                             : 1000;
      const cindro3::PowerEvent e = input.pump(gestures, wait);
      power = e == cindro3::PowerEvent::Sleep ? 1 : e == cindro3::PowerEvent::Wake ? 2 : 0;
      now = cindro3::nowMs();
#endif
    }
    // The app keeps running through sleep: blank the screen going to sleep, show the
    // wake screen coming back.
    if (power == 1 && state.power != State::Power::Asleep) {
#ifndef CINDRO3_KINDLE
      target.forget();  // (sleep replaces the whole screen, without the drawing target)
#endif
      goToSleep(state, now);
#ifndef CINDRO3_KINDLE
      if (checkLayouts) cindro3::checkLayout<ui::InteractionBuffer<1>>(target, nullptr, "Sleep");
#endif
    } else if (power == 1) {
      state.asleepSince = state.lastStateCheck = now;  // asleep again (a wake may have been missed)
      std::fprintf(stderr, "power: going to sleep while already asleep (a wake was missed?)\n");
    } else if (power == 2 && state.power == State::Power::Asleep) {
      showWakeScreen(state, gestures, now);
#ifndef CINDRO3_KINDLE
      if (checkLayouts && state.power == State::Power::Locked)
        cindro3::checkLayout<ui::InteractionBuffer<1>>(target, nullptr, "Wake");
#endif
    }

    loopMs = now;
    const bool wasDown = gestures.isDown();
    screenW = viewW(state);  // turned in a landscape reading orientation
    screenH = viewH(state);
    ui::InputSnapshot snap = gestures.poll(now);
    if (releaseAfterPoll) {
      releaseAfterPoll = false;
      gestures.up(clock + 10);
    }

    if (state.power == State::Power::Asleep) {
      // Touches do nothing while the Kindle is really asleep. But a touch, or a periodic check, that
      // finds the power service awake means the wake event was missed: show the wake screen anyway,
      // so the Kindle can never be stuck on a blank page.
      const bool touched = snap.touchPressed || snap.touchReleased || gestures.isDown();
      const uint32_t interval = now - state.asleepSince > 60000 ? kStateCheckSlowMs : kStateCheckMs;
      const bool checkDue = now - state.asleepSince >= kAsleepGraceMs && now - state.lastStateCheck >= interval;
      if (touched || checkDue) {
        state.lastStateCheck = now;
        const std::string ps = powerState(state, host);
        // Only "active" is awake. (readyToSuspend, the Kindle's countdown into deep sleep, once counted
        // as awake here: the wake screen popped up, its timeout pressed the power button — which woke
        // the Kindle — and it looped.) A touch with an unreadable state counts as awake (never stranded);
        // a periodic check needs a real "active".
        if (ps == "active" || (touched && ps.empty())) {
          std::fprintf(stderr, "power: %s while asleep, but the Kindle is %s: showing the wake screen\n",
                       touched ? "touched" : "checked", ps.empty() ? "unknown" : ps.c_str());
          showWakeScreen(state, gestures, now);
        }
      }
      continue;
    }
    if (state.power == State::Power::Locked) {
      // Like the Kindle's own: a swipe up that starts near the bottom edge wakes it; anything else
      // is ignored, and with no swipe for 8 seconds it goes back to sleep.
      if (snap.touchPressed) state.lockStartY = snap.touchY;
      if (state.lightRecheckAt && now >= state.lightRecheckAt) {  // still your light?
        state.lightRecheckAt = 0;
        keepYourLight(state, "just after waking");
      }
      // Movement (fast refreshes, a few per second at most — e-ink): the ripples flow the whole time;
      // a finger that started near the bottom pulls the sword up with it.
      const bool dragging = gestures.isDown() && state.lockStartY >= screenH * 4 / 5;
      if (dragging && (state.wakeDragY < 0 || now >= state.wakeNextFrame) && gestures.lastY() != state.wakeDragY) {
        state.wakeDragY = gestures.lastY();
        drawWakeScreen(state, static_cast<double>(state.lockStartY - state.wakeDragY) / (screenH / 6), ++state.wakePhase);
        panel->present(cindro3::Refresh::Fast);
        state.wakeNextFrame = now + kWakeDragFrameMs;
      } else if (!gestures.isDown() && now >= state.wakeNextFrame && now < state.lockUntil) {
        drawWakeScreen(state, 0.0, ++state.wakePhase);
        panel->present(cindro3::Refresh::Fast);
        state.wakeNextFrame = now + kWakeFlowMs;
      }
      if (state.lockStartY >= 0 && !gestures.isDown()) {  // the finger lifted
        const bool fromBottom = state.lockStartY >= screenH * 4 / 5;
        const bool farEnough = state.lockStartY - gestures.lastY() >= screenH / 6;
        state.lockStartY = -1;
        if (state.wakeDragY >= 0 && !(fromBottom && farEnough)) {  // not far enough: the moon sets again
          state.wakeDragY = -1;
          drawWakeScreen(state, 0.0, ++state.wakePhase);
          panel->present(cindro3::Refresh::Fast);
        }
        if (fromBottom && farEnough) {
          state.power = State::Power::Awake;
          applyOrientation(state);  // back to the reading orientation, if you were reading
          state.lightRecheckAt = 0;
          keepYourLight(state, "unlocking");
          gestures.cancel();
          cleanTwice(state);  // redraw whatever was open, cleanly — twice, after the wake screen's frames
          app.invalidate(ui::RefreshHint::Full);
          pane.invalidate(ui::RefreshHint::Full);
          menu.invalidate(ui::RefreshHint::Full);
          std::fprintf(stderr, "power: unlocked by a swipe up\n");
          continue;
        }
      }
      if (!gestures.isDown() && now >= state.lockUntil) sleepAgain(state, now, host);  // no swipe in time
      continue;
    }
    if (state.page == Page::PinLock && state.pinFromWake) {
      // The PIN screen after waking: your light, as on the wake screen; and with nothing typed for a
      // while, the Kindle goes back to sleep (so it can't sit lit in a bag).
      if (snap.touchPressed || gestures.isDown()) state.pinIdleUntil = now + kPinIdleMs;
      if (state.lightRecheckAt && now >= state.lightRecheckAt) {
        state.lightRecheckAt = 0;
        keepYourLight(state, "just after waking");
      }
      if (!gestures.isDown() && now >= state.pinIdleUntil) {
        sleepAgain(state, now, host);
        continue;
      }
    }

    // An open pane (top or bottom) gets the touches first.
    if (overlay) {
      App& open = state.paneOpen ? pane : menu;
      const bool sliderHeld = open.touchActive();  // a slider drag in progress (AvesO3's draggingSlider)
      if (sliderHeld && wasDown && !gestures.isDown() && !snap.touchReleased) {
        // The finger lifted after a drag: hand FreeInkUI the release so it finishes the drag.
        snap.touchReleased = true;
        snap.touchX = static_cast<int16_t>(gestures.lastX());
        snap.touchY = static_cast<int16_t>(gestures.lastY());
        snap.next = snap.prev = snap.swipeLeft = snap.swipeRight = false;
      }
      // The top pane closes on a swipe up or a tap below it; the bottom one on a swipe down or a tap
      // above it (never in the middle of a slider drag).
      const bool tapOutside = snap.touchReleased && !snap.longPress &&
                              (state.paneOpen ? snap.touchY >= state.paneBottom : snap.touchY < state.menuTop);
      const bool swipeAway = state.paneOpen ? snap.next : snap.prev;
      // The reader menu, as AvesO3: a swipe in from the left edge puts it away (as a swipe down);
      // a swipe up from the bottom edge is Back (out of the book, to where it was opened from).
      const bool edgeLeft = state.menuOpen && fromLeftEdge(snap, gestures, screenW);
      const bool edgeBottom = state.menuOpen && fromBottomEdge(snap, gestures, screenH);
      if (!sliderHeld && (edgeLeft || edgeBottom)) {
        state.closeMenu = true;
        state.backAfterMenu = edgeBottom;
      } else if (!sliderHeld && (swipeAway || tapOutside)) {
        if (state.paneOpen) state.closePane = true;
        else state.closeMenu = true;
      } else if (snap.touchPressed || snap.touchHeld || snap.touchReleased) {
        open.route(snap);
        if (state.fullRefreshNext && !state.closePane) open.invalidate(ui::RefreshHint::Full);
      }
      if (state.paneOpen && light.needsApply() && (!gestures.isDown() || now - lastLightMs >= 150)) {
        light.apply();  // right away for taps, every 150 ms while dragging
        lastLightMs = now;
      }
      if (state.menuOpen && state.pendingSize >= 0) {
        menu.invalidate(ui::RefreshHint::Fast);  // show the new size right away...
        if (!gestures.isDown()) {                // ...and lay the book out again once the finger lifts
          state.settings.readerSizePt = kTextSizes[state.pendingSize];
          state.pendingSize = -1;
          state.settings.save();
          applyReaderStyle(state);
          saveProgress(state);
          app.invalidate(ui::RefreshHint::Full);
        }
      }
      if (state.menuOpen && state.pendingScrub >= 0 && !gestures.isDown()) {  // jump once the finger lifts
        const int permille = state.pendingScrub;
        state.pendingScrub = -1;
        if (reader.goToFraction(permille / 1000.0)) saveProgress(state);
        refreshUnderMenu(state);
      }
      if (state.closePane || state.closeMenu) {
        // Putting a pane back always gets a full refresh, so no ghost of the card stays behind.
        if (state.closePane) rememberLight(state);
        state.closePane = state.closeMenu = false;
        state.paneOpen = state.menuOpen = false;
        cleanTwice(state);
        app.invalidate(ui::RefreshHint::Full);
        if (state.backAfterMenu && state.page == Page::Reader) {
          std::fprintf(stderr, "reader: swiped back from the menu\n");
          saveProgress(state);
          go(state, state.readerReturn);
        }
        state.backAfterMenu = false;
      }
      continue;
    }

    // A tap on the top band, or a swipe down from the top edge, opens the pull-down pane.
    // (Not a tap on the AO3 Library, which has no header: its first fic sits up there. A swipe
    // down from the top edge opens the pane everywhere.)
    if (state.page != Page::PinLock &&  // nothing opens over the PIN screen
        ((snap.touchReleased && !snap.longPress && snap.touchY < state.openBand && state.page != Page::Ao3Library) ||
         (snap.prev && gestures.swipeStartY() >= 0 && gestures.swipeStartY() < state.openBand))) {
      state.paneOpen = true;
      cleanTwice(state);
      radios.refresh();  // the Kindle's own settings may have changed them
      pane.invalidate(ui::RefreshHint::Full);
      continue;
    }

    // Swipe back, as AvesO3: wherever there's a Back button, a swipe in from the left edge or up
    // from the bottom edge does Back. The AO3 Library's bottom swipe opens its pane; with the pane
    // open, a swipe from the left puts it away and one up from the bottom is Back.
    if (hasBackButton(state.page)) {
      const bool edgeLeft = fromLeftEdge(snap, gestures, screenW), edgeBottom = fromBottomEdge(snap, gestures, screenH);
      if (state.page == Page::Ao3Library && state.ao3PaneOpen && edgeLeft) {
        state.ao3PaneOpen = false;
        app.invalidate(ui::RefreshHint::Full);
        cleanTwice(state);
        continue;
      }
      if (edgeLeft || (edgeBottom && (state.page != Page::Ao3Library || state.ao3PaneOpen))) {
        std::fprintf(stderr, "gesture: swiped back\n");
        back(state);
        continue;
      }
    }

    if (state.page == Page::Reader && state.autoTurn > 0) {
      // Auto turn pages (More > Auto turn pages): a page every 60 / rate seconds while reading with
      // nothing open; any touch starts the wait again.
      if (snap.touchPressed || state.lastAutoTurnMs == 0) {
        state.lastAutoTurnMs = now;
      } else if (now - state.lastAutoTurnMs >= 60000u / static_cast<uint32_t>(kAutoTurnRates[state.autoTurn])) {
        state.lastAutoTurnMs = now;
        if (!reader.atEnd()) turnPage(state, true);
      }
    }
    if (state.page == Page::Reader) {
      // Pinch to shrink the text, spread to enlarge it. The target size shows in the status bar
      // while the fingers move; the book is laid out again once they lift (e-ink can't re-flow
      // smoothly mid-gesture).
      if (gestures.pinchActive()) {
        if (!state.pinching) {
          state.pinching = true;
          state.pinchAnchorIndex = textSizeIndex(state.settings.readerSizePt);
        }
        const int target = std::max(0, std::min(kTextSizeCount - 1, state.pinchAnchorIndex + gestures.pinchSteps()));
        if (target != state.pendingSize) {
          state.pendingSize = target;
          app.invalidate(ui::RefreshHint::Fast);  // update the readout in the status bar
        }
        continue;
      }
      if (state.pinching) {  // the fingers lifted: commit the new size
        state.pinching = false;
        gestures.takePinchEnded();
        const int target = state.pendingSize;
        state.pendingSize = -1;
        if (target >= 0 && kTextSizes[target] != state.settings.readerSizePt) {
          state.settings.readerSizePt = kTextSizes[target];
          state.settings.save();
          applyReaderStyle(state);
          saveProgress(state);
        }
        app.invalidate(ui::RefreshHint::Full);
        continue;
      }

      // Long-press the top-right corner (where the bookmark tab sits) to add or remove a bookmark
      // for this page, silently — the tab just appears or disappears.
      if (snap.longPress) std::fprintf(stderr, "gesture: long press in the reader at %d, %d\n", snap.touchX, snap.touchY);
      if (snap.longPress && snap.touchX >= screenW - P(120) && snap.touchY <= P(120)) {
        toggleCurrentBookmark(state);
        app.invalidate(ui::RefreshHint::Full);
        continue;
      }

      // A tap on a footnote mark or another link in the book follows it; after that, a tap on the
      // status line's "‹ Back" comes back.
      if (snap.touchReleased && !snap.longPress) {
        if (!state.linkBack.empty() && snap.touchY >= screenH - statusBarHeight(state) - P(10) && snap.touchX < screenW * 3 / 5) {
          linkBack(state);
          continue;
        }
        if (followLinkAt(state, snap.touchX, snap.touchY)) continue;
        // A tap on a picture shows it full screen (a tap, Back or a swipe brings the page back).
        const auto& pics = state.reader->pictures();
        bool shown = false;
        for (size_t i = 0; i < pics.size() && !shown; ++i) {
          const auto& pic = pics[i];
          if (snap.touchX >= pic.x && snap.touchX < pic.x + pic.width && snap.touchY >= pic.y &&
              snap.touchY < pic.y + pic.height) {
            state.pictureIndex = i;
            std::fprintf(stderr, "reader: a picture, full screen\n");
            go(state, Page::PictureView);
            shown = true;
          }
        }
        if (shown) continue;
      }

      // Reader: tap the right side (or swipe left) for the next page, the left side (or swipe right)
      // for the one before. The middle of the page, or a swipe up from the bottom edge, opens the
      // reader settings.
      const int16_t bottomBand = static_cast<int16_t>(statusBarHeight(state) + P(40));
      const bool middleTap = snap.touchReleased && !snap.longPress && snap.touchX >= screenW / 3 &&
                             snap.touchX < screenW * 2 / 3 && snap.touchY >= screenH / 4 && snap.touchY < screenH * 3 / 4;
      const bool fromBottom = snap.next && gestures.swipeStartY() >= screenH - bottomBand;
      if (middleTap || fromBottom) {
        state.menuOpen = true;
        cleanTwice(state);
        state.pendingSize = -1;
        state.pendingScrub = -1;
        setReaderPanel(state, PanelToolbar);
        menu.invalidate(ui::RefreshHint::Full);
      } else if (snap.swipeRight && gestures.swipeStartX() >= 0 && gestures.swipeStartX() < screenW / 8 &&
                 reader.position().chapter == 0 && reader.page() == 0) {
        // On the book's first page, a swipe in from the left edge goes back to where it was opened
        // from (a fic opened by mistake): the AO3 Library, File Browser, Dashboard...
        std::fprintf(stderr, "reader: swiped back from the first page\n");
        saveProgress(state);
        go(state, state.readerReturn);
      } else if (snap.swipeLeft || (snap.touchReleased && !snap.longPress && snap.touchX >= screenW / 3)) {
        turnPage(state, true);
      } else if (snap.swipeRight || (snap.touchReleased && !snap.longPress)) {
        turnPage(state, false);
      }
      continue;
    }

    logGesture(snap);
    const bool gesture = snap.longPress || snap.touchReleased || snap.swipeLeft || snap.swipeRight || snap.next || snap.prev;
    if (gesture) app.route(snap);
    if (state.carouselTap != 99) {
      const int offset = state.carouselTap;
      state.carouselTap = 99;
      const int at = carouselBook(state, offset);
      if (at >= 0 && snap.longPress) {
        togglePinCarousel(state, state.carousel[static_cast<size_t>(at)]);  // long press pins/unpins
        app.invalidate(ui::RefreshHint::Full);
      } else if (offset == 0 && at >= 0) {
        startOpening(state, state.carousel[static_cast<size_t>(at)]);
      } else if (at >= 0) {
        state.carouselAt = at;  // a side cover comes to the middle
        app.invalidate(ui::RefreshHint::Full);
      }
    }
    if (state.page == Page::Home && (snap.swipeLeft || snap.swipeRight) && !state.carousel.empty()) {
      const int to = std::max(0, carouselBook(state, snap.swipeLeft ? 1 : -1));
      if (to != state.carouselAt) {
        state.carouselAt = to;
        app.invalidate(ui::RefreshHint::Full);
      }
    }
    // (Taken before the pane below opens or closes, so the swipe that does that doesn't scroll too.)
    const bool ao3Bare = state.page == Page::Ao3Library && !state.ao3SortOpen && !state.ao3PaneOpen;
    if (state.page == Page::Ao3Library && !state.ao3SortOpen) {
      // The menu pane: a swipe up from the bottom edge opens it, a swipe down closes it.
      const int16_t edge = static_cast<int16_t>(cindro3::textLines().small + P(60));
      if (!state.ao3PaneOpen && snap.next && gestures.swipeStartY() >= screenH - edge) {
        state.ao3PaneOpen = true;
        app.invalidate(ui::RefreshHint::Full);
        cleanTwice(state);
        snap.next = false;
      } else if (state.ao3PaneOpen && (snap.prev || snap.next)) {
        if (snap.prev) {
          state.ao3PaneOpen = false;
          app.invalidate(ui::RefreshHint::Full);
          cleanTwice(state);
        }
        snap.prev = snap.next = false;  // no scrolling under the pane
      }
      // The list scrolls with a finger moving up or down, quick or slow (not from the top and bottom
      // edges, whose swipes open the panes).
      if (ao3Bare && !state.ao3PaneOpen && gestures.dragY() != 0 && gestures.dragStartY() >= state.openBand &&
          gestures.dragStartY() < screenH - edge) {
        const int to = cindro3::scrollAfterSwipe(state.ao3Tops, state.ao3View, state.ao3Scroll, gestures.dragY() < 0);
        if (to != state.ao3Scroll) {
          state.ao3Scroll = to;
          app.invalidate(ui::RefreshHint::Fast);
        }
      }
    }
    if ((state.page == Page::Library || state.page == Page::Fonts ||
         state.page == Page::Bookmarks || state.page == Page::AllBookmarks ||
         state.page == Page::Ao3Pick || state.page == Page::Dashboard ||
         state.page == Page::Pictures || state.page == Page::FolderPicker) &&
        (snap.next || snap.prev)) {
      // Swipe up for the next page of the list, down for the one before.
      int& at = state.page == Page::Fonts ? state.fontPage : state.listPage;
      const int pages = state.page == Page::Fonts ? state.fontPages : state.listPages;
      const int to = std::max(0, std::min(pages - 1, at + (snap.next ? 1 : -1)));
      if (to != at) {
        at = to;
        app.invalidate(ui::RefreshHint::Fast);
        if (state.page == Page::Fonts) state.settings.fontsPage = to;
        if (state.page == Page::Library) state.settings.libraryPage = to;
        state.settings.save();
      }
    }
    if (state.pickedEntry >= 0) {
      const int index = state.pickedEntry;
      state.pickedEntry = -1;
      const std::vector<cindro3::LibraryEntry>& items = state.folder.entries();
      if (snap.longPress) {  // long press on a book: offer to delete it (folders: nothing)
        if (index < static_cast<int>(items.size()) && !items[static_cast<size_t>(index)].folder) {
          state.confirmOpen = true;
          state.confirmKind = kConfirmBook;
          state.confirmPath = items[static_cast<size_t>(index)].path;
          app.invalidate(ui::RefreshHint::Full);
        }
      } else {
        pickEntry(state, index);
      }
    }
    if (state.pickedBookmark >= 0) {
      const int index = state.pickedBookmark;
      state.pickedBookmark = -1;
      if (snap.longPress) {  // long press: ask before deleting
        state.confirmOpen = true;
        state.confirmKind = kConfirmBookmark;
        state.confirmBookmark = index;
        app.invalidate(ui::RefreshHint::Full);
      } else {
        if (index < static_cast<int>(state.bookmarks.size()) && state.reader->isOpen()) {
          const cindro3::Bookmark& b = state.bookmarks[static_cast<size_t>(index)];
          if (state.reader->goTo({b.chapter, b.character})) saveProgress(state);
        }
        go(state, Page::Reader);
      }
    }
    if (state.pickedToc >= 0) {
      const int index = state.pickedToc;
      state.pickedToc = -1;
      if (index < static_cast<int>(state.toc.size()) && state.reader->isOpen()) {
        if (state.reader->goTo({state.toc[static_cast<size_t>(index)].chapter, 0})) saveProgress(state);
      }
      go(state, Page::Reader);
    }
    if (state.pickedAllBookmark >= 0) {
      const int index = state.pickedAllBookmark;
      state.pickedAllBookmark = -1;
      if (snap.longPress) {  // long press: ask before deleting
        state.confirmOpen = true;
        state.confirmKind = kConfirmAllBookmark;
        state.confirmBookmark = index;
        app.invalidate(ui::RefreshHint::Full);
      } else if (index < static_cast<int>(state.allBookmarks.size())) {
        const GlobalBookmark& g = state.allBookmarks[static_cast<size_t>(index)];
        state.openAt = {g.mark.chapter, g.mark.character};  // open this book at the bookmark
        state.hasOpenAt = true;
        startOpening(state, g.book);
      }
    }
    if (state.pickedDash >= 0) {  // the Dashboard: tap reads it, long press opens a fic's menu
      const int index = state.pickedDash;
      state.pickedDash = -1;
      if (index < static_cast<int>(state.dashRows.size())) {
        const std::string path = state.dashRows[static_cast<size_t>(index)];
        const cindro3::Ao3Entry* e = state.ao3.find(path);
        if (snap.longPress) {
          if (e && e->kind != cindro3::Ao3Entry::Failed) {
            state.ao3BookPath = path;
            state.ao3BookNote.clear();
            state.ao3BookReturn = Page::Dashboard;
            go(state, Page::Ao3Book);
          }
        } else {
          startOpening(state, path);
        }
      }
    }
    if (state.pickedAo3 >= 0) {  // a fic in the AO3 Library: tap reads it, long press opens its menu
      const int index = state.pickedAo3;
      state.pickedAo3 = -1;
      if (index < static_cast<int>(state.ao3Rows.size())) {
        const std::string path = state.ao3.entries[state.ao3Rows[static_cast<size_t>(index)]].fic.path;
        if (snap.longPress) {
          state.ao3BookPath = path;
          state.ao3BookReturn = Page::Ao3Library;
          state.ao3BookNote.clear();
          go(state, Page::Ao3Book);
        } else {
          startOpening(state, path);
        }
      }
    }
    if (state.page == Page::Ao3Indexing && (state.ao3.busy() || state.ao3SavedAt != state.ao3.run.done + 1)) {
      // Index for up to 150 ms, then let the loop draw and listen; progress is redrawn at most every
      // 400 ms (fast refresh), and the index is saved every 100 books and at the end.
      const long long t0 = steadyMs();
      while (state.ao3.busy() && steadyMs() - t0 < 150) state.ao3.step();
      if (state.ao3.run.done >= state.ao3SavedAt + 100 && state.ao3.busy()) {
        state.ao3.save();
        state.ao3SavedAt = state.ao3.run.done;
      }
      if (!state.ao3.busy()) {
        state.ao3.save();
        state.ao3SavedAt = state.ao3.run.done + 1;  // finished: don't save again
        ao3Rebuild(state);
        const auto& r = state.ao3.run;
        std::fprintf(stderr, "ao3: indexed %zu of %zu books: %zu new, %zu updated, %zu unchanged, %zu other, %zu failed, %zu gone; %zu fics\n",
                     r.done, r.total, r.added, r.changed, r.unchanged, r.notAo3, r.failed, r.removed, state.ao3.ficCount());
        app.invalidate(ui::RefreshHint::Full);
      } else if (steadyMs() - state.ao3LastFrameMs >= 400) {
        state.ao3LastFrameMs = steadyMs();
        app.invalidate(ui::RefreshHint::Fast);
      }
    }
    if (state.confirmChoice >= 0) {
      const bool yes = state.confirmChoice == 1;
      const int idx = state.confirmBookmark;
      state.confirmChoice = -1;
      state.confirmOpen = false;
      state.confirmBookmark = -1;
      const std::string path = state.confirmPath;
      state.confirmPath.clear();
      std::fprintf(stderr, "%s: delete dialog answered %s\n", state.confirmKind == kConfirmBook ? "book" : "bookmark",
                   yes ? "yes" : "no");
      if (yes && state.confirmKind == kConfirmBook && !path.empty() && state.settings.pinLock &&
          !state.settings.pinHash.empty()) {
        // With PIN Lock on, deleting for good also takes the PIN (Cancel keeps the book).
        state.pinDeletePath = path;
        state.pinReturn = state.page == Page::Ao3Book ? state.ao3BookReturn : state.page;
        state.pin.start(cindro3::PinEntry::Mode::Verify, true);
        state.pin.message = "Enter PIN to Delete";
        state.pinFromWake = false;
        std::fprintf(stderr, "pin: asking for the PIN before deleting a book\n");
        go(state, Page::PinLock);
      } else if (yes && state.confirmKind == kConfirmBook && !path.empty()) {
        wipeBook(state, path);
        if (state.page == Page::Ao3Book) go(state, state.ao3BookReturn);
      } else if (yes && idx >= 0) {
        if (state.confirmKind == kConfirmAllBookmark) {
          if (idx < static_cast<int>(state.allBookmarks.size())) {
            const GlobalBookmark g = state.allBookmarks[static_cast<size_t>(idx)];
            // The record it was listed from (not the book's current id: an updated book that hasn't
            // been reopened still keeps its bookmarks under the old one).
            std::vector<cindro3::Bookmark> marks = cindro3::loadBookmarks(g.record);
            cindro3::toggleBookmark(marks, g.mark.chapter, g.mark.character, g.mark.permille);  // removes it
            cindro3::saveBookmarks(g.record, marks);
            if (state.reader->isOpen() && state.reader->path() == g.book) state.bookmarks = marks;
            buildAllBookmarks(state);
          }
        } else if (idx < static_cast<int>(state.bookmarks.size())) {
          state.bookmarks.erase(state.bookmarks.begin() + idx);
          if (state.reader->isOpen())
            cindro3::saveBookmarks(bookProgressPath(state, state.reader->path()), state.bookmarks);
        }
      }
      app.invalidate(ui::RefreshHint::Full);
    }
    if (state.pickedFont != kNoPick) applyFont(state);
    if (state.fullRefreshNext) app.invalidate(ui::RefreshHint::Full);
  }
  saveProgress(state);
  rememberLight(state);
  if (state.exitStartMs) {
    std::fprintf(stderr, "exit: closed in %lld ms\n",
                 static_cast<long long>(steadyMs() - state.exitStartMs));
  }
  return 0;
}
