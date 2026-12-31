# AGENTS.md — CindrO3 for Kindle

Context for AI agents and developers working on this repo. Pair with `README.md` (the front page),
`ROADMAP.md` (what's next), `CHANGELOG.md` (dated history), `HOWTO.md` (end-user steps) and
`kindle/README.md` (building). Keep them all current as you work — this is a hard project rule.

## What this project is

CindrO3: a fork of AvesO3 (the AO3-focused CrossPoint fork, by SiliconAves, and sapphicauthor's port of
it) for a jailbroken Kindle Paperwhite 2024 (firmware 5.16.3+, "kindlehf"; other Kindles are
supported blind, see `docs/DEVICES.md`). Renamed from "AvesO3 for
Kindle" in 0.24.0: the app, its files and its data say CindrO3; "AvesO3" appears only where we
credit the fork or point at an upstream design ("AvesO3's PinLockActivity"), and in the Firefox
extension's real name, Send to AvesO3.

The project is one app, in `kindle/`: a **native Kindle app** (C++) that runs directly on the device
via KPM (`;kpm launch cindro3`). Version in `kindle/package/manifest.json`.

Guiding principle: this project exists to make **CindrO3** work well and look good on Kindle. For
design/placement/feature decisions, mirror **AvesO3** ([its sources](https://github.com/SiliconAves/AvesO3)),
then **CrossPoint**, rather than inventing. Vibe: it's for reading/organising fan fiction — lean
whimsical over utilitarian.

**Priority order when goals conflict: function first, then privacy, then aesthetics.** (E.g. sleep
defaults to a privacy blank; a see-through sleep picture is opt-in; the log never names a deleted
book.) **Never override Kindle system behaviour with an AvesO3 equivalent** — e.g. *when* to sleep is
the Kindle's power service's job (its timer, the power button, the cover); the app only reacts to its
events. Porting AvesO3's own auto-sleep timer would fight the Kindle and cause errors.

## Native app architecture (`kindle/src/`)

- `main.cpp` — everything UI: the `State` struct, the `Page` enum + one screen function per page, the
  `Action`/`MenuTile` enums, action handlers, and the single event loop at the bottom of `main()`.
  The loop: `input.pump(gestures)` → `gestures.poll()` → an `ui::InputSnapshot snap` → routed. An
  open pane/menu is an "overlay" `App` (`pane`, `menu`) that gets touches first; otherwise the active
  page's screen handles them. The reader page (`Page::Reader`) handles its own taps/swipes/pinch
  manually from `snap` (not via `app.route`); list pages use `app.route` + hit rects.
- `reader.{h,cpp}` — the book engine wrapper (FreeInkBook). Opens EPUB/TXT, paginates, caches page
  layouts, turns pages, exposes position/progress/TOC (`tocCount`/`tocEntry`). Position is
  chapter + character offset, so it survives font/size changes.
- `gesture.h` — pure `GestureClassifier`: down/move/up → taps, long presses, swipes, and pinch
  (`pinchBegin/Update/End`, signed `pinchSteps`). Unit-tested, no hardware.
- `touch_decoder.h` — pure `TouchDecoder`: raw evdev events → a `TouchFrame` (0–2 fingers) per
  SYN_REPORT, for all three Kindle panel kinds: protocol B (slots, tracking id -1 lifts), "snow"
  (Kindle 2019: no slot axis, the tracking id names the finger, only `BTN_TOUCH 0` lifts) and single
  touch. `BTN_TOUCH 0` lifts every finger on every kind; after `SYN_DROPPED` it waits for `resync()`
  with the kernel's real state (`KindleInput::queryTouchState`, EVIOCGKEY/EVIOCGMTSLOTS), never a
  made-up lift. Slotless tracking ids get slots through a small table. Unit test
  `tests/test_touch.cpp`: it's the only check non-PW6 panels get before a device.
- `kindle_input.{h,cpp}` — Kindle-only: finds the touchscreen (logs every input device; a
  multi-touch device beats a single-point one such as a pen), feeds `TouchDecoder` (`fts_ts` on the
  PW6, protocol B, two slots for pinch), and the power service. `watchPower()` runs two `lipc-wait-event -m
  com.lab126.powerd <event>` children (`goingToScreenSaver`, `outOfScreenSaver`), one pipe each;
  `pump()` returns `PowerEvent::Sleep/Wake`. `pressPowerButton()` = `lipc-set-prop -i
  com.lab126.powerd powerButton 1` (fallback `powerd_test -p`).
- **Sleep/wake (in `main.cpp`):** the app stays running through sleep.
  `State::power` is `Awake` / `Asleep` / `Locked`. Sleep → `goToSleep()` saves the place, copies
  `State::sleepBackground` (blank today; sleep pictures will fill it) to the panel, full refresh;
  touches are ignored while asleep. Wake → `showWakeScreen()` draws the wake slider and composes it
  over `sleepBackground` with `outline.h` (skipped while `sleepBackgroundBlank`, for fast frames).
  The slider is a sword (`drawSword()`: outlined blade with a fuller, curled crossguard with a gem,
  wrapped grip, pommel) standing in water, with a crescent moon and stars fixed in the sky. The
  ripples (`drawRipple()`, drawn far half → sword → water fill → near half, for depth) are still at
  rest and spread as the sword rises. A drag pulls the sword up by
  `rise` = drag distance / (screen height / 6) — its tip clears the water exactly at the unlock distance —
  at most every `kWakeDragFrameMs`, with fast refreshes. Text: "Swipe Up" (title slot) / "Adventure
  Awaits" (body slot), i.e. the user's interface font. A swipe up starting in the bottom fifth and travelling
  ≥ 1/6 of the screen unlocks (tracked by `lockStartY`, not the swipe classifier, so slow swipes
  count); no swipe for `kWakeSwipeMs` (8 s) → `goToSleep()` + `pressPowerButton()` (only if
  `powerdState()` says awake — the button toggles). No app screen renders unless `power == Awake`.
  **This firmware's events (from the device log):** sleep = `goingToScreenSaver`; wake =
  `goingToPasswdDlg` (passcode set; `outOfScreenSaver` never arrives); `readyToSuspend N` counts down
  into deep sleep; `wakeupFromSuspend` and `t1TimerReset` are housekeeping. Only powerd state
  `active` counts as awake — treating `readyToSuspend` as awake once made the wake screen pop up and its
  timeout's power-button press wake the Kindle in a loop. `pressPowerButton()` only when `active`.
  **Light on waking:** `keepYourLight()` re-applies the app's brightness/warmth (`Frontlight::reassert`)
  at wake, ~0.8 s later and on unlock; with a light sensor (`hasLightSensor()` = powerd `alsLux`
  readable) it follows a *dimmer* Kindle level (auto-brightness) but never a brighter one.
  **Never trust events alone:** a real device once woke without any `outOfScreenSaver` reaching us and
  sat on a blank page ignoring touches. So while `Asleep` the loop also polls `powerdState()`
  (`lipc-get-prop com.lab126.powerd state`; "screenSaver"/"suspended" = asleep) after
  `kAsleepGraceMs`, every `kStateCheckMs`, and on any touch; awake → wake screen. A third listener
  (`'*'`) logs every powerd event as `power event: ...` for diagnosis.
- `outline.h` — Raincloud's "home outline" compositor for 1-bit buffers: UI on white, background laid
  back in only in the open space, with a round white border (`outlinePx`, a disc brush stamped on the
  ink's edges) around every UI pixel. Unit-tested. The wake slider uses `max(4, P(3))`: at least
  4 px, so it's visible on dark/busy pictures; `tests/check_border.py` verifies it on
  a real frame (host-only `CINDRO3_SLEEP_TEST=black|stripes` fakes a sleep picture).
- `panel_kindle.cpp` / `panel_file.cpp` — the screen: FBInk on device, PGM dumps on the Mac host.
- `settings.h` — `SettingsFile` (key=value, crash-safe atomic save), `Settings` (everything the user
  can change; `/mnt/us/cindro3/settings.cfg`), `BookProgress` (per-book `.cfg`: position, title,
  `source` path, bookmarks via `bookmarks.h`). `Settings` holds `recent` and `pinned` lists.
- `bookmarks.h` — bookmark list load/save/toggle, stored in the per-book `.cfg` beside the position.
- **Deleting a book** (`wipeBook()` in `main.cpp`, long press in the File Browser, or a fic's menu → confirm): removes
  the file, `DATA/books/<id>.cfg`, `DATA/cache/<id>/`, any `<name>.sdr/` sidecar, and the
  path from `Settings::recent/pinned/lastBook`, the in-memory cover maps, the carousel and lists.
  Logs that a book was deleted, never which (privacy). The confirm dialog is shared:
  `confirmKind` = `kConfirmBookmark` / `kConfirmAllBookmark` / `kConfirmBook`.
- `hardware.h` — `Hardware::forModel(FBInk device name)`: front light / warm light / Bluetooth per
  model (unknown → all true). Set at start-up from `Panel::model()` (host: `CINDRO3_DEVICE`, e.g.
  "PaperWhite 4"); `pane.h` hides missing controls (`paneSlidersShown`, `paneTilesShown`, tiles keep
  their `PaneTile` ids), `paneBottom()` takes it, and `Frontlight::setHardware` /
  `Radios::setHasBluetooth` skip lipc writes. Host runs print `pane: N sliders, M tiles` while the
  pane is open.
- `scale.h` — `P(designPx)` scales design pixels (AvesO3's 235 dpi) to the real screen dpi. Interface
  fonts use `UiFonts::textScale()` (default 2.0, set by Interface text size); the **reader must NOT** inherit it —
  it uses its own point sizes (`readerSizePt`, `kTextSizes`).
- `ui_fonts.h`, `pane.h`, `covers.h/.cpp`, `icons.h`, `radios.h`, `frontlight.h`, `library_files.h`.

Persistence rule: anything the user can change must survive restart/reinstall, stored under
`/mnt/us/cindro3/` (never the install folder). Reader position + bookmarks live in per-book
`DATA/books/<bookIdFor(path)>.cfg`.

## Build / test / install (`kindle/build.sh`)

- Toolchain: **Zig** cross-compiles ARM (`arm-linux-gnueabihf.2.17 -mcpu=cortex_a9`); **libmtp** installs over USB;
  **FreeInk SDK** bundled in `kindle/third_party/freeink-sdk` (`FREEINK_SDK` env overrides); **FBInk** source
  in `kindle/third_party/FBInk` (git-cloned, not committed — see `kindle/README.md`).
  `kindle/third_party/stb/stb_truetype.h` is vendored so the build doesn't depend on the SDK copy.
- `./build.sh test` — builds host binary + unit tests and runs them (set `AVESO3_FONTS` to AvesO3's
  `lib/EpdFont/builtinFonts/source` or the font checks are skipped): `test_reader`, `test_gesture`,
  `test_bookmarks`, `test_pins`, `test_outline`, `test_touch`, plus host **script** runs (`tests/*_script.txt`, incl.
  `bookmarks_script`, `delete_script`, `power_script`) driving the file
  panel and asserting on logged output / dumped PGMs.
- `./build.sh host|kindle|package|install`. `install` builds the `.kpkg` and pushes it
  over USB in one connection (the Kindle drops USB when a connection closes), without test books since
  0.32.3. Never print or write down what else is on the Kindle: list only CindrO3's own folders, and use
  `kindle_sync`'s `unputdir` (0.32.4) to take copied files back; it counts other files, never names them.
- The host simulator is the real automated test surface (the Mac can't do multi-touch or lipc). On
  device you can only push files and pull logs over MTP — **no shell**. Pull `cindro3.log` to debug
  (it logs fonts found, settings restored, touch device, radios, reader opens).

### Gotchas that have bitten us

- **Host script coordinates are fragile.** `tests/*_script.txt` tap absolute pixels. Adding a reader
  settings-pane tile or a home-menu item shifts things and breaks `reader_script`/`persist_script`/
  `fonts_script`. When you change tile/menu counts, re-run and recalibrate the affected tap.
  **Measure with the test environment** (`CINDRO3_FONTS=src/fonts CINDRO3_BOOKS=out/books
  CINDRO3_HYPHENATION=out/hyph-en-us.fibh`, as `build_tests` exports): without them the fallback font
  is smaller and every row lands elsewhere. **Prefer `press WORDS`** (0.32.7: presses the button that says
  so; exact text first, then text starting with it; `press A | B` for either), which survives layout
  changes; Home's menu is only pressed that way now. A fic's menu rows:
  Favorite 291, Status 372, For Later 456, Reindex 537, Delete 618. AO3 Library buttons: Index 1405, Browse All Files
  AO3 Library (0.13.0): everything is in the menu pane — handle "▲ Menu" (636, 1629); in the pane
  Sort (318, 1401), Sort & Filter (954, 1401), Index (318, 1514), Browse All Files (954, 1514), Home
  (954, 1620), Explicit (318, 1620); after a tag tap, Back to the Previous List above them all (636, 1288). First card from y≈205.
  Sort & Filter rows: Fandom 372, Relationship 456, Character 537, Title 618, Author 699, Status
  781, Text 862, Sort 945, Order 1027; Apply 1512. Sort drop-down (from the pane's Sort): choices
  from y≈298, 82 apart (Longest First 708); top card's "Found Family" pill (639, 441) by Longest. Tag pills are their own tap targets (registered
  after the card: last-registered wins in FreeInkUI); `ActionAo3Pill` value = row*8 + pill. Status-filter ticks: Favorite 423 … Waiting 751 (82 apart). A
  fic's menu: Favorite 291, Status ~372, Reindex ~456, Delete 537. Settings rows: Interface font
  318, Interface text size 400 (A− x≈747, A+ x≈1197), Home screen ~485, Night mode ~567.
- **Interface text size is a setting now** (`Settings::uiTextSize`, 0 Smallest .. 4 Largest, default
  3 = Large = the old fixed 2×). `UiFonts::textScale()` holds the scale in use and `px()` reads it;
  `setTextSize()` reinstalls the UI font and calls `retheme()` (themes, layout, card-height cache).
  Test coordinates assume the default. The reader never uses it (`useSmallPlain`, reader sizes).
- **Index root:** on the Kindle `Index New Books` scans `/mnt/us` with `wholeDevice` (skipping
  `Ao3Library::isSystemFolder` names at the top level; hidden, `.sdr`, Windows folders anywhere).
  The simulator scans `CINDRO3_BOOKS` (or a pretend drive via `CINDRO3_INDEX_ROOT`).
- **Unreadable means the engine can't open it** (2026-11-24: don't call readable books
  broken). `Ao3EpubReader::read()` = `quickRead()` (own zip/OPF/pages, 2 MB catalog) then, on any
  failure except DRM, `engineRead()` (FreeInkBook `Book::open`, 16 MB arena, 96 MB retry) — the
  reader's own path. `encryption.xml` with only font obfuscation (IDPF `2008/embedding`, Adobe
  `pdf/enc#RC`) is not DRM, as in the engine's `EncryptionScan`. Fixtures: `make_ao3_books.py OUT
  EXTRAS` (Fonts Only, Locked, Many Files); `secondLooks()` counts engine rescues.
- **Indexing only runs while awake;** the loop's 0 ms wait is gated on `Power::Awake` (a 0 ms wait
  while asleep spun the CPU).
- **Non-AO3 books in the AO3 Library:** kind `Other` rows carry OPF title/author/description/
  subjects and words/chapters counted from the whole book (`ao3_epub.cpp`; TXT via
  `Ao3Library::txtCounts`). An `Other` row with 0 words is re-read on the next index (that's how
  pre-0.10.1 rows get counts). Cards draw the book's cover (else a file-type badge) instead of the
  AO3 square; fics always keep the square. PDFs (not listed yet) should show a page count.
- **Reader menu (0.14.0)** = AvesO3's toolbar (`readerMenuScreen`, `state.readerPanel` 0 toolbar /
  1 Text / 2 More, `setReaderPanel()` re-measures `menuTop`). Live changes: `refreshUnderMenu()`
  invalidates the page app too, and the render loop draws the page first when the menu is open.
  Coordinates (portrait, default size): open by tap (636, 850); tool row y≈1629 (Contents x≈212,
  Text 636, More 1100); Text: Font size + (1200, 1272); More (bottom-anchored, so it grows upward;
  a book in the index — every book once opened, since 0.23.0 — adds Book Status): Orientation +
  (1200, 1192), Auto Turn + (1200, 1272), Book Status y≈1357, Go to % y≈946, File Browser y≈1439, Go Home y≈1521.
- **Orientation** (`rotation.h`): FreeInkUI's `DisplayTarget::setOrientation` turns UI drawing
  (on the Kindle's portrait panel `LandscapeCounterClockwise` is upright); the book page is drawn
  into `state.rotatedPage` and `blitRotated()` onto the panel; `KindleInput::setRotation` turns
  touches before the gesture classifier; apps get `setDevice()`. Only `Page::Reader` is turned
  (`applyOrientation()` in `go()`); `goToSleep()` turns upright. Host scripts use logical coords.
- **The bundled FreeInk SDK** (`kindle/third_party/freeink-sdk`, since 0.32.0) has four CindrO3
  changes: `DisplayTarget` isn't `final` and `FreeInkApp::interactions()` exists (0.32.7, both for the
  simulator's layout check), `LayoutParams::skipBlankParagraphs` (default off; in the cache hash only when on), and
  `ellipsisText()` in `FreeInkUIDisplayTarget.h` (0.32.4: "…" is drawn as three periods from the
  slot's own font; upstream only looks in its bitmap font, so with ours nothing was drawn). If you
  replace the SDK, carry all four over. Only the UI, font and book libraries are bundled (no
  FreeType: CindrO3 renders with `TtfFont`), without their own host tests and UI design tools
  (removed in 0.32.3); `FreeInkBook/test/fixtures/` stays, because the test books are made from it.
- **Paragraph style "Indented"** = `PageStyle::bookStyle false`: `Reader` swaps the book's CSS for
  its own small sheet (p/div: no margins, 1.4em text-indent), turns off embedded styles, and sets
  skipBlankParagraphs.
- **The AO3 Library is a scrolling list** (0.32.3), not pages: `State::ao3Scroll` (pixels), `ao3Tops` (where
  each card starts) and `ao3View` (the window's height); `scrollAfterSwipe()` in `src/list_scroll.h`
  decides where a swipe lands (`kRowsPerSwipe`, four cards on, always a whole card at the top, never past the
  card cut off at the bottom; loops at both ends, as AvesO3's `ButtonNavigator`). It scrolls on
  `GestureClassifier::dragY()`, which also reports drags too slow to be a swipe. Cut-off cards are
  drawn past the window, then the status line and Menu bar are painted over them; tap targets are
  clipped with `visiblePart()`. Never shorten a summary to make room (a design choice, 2026-12-31).
  Other lists still have pages and stop at their ends. Tests: `tests/test_list_scroll.cpp`, and
  `tests/check_scroll.py` on five screen sizes.
- **AO3 Library has no header** (0.18.0): content starts at P(10); first card y≈75–375 (title row
  ≈105); the drop-down's choices from y≈126 (Longest First 536); the top card's "Found Family"
  pill (624, 219) by Longest First. Taps in the top band don't open the pane on this screen.
- **Generated covers** (`gencover.h`; an odd `style` seed draws a fractal, an even one one of six styles;
  fractals are worked out on a coarse grid, so a full screen stays quick on a Kindle): `coverSeed(title, author, workId, series, part)` (tidied,
  lower-cased; series picks the style) and `generateCover(seed, w, h, &Cover)`; `generatedCoverFor()`
  in main.cpp caches them in `state.covers` under "gen:" keys. Used when a book has no cover picture.
- **Pictures** (`picture_file.*`): `loadPicture(path, minW, minH)` (pngle / TJpgDec, shrunk while
  decoding) and `picturesIn(folders)`; folders are `/mnt/us/sleep`, `/mnt/us/.sleep` (host:
  `CINDRO3_PICTURES`). `homeBackground()` keys its cache "book:", "picture:" or "art:"; Random
  picks in `go(Home)`. `goToSleep()` builds the opt-in sleep background (`sleep_screen`).
- **User Manual** (0.22.0): `tools/make_manual.py HOWTO.md OUT.epub` turns HOWTO's "## Use CindrO3"
  section (its "- **Topic:** text" bullets) into an EPUB; `build.sh package` puts it at
  `data/manual.epub`; Settings > User Manual opens it (`state.manualPath`, host `CINDRO3_MANUAL`), not
  added to Recents. Keep that HOWTO section current — it *is* the manual. Topic labels are Title
  Case (they become chapter titles); its front page links each topic (`cNN.xhtml`). The build's
  contents-link test (`tests/manual_script.txt`) taps just above "The Reader Menu" at (200, 612)
  on that front page and expects chapter 7. The manual is HOWTO.md's "## Use CindrO3" section
  (`SECTION` in `tools/make_manual.py`); if topics before The Reader Menu are added or removed,
  update the test.
- **PIN Lock** (0.23.0): logic in `src/pin_lock.h` (SHA-256, `hashPin` = salted, 2000 rounds;
  `PinEntry` = AvesO3's stages; unit test `tests/test_pin_lock.cpp`). `Page::PinLock`
  (`pinScreen`, `handlePinKey`, `lockApp`) is sized from the screen height (`kPinKeyFraction`, 1/16 since 0.26.0 so
  the pad is small for privacy but still a fingertip; every size in `pinScreen` is `K()` of it, so
  change only the fraction, never the `K()` numbers; font slot 7 `kKeypadSlot`), not P(). On wake with `settings.pinLock`, `showWakeScreen` skips the
  swipe and calls `lockApp` (Power::Awake + page PinLock, `pinFromWake` → `sleepAgain` after
  `kPinIdleMs`). On start, `lockApp` runs after the start-screen routing; `pendingOpen` only runs
  on `Page::Opening`, so a book opens only after unlocking. The pane can't open over it; `back()`
  does nothing while locked. PIN pad taps (simulator 1264x1680, 0.26.1: the pad is 3/8 of the width): digits at
  x 469/636/795, y 1166/1288/1410, 0 at (636,1532), delete (795,1532), Exit/Back (469,1532);
  the dots are 5 x 5 pixel-art blocks (`pixelDot`, the padlock's pixel size); Settings tabs (three since 0.31.1: no Controls tab; PIN Lock and Set / Change PIN are
  Display's last rows, at y 945 and 1022): Display x 226, Reader x 629, Library x 1031, y 224; first row y 322. Never log or store the PIN.
- **Pixel art** (0.25.0, a design choice): `src/icons.h` holds every icon as a
  16 x 16 picture ('#' ink, 'o' paper, '+' checker grey, '.' clear), drawn with whole-number pixels
  (`drawIcon`); check edits with `python3 -I tools/preview_icons.py kindle/src/icons.h OUT.png`.
  Menu icons are `textLines().body` tall. The wake scene (`drawWakeScreen`) draws on a grid of
  `u = P(6)` blocks: `kSword` (52 x 21, guard row 14), a procedural outlined crescent, `kTwinkle*`
  stars, block-ellipse ripples. Keep new pictures in this style.
- **Pixel-art buttons** (0.26.0): every outlined box (keys, tick boxes, pills, fields, the fic
  menu's buttons) goes through `outlineBox()` in `main.cpp`, which draws a stepped outline one
  block thick (`pixelBlock()` = about one icon pixel: 3 px at 300 dpi, 2 px at 167 dpi; the PIN
  keys pass their own delete icon's pixel) with corners cut by one or two blocks. A screen's own
  buttons use `pixelButton(screen, ...)` (same arguments and band as FreeInkUI's `screen.button`,
  whose smooth rounded box it replaces; FreeInkUI still draws the label and the grey pressed fill,
  inset inside the outline). Don't call `screen.button` directly. FreeInkUI's own components (the
  pane's sheet, sliders, switches) are still smooth.
- **Default interface font** (0.25.0): Pixelify Sans (`src/fonts/PixelifySans-{Regular,Bold}.ttf`,
  static 400/700 instances cut from Google Fonts' variable font with fontTools' varLib.instancer —
  the font engine can't pick a weight from a variable font; licence `OFL-PixelifySans.txt`, copied
  by `build.sh package`). `UiFonts::installDefault` uses it for all three slots. It lacks ⌫ and ▲
  (so does Ubuntu): draw those as pixel art, don't put them in text.
- **Startup clean** (0.25.0): on the device, a black full flash, then `cleanTwice` before the first
  frame, so the Kindle library's titles don't ghost through. Host runs skip it (frame counts).
- **Swipe back** (0.23.0): `hasBackButton(page)` (all but Home, Reader, Opening, PinLock) +
  `fromLeftEdge` (start x < W/10, swipeRight) / `fromBottomEdge` (start y ≥ H − H/12, swipe up)
  call `back()`. Reader menu: left edge closes it, bottom edge closes it then `go(readerReturn)`
  (`backAfterMenu`). AO3 Library: bottom edge opens the pane when closed (its own code); with it
  open, left closes it and bottom is Back. Test: `tests/swipe_back_script.txt`.
- **Index on open:** `openBook` indexes an unindexed book (`ao3.reindex`) unless a pass is running.
- **Links in books:** `followLinkAt` picks the link *nearest* the tap within P(14) (not the first),
  so stacked contents links work; the SDK resolves hrefs against the chapter's folder.
- **Bold text:** `TextStyle.bold` does nothing (the body slot has no bold face). Use
  `FONT_SLOT_TITLE` (the bold header font) for anything bold, as AvesO3 uses UI_12 bold.
- **AO3 privacy rule (2026-11-24):** the index may hold fic metadata, but a delete must erase
  every trace (`wipeBook()` → `Ao3Library::forget()` drops the row *and* its `failures.log` lines),
  nothing may leave the device, and `cindro3.log` never names a fic (log counts and on/off only).
- **AO3 statuses/favorites live in `marks.tsv`** (see below), so a status change doesn't rewrite the
  whole index.
- **Long-press needs an explicit hit mask.** `Frame::hit(...)` defaults to `InputDefault` (tap only);
  `route()` drops a long press on such a target. For long-press actions (carousel pin, bookmark
  delete) pass `ui::InputDefault | ui::InputLongPress`.
- **iCloud-synced folders** (like macOS's Documents) can evict files ("dataless": they come back
  only when read, and a quick scan may skip them) and leave duplicates like "Book 2.epub". The test
  suite deletes such duplicates in `out/` first. If a font or source file seems missing, read it
  once (`cat FILE > /dev/null`) or keep the project outside iCloud.
- **libmtp mislabels** the PW6 as "Kindle Scribe 32GB" — cosmetic; the USB descriptor says
  Paperwhite.
- **`bookIdFor(path)` mixes in the file's size** (`stat`). Once the file is deleted the id changes, so
  compute every derived path (`bookProgressPath`, `DATA/cache/<id>`) *before* removing the file. The
  first `wipeBook` got this wrong and silently left the place file and cache behind.
- **Check where a scripted insert landed.** A "draw the dialog at the end of screen X" edit was once
  anchored on the comment *above* the next function, so it ended up in the wrong screen (the home
  Bookmarks dialog was invisible and its Back button hidden). After inserting into a function,
  confirm with: `awk -v n=LINE 'NR<=n && /^void [a-zA-Z]+Screen\(/ {f=$0} NR==n {print f}' src/main.cpp`.
- **Never hide a screen's only way out.** Bookmark lists always show Back; if a modal is open, Back
  dismisses it (`back()` checks `confirmOpen` first).
- **`build.sh` runs under zsh:** a bare glob that matches nothing (`rm -rf out/st-*` on a fresh
  `out/`) is an error that stops the suite. Clean up with `find out -maxdepth 1 -name 'x-*' -exec rm -rf {} +`.
- **Exit path:** `showClosing()` draws "Closing the book..." with a fast refresh before anything else;
  `~KindleInput` SIGKILLs the lipc listeners (SIGTERM + waitpid could stall); `launch.sh` restores
  awesome/pillow and starts the home booklet first and logs each step with `/proc/uptime`.
- **Build for the Cortex-A9, never the A7** (0.32.1): the PW4 and Kindle 2019 have an A9 (no
  hardware divide, VFPv3 only); A7 code dies there with SIGILL. `check_kindle_cpu` in `build.sh`
  fails the build on `sdiv`/`udiv`/`vfma` (needs Homebrew `llvm-objdump`). FBInk's static library is
  rebuilt when the target changes (`out/fbink-target.txt`); the book C objects live in
  `out/obj-kindle-a9`. The whole matrix of Kindle hardware is in `docs/DEVICES.md`: keep it current.
- **Launcher (`package/launch.sh`, 0.32.1):** logs the firmware (`/etc/prettyversion.txt`) and
  kernel; on soft-float firmware (no `/lib/ld-linux-armhf.so.3`) it says so with `eips` and exits
  *before* touching pillow/awesome; stops the 5.17+ `statusbar` job (if `/etc/upstart/statusbar.conf`)
  and starts it in `restore()`; a non-zero exit code puts an `eips` message on screen for 5 s
  (lines under 40 characters, for 600 px screens). Don't use `awk` in launch scripts (it has
  been seen to segfault on a Kindle 2024 at 5.20.2).
- **Start-up log (0.32.1):** on the Kindle, `main()` logs `Panel::describe()` (FBInk's device name,
  id, platform, size, bpp, stride, rotation, touch quirks), `MemTotal`, and `start: <step> (N ms)`
  before fonts, reader, light and radios, first screen, touch, power listeners, the black flash and
  the first frame shown. During `fbink_init` FBInk writes to the Kindle's syslog (`to_syslog`), not
  our log: its unknown-device `WARN` quotes the first 6 characters of the serial and ignores
  `is_quiet`. Failed refreshes are logged (first five). Never log the serial number (`/proc/usid`).
- **Book records and updated files (0.32.1):** `DATA/books/<id>.cfg` holds `source=` (the file path),
  written by reading *and* by `loadCover`. Find records by content with `recordsWhere` /
  `recordsOf`; `removeRecord` also drops `DATA/cache/<id>/`. `adoptRecordOfUpdatedBook` (in
  `openBook`) moves the newest old record of the same path to the new id if title *or* author
  matches; records with bookmarks are never deleted there. `wipeBook` erases every record of the
  path plus source-less (pre-0.32.1) cover records matching any known title+author.
  `GlobalBookmark::record` is the cfg a listed bookmark lives in: delete through it, not
  `bookProgressPath`. `SettingsFile::set` turns line breaks into spaces; `erase()` exists.
- **Build check details:** `build_kindle` links `out/cindro3-unstripped`, runs `check_kindle_cpu` on
  it (`llvm-objdump --mattr=+hwdiv-arm,+hwdiv,+vfp4`, so divides decode even in an A9-labelled ELF;
  mapping symbols keep data out), then `llvm-strip`s to `out/cindro3`. Zig's objcopy can't strip
  ARM ("unimplemented"). Without Homebrew llvm it links with `-s` and skips the check.
- **Long-press stillness** is looser than FreeInk's (59 design px vs 28) because Kindle fingertips drift;
  see `GestureThresholds::forDpi`.

### Seeing what the simulator drew

The host simulator writes each frame as `out/<prefix>-NNN.pgm`. Convert one to a PNG and open it:
`python3 -I tools/pgm2png.py out/bm-007.pgm /tmp/f.png`. To reproduce device timing (a finger that
stays down after a long press fires), use `down X Y`, several `move X Y` (100 ms each), then `up`
instead of `hold`, which lifts immediately. Each script line is one loop turn; a frame is rendered at
the start of the next turn, so end a script with a no-op `up` if you need the last screen drawn.
Temporary `std::fprintf(stderr, "TRACE ...")` lines around `app.route(snap)` show which action fired.
Script lines: `press WORDS`, `longpress WORDS`, `tap X Y`, `hold X Y`, `swipe left|right|up|down [X Y]`,
`down/move/up` (X and Y may be percentages: `tap 50% 90%`), plus `sleep` and
`wake` (pretend the power service), `wakequiet` (wake *without* an event — the stranding bug), `settle`
(readyToSuspend, no event — the pop-back bug), `wakebright N` / `wakesensor N` (wake with the Kindle's
light at N, without / with a light sensor) and `wait MS` (time passes with no touch — e.g. to hit the 5 s
wake timeout). Tests that need to destroy a book (delete) work on a private copy of one of the
project's existing test books in `out/del-books/`, never on `out/books/`; don't invent dummy titles.
On the device, `cindro3.log` records power events (`power: ...`), long presses, bookmark changes and
book deletes — pull it with `kindle_sync` to debug.

## Responsiveness

Every size is given in design pixels and scaled by real screen dpi, so it targets any modern
Kindle (600×800 @167dpi up to Scribe 1860×2480). Keep new UI size-relative (use `P()`, `textLines()`,
real screen width/height) — the goal is to morph/fill on every Kindle without per-device code.

**It's checked, on every size (0.32.7).** `tests/check_models.py` (in `./build.sh test`; alone with
`./build.sh models [NAME]`) walks `tests/models_script.txt` through the whole app on the seven screen sizes, at
text sizes 0, 3 and 4, plus the reader in landscape and Open Dyslexic at the largest text.
`src/layout_check.h` (simulator only, on with `CINDRO3_CHECK_LAYOUT=1`) prints a `layout:` line for text that's cut, overlapping or
off the screen and for touch targets that are too small or cross. Add new screens to `models_script.txt`. A
book's own words may be cut; the app's never. `CINDRO3_NO_FRAMES=1` saves no pictures. The tools for making
things fit, all in `main.cpp`: `labelIn` / `fontThatFits` (one size smaller), `nameAndValue` (a setting's
row), `fittedRowHeight` (a set number of rows), `drawLine` (wraps to 3 lines), `readerPanelFit()` (pages
in the reader's panels: `State::panelPage`). Anything that adds a row to an open reader panel must re-measure
`menuTop`. `UiFonts::installAtSize` caps wide fonts by the screen's width (`kSampleRoom`). `hiddenRows()` in
`hardware.h`: rows under the frame (16 on the Paperwhite 2024); `drawMenu` centres Home's menu above them.
Covers are cached as `art-WxH.pgm` (the most room they had, not their size), and small ones are enlarged
(`enlarge()` in `covers.cpp`).

**The carousel (0.32.9):** `carouselLayout()` measures each card from its cover (`measureCard`): fixed height
(100 / 86 / 74% of 40% of the screen), width by the cover's shape, at most 3/4 of the screen's width (a wider
one gets lower instead; never crop a cover). Side cards tuck at least `P(12)` behind the one in front, and are
drawn and tapped only up to the middle of the screen (`carouselShown`), so a wide one can't come out on the
other side. Load a card's cover with its `mostW` / `mostH`, or it's decoded and cached twice.

## Current state & roadmap

0.32.9 (manifest): the AO3 Library and its indexer, Dashboard, End of Book, the reader (EPUB/TXT,
contents, footnotes, Go to %, bookmarks, text settings, orientation, auto turn, status bar), PIN
Lock, the pull-down pane, private sleep with the pixel-art wake scene, pixel-art icons and buttons,
Pixelify Sans, and the built-in User Manual. Send to AvesO3 is planned, not built (see README).

**Releases:** 0.32.2 (with 0.32.1), 0.32.3 and 0.32.9 (with 0.32.4 to 0.32.8) were published on 2026-12-31;
the owner has tried them on their PW6 and they run well. The KPM repository starts at 0.32.9: the older
packages were taken out the same day (don't put them back). Still open: a 2021 Paperwhite 5 on firmware 5.16.7 showed "a flash, then
a white screen" on 0.32.0. That tester may not be reachable, so any PW5's `cindro3.log` from the
current version will do; the `start:` lines and any `screen: refresh ... failed` say
where it stops (`docs/DEVICES.md` → "The Paperwhite 5 report"). Never write that a model works
unless someone has seen it work: only the Paperwhite 2024 is tested, the rest "should work".

**Publishing to GitHub:** GitHub's `main` has its own short history, one commit per release, made in a
separate clone beside this repo (`../CindrO3-github`) with the account's GitHub noreply address. The
working repo's history is separate and stays local: never push its branches there. To publish: merge to
`main` here, `./build.sh kpm`, commit, then in the clone `git rm -rq .` (so deleted files go too), unpack
`git archive main` from here, `git add -A`, check that `git write-tree` matches `main^{tree}` here, then
commit and push from the clone.

**The prioritised to-do list lives in `ROADMAP.md` → "What's left"** (device checks, then reader,
privacy, AO3 features, formats, looks, known issues). Keep it current rather than duplicating it
here. Bookmarks match a page by its range of characters (`bookmarkOnPage`, since 0.11.1), so they
survive a text-size change.

**AO3 statuses live in `ao3/marks.tsv`** (0.27.0): one `path<TAB>status<TAB>favorite` line per fic
that isn't plain unread. A status/favorite change calls `Ao3Library::saveMarks()` (small); `save()`
writes the big `index.tsv` and the marks together (indexing, adding, deleting). When `marks.tsv`
exists it wins over the index's own status/favorite columns (kept as a fallback for older indexes).
Tests that check a status read `marks.tsv`.

**Deleting a book** also leaves `/mnt/us/cindro3/rescan-library`; `package/launch.sh`'s `restore()`
then runs `lipc-set-prop com.lab126.scanner doFullScan 1` once, after the Kindle's home screen is
back, so the Kindle's own library drops the title. (Not yet seen working on the device.)

**Privacy (0.28.0):** deleting a book with PIN Lock on goes through the PIN pad in `Verify` mode
with `state.pinDeletePath` set (`handlePinKey` wipes on `Verified`; the pad's Back, `lockApp` and the
Settings PIN rows clear it, so a stale delete can never run). `Settings::offHome` (`off_home_N`)
lists books taken off Recents; the carousel (`Settings::carouselBooks`, five books: pins, then recents,
then the newest on the Kindle) skips them (unless pinned) and `touchRecent` takes
a book back off the list. `Settings::hideHomeBooks` (`home_hide_books`) builds an empty carousel.
The sleep title borrows `kPreviewSlot` for its double-size font (all 8 FreeInkUI slots are used).
Tests: `tests/delete_pin_script.txt` (settings from `tests/make_pin_settings.py`, PIN 2468),
`tests/remove_recent_script.txt`, and the `hh` Books-on-Home check in `build.sh`.

**Text settings (0.29.0):** `Settings::readerParaSpacing` (0/1/2 → `PageStyle::paragraphSpacingPct`
0/100/200, the engine's `LayoutParams::paragraphSpacingPct`, which scales CSS margins only),
`readerEmbedded` (→ `embeddedStyles`), `readerImages` (0 show / 1 placeholder / 2 hide: drawing
only — `Reader::draw` uses `renderText` and `drawPicturePlaceholders`; layout still reserves the
space). The Text panel has 10 rows, so its rows sit 3 rows higher than before (`reader_script.txt`
taps Font Size + at (1200, 868)). FreeInk's `defaultAlign` is only the root alignment (CSS wins), so
there is no separate "Book's Style". `build.sh` runs under **zsh**: use arrays, not `set -- $var`.
Test book: `tests/make_picture_book.py`.

**Web links and pictures (0.30.0):** FreeInk resolves every `<a href>` against the chapter's folder
and folds `//`, so a web link's `Link::target` looks like `OEBPS/https:/host/path`; `webAddressIn()`
in `main.cpp` recovers it, and `followLinkAt` sends it to `Page::WebLink` (QR via `drawQrCode()`,
shared with the AO3 page QR; versions 3–10). `Reader::pictures()` lists the page's pictures (set in
`draw()`, empty when Pictures: Hide); a tap on one opens `Page::PictureView`, drawn by
`Reader::drawPictureFull()`: `probeImage` for the real size, `ImageRenderer::render` at that size
(≤ 4 MP) into a grey buffer, nearest-neighbour enlargement and `ditherRowOrdered` (the engine's
renderer cannot enlarge — asked to, it tiles garbage). `tests/pgm_brightness.py` takes an optional
step; use 1 on dithered pictures.

**AO3 Library settings (0.31.0):** `Settings::ao3Folder` ("" = whole Kindle), `neverIndex`
(`never_index_N`, full paths), `hideFinished` and `explicitOnly` (`explicit_only`, the library menu's Explicit button;
both applied in `ao3Shown`), `autoIndex` (the
`ActionAo3Library` handler indexes first when coming from Home). `startIndexing()` picks the root
and copies `neverIndex` into `Ao3Library::neverIndex` (skipped in `collect`). `Ao3Library` keeps
`keptMarks_` — marks of books `begin()` dropped — saved in `marks.tsv` with the rest and given back
when a book returns; `forget()` drops them. `Page::FolderPicker` (`folderPickerScreen`,
`ActionFolderRow/Tick/Use/Whole`) lists subfolders of `folderPickPath` under `indexRoot`.
Tests: `tests/folder_picker_script.txt`, `tests/index_script.txt` (Index New Books from Home).
