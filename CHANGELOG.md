# Changelog

Every change to the project, newest first. The native app's version is in
`kindle/package/manifest.json`.

## 2026-12-31

### 0.32.4 to 0.32.9 published

- **0.32.9 is out,** with everything from 0.32.4 on (below), on GitHub and in the KPM repository: type
  `;kpm update`, then `;kpm install cindro3`. It has been tried on a Paperwhite (2024) and runs well
  there. The other Kindles are still untested: they've only been checked in the simulator.
- **The older packages are gone** (0.32.0, 0.32.2 and 0.32.3): 0.32.9 replaces them, and `;kpm install cindro3`
  gets it whichever one you have.
- **Packages** list their files as the Kindle's own (root).
- **Docs:** the README, HOWTO (the built-in User Manual), roadmap and `docs/DEVICES.md` are up to date with it.

### Native app 0.32.9: covers keep their own shape on Home

- **Each book in the carousel is as wide as its own cover:** the height stays the same, and a tall cover makes a
  thinner card, a square one a wider card. Every card used to be 2:3, so other covers had white bars beside
  or above them. No cover is cropped.
- Only a cover more than about 1.4 times as wide as it's tall makes a lower card, so that all of it
  fits and the books beside it still show.
- Cover pictures kept from before 0.32.7 are cleared out as each book's new one is made.
- **Tests:** five cover shapes, from half as wide as they're tall to three times as wide, on every Kindle's
  screen size (`tests/check_models.py`).

### Native app 0.32.8: the middle cover matches the others

- **The middle book on Home has the same frame as the books beside it:** the white band inside its frame is
  gone, and its line and corners are the same. Its cover is a little bigger for it.

### Native app 0.32.7: every screen fits every Kindle, and a menu in the middle

- **The home screen's menu sits in the middle of the space under the covers:** as far from the carousel as
  from the bottom of the screen, on every Kindle and at every text size.
- **Every screen was checked at the size of every Kindle CindrO3 is for** (seven sizes, 600 x 800 to
  1980 x 2640), with the smallest, default and largest interface text, in the simulator. What didn't
  fit was mostly on the 6-inch Kindles or with the largest text, and is fixed:
  - Names of settings, buttons and tabs were cut off. They now use smaller letters, or a second line, when
    there isn't room.
  - The reader's **Text**, **More** and **Contents** panels could be taller than the screen. When their rows
    don't all fit, they have pages now (‹ and › beside the title).
  - Lists with a set number of rows (Sort & Filter, a fic's menu, Status Bar) no longer run off the bottom.
  - Book cards show their last line (chapters, words, date) in full.
- **Fixed on every Kindle:** adding a book's first bookmark from **More** made the panel one row taller than the
  room it had, which pushed Contents, Text and More off the bottom of the screen until you reopened the menu.
- **Fixed:** a cover smaller than the screen didn't fill it as Home's background.
- **Wide fonts:** if you pick a wide interface font, such as Open Dyslexic, the largest text sizes stop
  growing where names would no longer fit the screen.
- **An empty AO3 Library** says how to add your fics.
- **Tests:** `./build.sh test` now walks through the whole app 42 times, on every screen size and also in
  landscape and in Open Dyslexic, and fails if text is cut off or overlaps, or a button is too small or off
  the screen (`tests/check_models.py`; `./build.sh models` runs only that). Only the Paperwhite 2024 has been
  tried for real.

### Native app 0.32.6: four fics a swipe, an Explicit button, fractals, a centred menu

- **The AO3 Library scrolls four fics at a time,** however long or short the swipe. Where fewer than four
  fit whole (long summaries, big text), it moves by those, so none is skipped. It still loops.
- **Explicit** (in the library's menu): shows only fics rated Explicit. The button is black and the line at the
  top says "Explicit" while it's on; tap it again to see everything. It works together with Sort &
  Filter, and it's remembered.
- **Fractals:** generated covers with an odd seed are now fractals: Julia sets, the Mandelbrot set's edge,
  the Burning Ship (ghostly castles over water) and Newton fractals. Even seeds share the six styles there
  were, so some of those covers change too. The parts of a series still match. The generated Home
  background and sleep screen use both kinds.
- **The home screen's menu is centred,** with its icons in a column.
- In the library's menu, Home is now beside Explicit, and **Back to the Previous List** has a row of its own.

### Native app 0.32.5: the last five books on Home

- **The carousel holds five books:** your pinned ones, then the last ones you opened. Opening another
  pushes the oldest off the end. It used to hold up to 12, filled up with books you hadn't opened. Until
  you've opened five, the newest books on the Kindle still fill the empty places.
- **Pins stay, and count towards the five.** You can pin up to five now (it was 12). If you had more,
  none are lost: the first five show, and the next one comes up when you unpin one.
- **Delete a book, or take it off Recents, and the last one pushed off comes back** in its place. (The
  last 12 books you opened are remembered; files deleted outside CindrO3 no longer count.)
- After you open a book, Home starts from the front of the carousel again (it could stop on another
  book, as the order had changed). The Dashboard's **Recents** still lists the last 12.

### Native app 0.32.4: cut-off text ends in "..."

- **Fixed:** text too long for its place (titles, tags, summaries, list rows) now ends in "...". The
  three dots took up no room and weren't drawn, so it just stopped. In a font without a period, it
  ends in a dash. (This is CindrO3's second change to the bundled FreeInk SDK; test: `tests/test_ellipsis.cpp`.)
- **Tools:** `kindle_sync` has `unputdir`, which takes back a folder that `putdir` copied to the Kindle.
  It deletes only the files it can match by name, and never prints the names of any others.
- **Tidied:** leftovers from things that are no longer part of the project are gone from the docs, the
  comments and this changelog.

### Native app 0.32.3: a library that scrolls, Back on the PIN pad, and a clean-up

- **The AO3 Library scrolls:** it's one long list now, not pages. Fics fill the screen right down to the
  Menu bar (the last one may be cut off), where whole pages often left most of a fic's height empty.
  The list moves twice as far as your finger, quick or slow, and settles with a whole fic at the top;
  it never skips one. The line at the top says which fics are showing ("1 to 5").
- **It loops:** swiping on from the end goes back to the start, and swiping back from the start goes to
  the end, as AvesO3's lists do.
- **The Menu bar** at the bottom of the AO3 Library is slimmer and lower, to leave room for fics.
- **Tests:** where a swipe lands (`tests/test_list_scroll.cpp`, on 2,000 made-up libraries), slow drags,
  and the library scrolled through on five Kindles' screens, 600 x 800 to 1860 x 2480.
- **PIN pad:** when you set a PIN, or type it to delete a book, the corner key says **Back**. It said
  "Cancel", which didn't fit and was cut off. It does the same thing. On the lock screen it's still
  **Exit**.
- **No more test books on your Kindle:** `./build.sh install` copied nine sample books into
  `documents/CindrO3 Test Books`. It doesn't any more. A folder from an earlier install can be deleted.
- **Tidied:** the bundled FreeInk SDK lost its own tests, sample documents and design tools, which
  nothing here used. The font checks no longer look in one particular folder (set `AVESO3_FONTS`).
- **Docs:** the README has an **Update** section. `;kpm install cindro3` updates only CindrO3;
  `;kpm upgrade` updates everything installed with KPM.

### 0.32.2 published, and which Kindles it's for

- **0.32.1 and 0.32.2 are out together** on GitHub and in the KPM repository (`;kpm update`, then
  `;kpm upgrade`). The app is the same as the 0.32.2 below.
- **Docs:** the README, HOWTO, roadmap and `docs/DEVICES.md` now say, model by model, where CindrO3 is
  tested (only the Paperwhite 2024, the one Kindle its creator has), where it should work (Paperwhite
  2018, Kindle 2019/2022/2024, Oasis 2019, Scribe, Colorsoft), where there's an open problem
  (Paperwhite 2021) and where it can't run.
- **Corrected:** the Oasis 2 (2017) was listed as supported. Its firmware stops at 5.16.2.1.1, so
  CindrO3 can't start on it.

## 2026-12-20

### Native app 0.32.2: the pane matches the Kindle

- **Only the controls your Kindle has:** the pull-down pane shows Warmth only on Kindles with a warm
  light (Paperwhite 5 and 6, Oasis 3, Scribe, Colorsoft), so the Paperwhite 2018 and the Kindle
  2019/2022/2024 no longer show a slider that does nothing. Kindles without a light
  (2014, 2016) lose Brightness and the Backlight tile, and Kindles without Bluetooth its tile; the
  card gets shorter to match. The model comes from FBInk (`src/hardware.h`); a model it doesn't
  know shows everything, as before. The light and radios no longer send settings for parts that
  aren't there.
- **Tests:** the simulator can pretend to be a model (`CINDRO3_DEVICE`, e.g. "PaperWhite 4"), and
  the suite checks the pane for an unknown model, the Paperwhite 2018 and the Kindle 2014.

### Native app 0.32.1: more Kindles, and logs that say why

A Paperwhite 5 (2021) owner saw a flash and then a white screen. Without a PW5 to test on, this
release fixes what research showed was broken on other Kindles, and makes the next report explain
itself. The hardware research is in [`docs/DEVICES.md`](docs/DEVICES.md).

- **Paperwhite 4 (2018) and Kindle (2019):** the app was built for the Cortex-A7, and these Kindles
  have a Cortex-A9, which lacks the A7's hardware divide. The program held 155 such instructions, so
  it would have crashed there ("Illegal instruction"). It's now built for the A9, which every later
  Kindle also runs, and `build.sh` fails if one of those instructions ever creeps back in.
- **Kindle (2019) touchscreen:** its panel never reports a finger lifting the usual way (only "no
  finger on the panel"), so no tap would ever have registered. Touch events now go through a small
  decoder (`src/touch_decoder.h`) that understands all three ways Kindle panels report touches, with
  unit tests (`tests/test_touch.cpp`). If a Kindle has both a pen and a touchscreen, the
  touchscreen is chosen.
- **The log says what happened:** the screen hardware as FBInk sees it (model, platform, size,
  pixel format), the firmware version, memory, every input device, and a line before each start-up
  step, so a Kindle that shows nothing shows where it stopped. Refreshes the screen driver refuses
  are logged too. Never the serial number.
- **The launcher explains itself:** on firmware older than 5.16.3 (which can't run CindrO3), it
  says so on the screen and changes nothing. If CindrO3 stops on its own, a message on the screen
  says so and points to the log, instead of a silent flash.
- **Firmware 5.17 and newer:** the status bar, which there runs as a job of its own, is paused while
  CindrO3 runs and started again afterwards, so it can't draw over the app.
- **Docs:** "firmware 5.16 or newer" is now "5.16.3 or newer" everywhere (5.16.3 was the first
  hard-float release). `docs/DEVICES.md` covers every touch Paperwhite and touch base Kindle.

Bugs found by reviewing the whole app, fixed (with tests where a computer can test them):

- **Updated fics keep their place:** a fic re-downloaded with new chapters (same file, bigger) used
  to start again from the beginning, without its bookmarks, because a book's id includes its size.
  Opening it now carries the old record over, if the title or author matches (a different fic saved
  under a deleted one's file name doesn't inherit it); records that hold bookmarks are never thrown
  away. Deleting a book now also erases its older versions' records and caches, and cover records
  from before this release (privacy).
- **Deleting a book** erases its kept AO3 marks and `failures.log` lines even when it isn't in the
  current AO3 Library (another AO3 folder, say). Books deleted over USB lose their cached pages too.
- **Home > Bookmarks:** deleting a bookmark of an updated book removed nothing and added a copy.
- **Reader:** turning back from the first page of a book whose cover page lays out to nothing, or
  forward into a chapter that fails to lay out, left a blank page; at the end of a book with empty
  last chapters, turning on jumped to the start of the chapter. All stay put now.
- **Covers and pictures:** pure white was drawn with a dot in every 4 x 4 block (dither off by one).
  A cover the renderer can't draw is remembered, instead of decoded again at every start.
- **AO3 Library:** Reindex Book no longer ends an indexing pass left part-done. A book whose
  `encryption.xml` can't be read is no longer called DRM without the engine's second look. A
  FanFicFare "Status: Incomplete" no longer counts as complete. `Story.Txt` / `Book.Epub` (mixed-case
  extensions) open and show covers.
- **Settings files:** a value with a line break (a chapter title over two lines) is kept whole.
- **Privacy:** FBInk's start-up messages go to the Kindle's system log, not `cindro3.log`: on a Kindle
  it doesn't know, its warning quotes the start of the serial number (true since FBInk was added).
- **Touch:** after the kernel drops touch events (a busy moment), the app reads the panel's real
  state instead of inventing a lift; slotless panels lift the right finger.
- **Build:** the Cortex-A9 check now decodes divide instructions even in an A9-labelled program
  and checks the unstripped program (so data isn't mistaken for code); `llvm-strip` strips it.
- **Launcher:** a shutdown signal no longer shows "CindrO3 stopped" over the restored home screen.

## 2026-11-28

### Native app 0.32.0: the first public release

- **CindrO3 is on GitHub,** with a KPM repository: on a jailbroken Kindle, `;kpm add-repo` the
  manifest's address, then `;kpm update` and `;kpm install cindro3` (see the README).
- **It builds on its own:** the FreeInk SDK's UI, font and book libraries are bundled in
  `kindle/third_party/freeink-sdk` (MIT, with CindrO3's one change already made), so the separate
  SDK patch is gone. `./build.sh kpm` adds a new build to the KPM repository.
- **Docs for everyone:** a short front page with screenshots (made in the simulator, with made-up
  books and fics), the roadmap in `ROADMAP.md`, HOWTO.md's install, copying and troubleshooting
  steps written for anyone, and `kindle/README.md` on building. GPL-3.0 `LICENSE`.
- **Tidied:** three screens nothing could reach any more (a touch test, an old Recent list and the
  old full-screen Contents) are gone. The delete-confirmation card and its buttons are pixel art
  like the rest. The tests clear duplicate files that iCloud sync leaves in the build folder.

### Native app 0.31.2: Settings' buttons side by side

- **Back** and **User Manual** at the bottom of Settings now sit side by side in one row, instead
  of two full-width buttons stacked (more room for the settings).

### Native app 0.31.1: PIN Lock moves to Display

- **Settings has three tabs now:** Display, Reader and Library. **PIN Lock** and **Set / Change PIN**
  are the last rows of Display; the Controls tab (only those two) is gone.

### Native app 0.31.0: AO3 Library settings, and "Return to Kindle"

- **Settings > Library** (AvesO3's AO3 Library settings), a new tab:
  - **AO3 Folder:** index the whole Kindle (as before) or one folder, chosen in a folder picker
    (tap a name to look inside, then Use This Folder).
  - **Never Index:** tick folders indexing should skip.
  - **Hide Finished Fics:** Finished fics are left out of the AO3 Library's list.
  - **Index on Open:** Index New Books runs each time the AO3 Library opens from Home.
- **Statuses survive leaving the library:** a fic that indexing no longer looks at (another AO3
  folder, a Never Index folder) keeps its status and favorite, and has them again when it's back.
  Deleting a book still erases them.
- **The home menu's Exit is now "Return to Kindle".**
- The Settings tabs are narrower to fit four (test taps moved). Tests for the folder picker,
  indexing with an AO3 folder or Never Index (statuses kept), and Index on Open.

### Native app 0.30.1: Narrow margins reach the edge

- **Margins: Narrow** now puts the text 1 pixel from each edge of the screen (it was about 10).
  The other margins are unchanged. A new test checks how close the text comes to both edges.

### Native app 0.30.0: web links and full-screen pictures

- **Web links** in a book (an AO3 link in a fic's notes, say) open a **Web Link** screen: the
  address, a QR code to scan with your phone, and **Back to the Story**. The address is never
  logged. (The book engine files a web link under the chapter's folder; CindrO3 recovers the
  address from it.) Opening the Kindle's own browser is left for later.
- **Tap a picture** in a book to see it full screen (enlarged to fit, crisp, dithered for e-ink);
  a tap goes back. Works with Pictures: Show and Placeholder.
- The test tool `pgm_brightness.py` can sample every pixel (dithered pictures fooled its
  every-second-pixel sampling). New tests for web links and full-screen pictures.

### Native app 0.29.0: more text settings

- **Paragraph Spacing** (reader menu > Text): None, Normal (the book's own) or Extra (twice the
  book's), as AvesO3's Extra Paragraph Spacing. It scales the gaps the book's styling gives
  paragraphs and headings; a book with none has nothing to scale.
- **Embedded Styles:** On, or Off to ignore the styling written into each chapter (AvesO3's
  Embedded Style). Paragraph Style: Indented still sets the book's styling aside entirely.
- **Pictures:** Show, Placeholder (a pixel-art frame with "Picture" in it, where the picture goes)
  or Hide (AvesO3's Display / Placeholder / Suppress). The page keeps each picture's space either
  way, as the book engine always makes room for it.
- **Book's Style alignment isn't needed here:** the book engine already lets a book's own alignment
  win, and Paragraph Alignment only fills in where the book says nothing (the docs now say so).
- A new test book with a picture and paragraph margins, and a test for all three settings.

### Native app 0.28.0: privacy — delete behind the PIN, Remove from Recents, hide books from Home

- **Deleting a book takes the PIN** while PIN Lock is on: after **Yes**, the PIN pad asks ("Enter
  PIN to Delete"); **Cancel** keeps the book. (In a fic's menu and in Browse All Files.)
- **Remove from Recents** (AvesO3's "Remove from List"): long-press a book in the Dashboard's
  Recents. It leaves Recents and the home carousel (pinned books stay, as you chose them) until you
  read it again; the book itself is kept.
- **Books on Home: Hidden** (Settings > Display): Home shows no covers, titles or "Continue Reading"
  ("Books Hidden"); your books are all still in the AO3 Library. Random and Chosen Picture
  backgrounds still show; Book Cover falls back to plain white.
- **The Blank sleep screen's words:** "CindrO3" is twice as big, over "Kindles are for fanfics."
- New tests for all three privacy features.

### Native app 0.27.1: the app's name on the Blank sleep screen

- **The Blank sleep screen shows the app's name:** "CindrO3" with "Kindle Is for AO3 Fics" under it,
  centred on white. (The idea was "Cindr♡3", but Pixelify Sans has no heart character, so it's an
  O.) Nothing about what you were reading shows, and the wake scene is unchanged.

### Native app 0.27.0: the known issues

- **Names tidied:** the project now names only AvesO3 as its design source. The AvesO3 Picco repo is
  still named where it's used (the FreeInk SDK and test-font paths). In the code, "Picco pixels" are
  now "design pixels" (`designPx`, `kDesignDpi`), and the build's test-font variable is
  `AVESO3_FONTS` (was `PICCO_FONTS`). The KPM description is up to date.
- **Changing a fic's status no longer rewrites the whole AO3 index.** Statuses and favorites now
  live in a small file of their own (`cindro3/ao3/marks.tsv`), so marking a fic Reading, Finished,
  a favorite or For Later saves only that. The big index is written when indexing, adding or
  deleting. Your statuses come over from the index the first time.
- **Deleted books leave the Kindle's own library:** after you delete a book in CindrO3, the Kindle
  is asked to rescan its library once you exit (the same scan it does after USB), so the title and
  its thumbnail go away. (Needs checking on the device.)
- **New tests:** opening a book from the home screen's all-books Bookmarks list (it opens on the
  bookmarked page, not where the book was left), and statuses saved apart from the index (and gone
  when a fic is deleted).
- **Known-issue list brought up to date:** bookmarks already survive a text-size change (since
  0.11.1) and jumping via Contents has had a test since 0.16.1; only rotation on the real
  touchscreen is left, which can only be checked on the Kindle.

### Native app 0.26.1: a narrower PIN pad and pixel-art PIN dots

- **The PIN keys are half as wide** (the pad is now 3/8 of the screen's width instead of 3/4), with
  the same gaps between them, so the pad is more compact and harder to read over your shoulder.
- **The dots under "Enter PIN" are pixel art:** 5 x 5 blocks the size of the padlock's pixels,
  solid for each digit typed and an outline for the rest.

### Native app 0.26.0: pixel-art buttons and a smaller PIN pad

- **Every button is pixel art:** buttons, keys, tick boxes, tag pills and text fields have a stepped
  outline, one "pixel" thick (the same size as a pixel in the menu icons), with corners cut in
  blocks instead of curves, to match the icons, the wake scene and Pixelify Sans. The screens' own
  buttons (Back, Apply, Done, Home...) are drawn this way too; they still turn grey while pressed.
  (The pull-down pane's card, sliders and switches are still smooth, for now.)
- **A smaller PIN pad, for privacy:** the keys are now 1/16 of the screen's height (about 9 mm on
  a Paperwhite, down from 13 mm), so the pad is harder to read over your shoulder while staying
  easy to hit. The padlock, message, dots and digits shrink with it, and the keys' outlines match
  the delete key's pixel size.
- **Send to AvesO3 is listed as coming soon.** The Send to AvesO3 Firefox extension is meant to work
  with CindrO3 as it does with AvesO3, but the app can't receive fics over Wi-Fi yet, and AO3
  currently has EPUB downloads turned off. The README and HOWTO say so, and will say "works" once a
  fic has gone from the browser to the Kindle.
- **Docs rewritten for the app as it is:** HOWTO.md is one guide (install, connect, use, build); its
  "Use CindrO3" section is the built-in User Manual, now with Settings' three tabs, the PIN pad and
  no repeated items. The README has the feature list, the renumbered "What's left" and only the
  Kindles really checked. TODO.md is folded into "What's left".
- **Fixed** (from unfinished edits before this release): the AO3 Library's index code and the
  reading statuses had been cut out of the sources, the padlock icon had three short rows (read past
  their end), the build looked for the FreeInk SDK in the wrong folder, and the User Manual was
  built from a missing file. A PIN test that failed about 1 run in 1,000 (a random hash can
  contain "1234") now checks the hash properly.

## 2026-11-25

### Native app 0.25.0: pixel-art icons and wake scene, Pixelify Sans; a clean screen on opening

- **The interface font is now Pixelify Sans** (SIL OFL, chosen to match the pixel art):
  regular for text, bold for titles, at the same letter height as before. It's the "CindrO3
  Default" on the Fonts screen; Ubuntu and Noto Sans are still bundled and listed. Its licence is
  in the package (`fonts/OFL-PixelifySans.txt`). The keyboard's delete key now just says Delete (its
  ⌫ was in no bundled font, so it never showed).

- **Every icon is whimsical pixel art** now, in the spirit of the Favorite heart: a shelf of books
  (AO3 Library), a crystal ball (Dashboard), a book with a ribbon (Bookmarks and books in lists), a
  cog (Settings), an arched door (Exit), a folder with a heart, a scroll (Contents), a quill (Text),
  three twinkles (More), a padlock with a heart-shaped keyhole and a pixel delete key (PIN pad).
  Each is a 16 x 16 picture drawn with square pixels of a whole-number size, so it stays crisp;
  menu icons are a full text line tall so their pixels read. (`tools/preview_icons.py` draws them
  all on one sheet.)
- **The wake scene is pixel art** too: a pixel sword (gem pommel, wrapped grip, curled crossguard,
  shaded fuller) in a pond of block ripples that still flow and fade, an outlined crescent moon,
  and stars that twinkle between big and small. It still rises with your thumb and clears the
  water exactly when the swipe is long enough.
- **Opening from the Kindle library no longer ghosts its titles:** the app starts with a black
  flash (the e-ink reset), then its first screen in a full refresh, and a second one a moment later.
- **Waking is clean too:** after the swipe (or the right PIN), the screen you were on is redrawn
  with two full refreshes, so no ghost of the wake scene's frames (or the PIN pad) stays behind;
  the PIN pad itself also comes up with two.

### Native app 0.24.0: the project is now CindrO3, a fork of AvesO3

- **"AvesO3 for Kindle" is now CindrO3**, an independent fork of AvesO3 (by SiliconAves) and
  sapphicauthor's port of it. The app, its screens, the User Manual, its files, logs and
  data say CindrO3; AvesO3 is named only where it's credited as the fork's origin (README Credits,
  the manual's front page, licences) or as the design a feature follows, and in the Firefox
  extension's real name, Send to AvesO3. ("PyrO3" was considered first, but Pyro3 — an old version
  of the Pyro Python library — is on GitHub, and PyO3 is one letter off.) Entries below keep the
  names they had at the time.
- **Your data comes along:** the first time CindrO3 starts it renames the Kindle's `aveso3` folder
  to `cindro3` (settings, PIN, AO3 index, bookmarks, reading places, caches) — moved, not copied,
  and never over an existing `cindro3` folder. The indexer skips the old
  folder if it's still there.
- New names: KPM package `cindro3` (`;kpm launch cindro3`), the library shortcut `CindrO3.sh`, build
  variables `CINDRO3_*`. The old `aveso3` package and `AvesO3.sh` shortcut are left on the Kindle until you remove them (HOWTO).

### Native app 0.23.0: PIN Lock, and indexing books as they're opened

- **PIN Lock** (Settings > Controls), as AvesO3's: **Set / Change PIN** (the current PIN
  first, then the new one twice; a mismatch starts the new one again) and **PIN Lock** On/Off (asks
  for the PIN). While on, the app asks for the PIN when it starts (no book opens until it's right)
  and on every wake, in place of the wake swipe — on a number pad that looks like the Kindle's own:
  a padlock, "Enter PIN", four dots, and big 1–9 / 0 keys sized from the screen (a key is about
  13 mm tall on a Paperwhite), with delete and Exit (Cancel when setting) in the bottom corners.
  Your brightness is kept on waking; with nothing typed for 20 seconds it sleeps again. Nothing
  opens over it (no pane, no Back). Only a salted SHA-256 hash is saved (`pin_salt`, `pin_hash`),
  never the PIN, and the log never shows it.
- A book opened before it was indexed (from Browse All Files, or copied on since the last pass)
  is added to the AO3 Library index when it opens. (Opened books now show Book Status in the
  reader's More panel, so its rows sit one higher; the tests' taps moved with them.)
- **Swipe back**, as AvesO3: anywhere there's a Back button (or Cancel / OK), a swipe in from
  the left edge or up from the bottom edge does Back. With the reader menu or the AO3 Library's
  pane open, a swipe from the left puts it away (as a swipe down) and a swipe up from the bottom
  is Back (the reader: out of the book, to where it was opened). The AO3 Library's bottom swipe
  still opens its pane; list screens still page with ordinary swipes.

### Native app 0.22.1: a linked User Manual, and Title Case in it

- The User Manual's front page lists its topics as links: tap one to go to it (Back to Where You
  Were returns). Its topic names and the labels it mentions are in Title Case, as in the app.
- Links in any book (a contents page, footnotes) now open the link nearest your tap, not the first
  within reach, so a tight list of chapter links opens the one you touched.
- A few leftover labels fixed: "AvesO3 Default (Ubuntu)", "(Can't Be Used)", and the empty
  bookmark list now says to tap Bookmark This Page.

### Native app 0.22.0: the User Manual in Settings

- **Settings > User Manual** opens a guide to the app in the reader: a chapter per topic (the reader
  menu's Contents lists them). It's made from HOWTO.md's "Use the native app" section each time the
  app is packaged (`tools/make_manual.py`), so it always matches the app. It isn't added to Recents
  or the AO3 Library.
- A code check (the compiler's static analyzer and a spelling pass over every word the app shows)
  found no bugs or typos.

### Native app 0.21.1: Title Case throughout

- Every label in the app — buttons, menus, settings and their values, tabs, headers — is in Title
  Case ("Interface Text Size", "Back to the Previous List"); messages that are sentences end with
  punctuation.
- **Sleep Screen** choices are now **Blank**, **Math-Made Cover** and **Random Sleep BG**.

### Native app 0.21.0: AO3 page QR, Show Series, cleaner refreshes

- **Show AO3 Page QR** in a fic's menu (AvesO3's): its AO3 address as a QR code to scan with a
  phone — leave kudos and a comment, or check for new chapters — with "Chapters on device". (The
  QR code maker is Richard Moore's QRCode, MIT, as AvesO3 uses; kept in
  `kindle/third_party/qrcode`.)
- **Show Series** in a fic's menu: the series' parts in your library, the next one marked.
- **No more ghosts from panes:** opening, closing or resizing the pull-down pane, the reader menu
  or the AO3 Library menu gives a full refresh at once **and another a moment later**; everything
  on the home screen is drawn with full refreshes.

### Native app 0.20.1: bookmark details; hyphenation on or off

- **Bookmarks show where they are:** each bookmark keeps its chapter's title and the first words of
  its page (as AvesO3's), shown in this book's Bookmarks list and in the all-books list (book,
  then chapter and "first words…"). Bookmarks made before show their chapter number. Deleting a
  bookmark erases its words from the book's record too.
- **Hyphenation** on or off (reader menu > Text), applied live and remembered.

### Native app 0.20.0: pictures for the home and sleep screens

- **Home background** (Settings > Display) now cycles **Book cover**, **Random picture** (a new one
  each time you come back to the home screen), **Chosen picture** (pick one under **Choose
  picture**) and **None**. Pictures are PNG or JPEG files in the Kindle's **sleep** folder (or
  **.sleep**, as AvesO3), copied over USB; with none there, Random uses fresh generated art.
- **Sleep screen** (Settings > Display): **Blank** (the private default), **Generated art** (new
  each time), or **Random picture**. Nothing on it has to do with what you're reading; the wake
  slider keeps its white border over any of them.
- Pictures are read with the book engine's own PNG and JPEG decoders, shrunk while decoding (big
  photos use little memory), and cropped to fill the screen.
- Tests: `test_picture` (PNG and JPEG), `pictures_script`.

### Native app 0.19.0: the Raincloud home screen

- **The home screen's background is the carousel's middle book** (its cover, or its generated art),
  cropped to fill the screen, as AvesO3's Raincloud theme: the interface is drawn on white, then
  the picture laid in around it, with a **white border of at least 4 px** round every button, icon,
  cover and letter so everything stays readable over any picture.
- **Settings > Display > Home background:** Book cover (the start) or None. Random and chosen
  pictures (from the Kindle's sleep folders) come next.
- Generated covers also show the author (from the book's own record) when it isn't in the AO3
  Library; the moiré style has proper contrast.

### Native app 0.18.1: generated covers

- **Books without a cover picture get their own art** on the home carousel: grayscale math art in
  one of six styles — flow lines, Truchet tiles, moiré rings, Voronoi glass, plasma clouds, or a
  starfield with a moon. It's made from the book's title and author (or its AO3 work id), so a book
  always gets the same picture, on any Kindle, even after a reinstall; a re-download or a stray
  space in the title doesn't change it, and two fics both called "Home" look different. A series
  shares one style and tone, so its parts look like a set. No settings.
- On those covers the **title is bold near the top** and the **author near the bottom**, each on a
  small white plate so it reads over the art.
- Test: `test_gencover` (same title, same picture; series share a style; every style has range).

### Native app 0.18.0: printed-book paragraphs; no header in the AO3 Library

- **Paragraph style** (reader menu > Text): **Book's own** (as the book has it) or **Indented** —
  the printed-book look most fiction has: no blank line between paragraphs and each paragraph's
  first line indented. AO3 downloads put a blank line around
  every paragraph, and many works also have blank lines typed as empty paragraphs; Indented
  removes both (an AO3-style test chapter goes from 11 pages to 5). Headings keep their spacing;
  reading positions and bookmarks are unaffected. Remembered.
- The book engine (FreeInk SDK) gained an opt-in `skipBlankParagraphs` layout option for this —
  off by default, so the AvesO3 Picco repo's builds are unchanged; the change is kept in
  `kindle/patches/freeink-sdk-skip-blank-paragraphs.patch`.
- **The AO3 Library has no header bar any more:** the whole screen is fics under one status line
  (which names the fandom while you filter to one). At Medium, 6 fics fit on a page. On this
  screen the pull-down pane opens by swiping down from the top edge (a tap up there is the first
  fic).
- Test: `paragraph_script` with a made-up AO3-style book (`make_paragraph_book.py`).

### Native app 0.17.2: smaller titles in the AO3 Library

- Fic **titles** in the AO3 Library (and Dashboard, Series) are **bold at the description's size**
  (they were the header's size), and the **AO3 square** is exactly as tall as the title and author
  lines together, its letters a little larger inside. Shorter cards: more fics per page.

### Native app 0.17.1: status bar settings and time left

- **Settings > Reader > Status bar** (AvesO3's Customise Status Bar): the line under the page shows
  the **title** (book, chapter or hidden), the **chapter page count**, the **book's percent**, **time
  left** (in the chapter or the book), a **progress bar** along the bottom (book or chapter; thin,
  medium or thick), the **battery** (a small drawn battery and its percent) and a **clock** (right or
  left). Tap a row to change it; remembered.
- **Time left** comes from your own reading speed, learnt from page turns (ignoring quick flicks
  and breaks over 5 minutes) and remembered; it appears after a few pages.
- Fixed before it could bite: the app had one more action handler than FreeInkUI's table held (a
  button would have silently stopped working); the guard caught it in testing and the table is
  now 96.
- Test: `statusbar_script`.

### Native app 0.17.0: footnotes, and Go to %

- **Footnotes and links:** tap a note mark (or any link inside the book — a contents page, "see
  chapter 3") and the book goes there. The status line then says **‹ Back to where you were**;
  tap it (or More > Back to where you were) to return. Notes inside notes come back one at a time.
  Links that lead outside the book are ignored.
- **Go to %** (More > Go to %, AvesO3's percent picker): steps of 1 and 10, a track to tap or
  drag, then Go.
- Tests: `footnote_script` (with a made-up book, `make_footnote_book.py`), `gotopercent_script`.

### Native app 0.16.1: Contents in the reader menu, and its icons

- **Contents** is now a panel in the reader menu, as on AvesO3: the book's chapters, 8 at a
  time (‹ › to page), nested ones indented, the one you're in **bold**; tap one to go there.
- The menu's tabs have AvesO3's icons: a list for Contents, a **T** for Text, three dots for
  More.
- Test: `contents_script`.

### Native app 0.16.0: the End of Book screen

- **Turning past a fic's last page** shows AvesO3's End of Book screen: the title, "Book 2 of
  *Series*", "by author"; **End of Book** for a completed fic, or **Current End Reached.** for a
  work in progress; **Series**, Back to the AO3 Library, Home and Back to the story; and AvesO3's
  reminder to leave kudos and a comment on AO3.
- Reaching the end marks the fic **Finished** (complete) or **Waiting for Chapter** (a work in
  progress, so it's in the Dashboard's WIPs), and takes it off the For Later list. Other books in
  the AO3 Library are marked Finished.
- **Series:** the parts of the series in your library, in order, with what's next ("Next: Book 3,
  …"); tap one to read it.
- Test: `end_of_book_script`.

### Native app 0.15.0: the Dashboard and For Later

- **Dashboard** on the home menu (AvesO3's order: AO3 Library, Dashboard, Bookmarks, Settings,
  Exit), with AvesO3's tabs: **For Later**, **New Chapters** (fics marked New Chapter
  Available), **WIPs** (fics Waiting for Chapter) and **Recents**. It opens on the first tab with
  something on it. Fics show as AO3 Library cards; tap to read, long-press for the fic's menu
  (which comes back to the Dashboard).
- **For Later:** a queue of up to 10 fics, oldest first (`aveso3/ao3/later.txt`). A fic's menu
  has **Mark for Later / Remove from Later List** with how full it is ("3/10"); its AO3 square
  shows its number in the queue. Choosing another status takes it off the list, and deleting a
  book takes it off too.
- Tests: `dashboard_script`, and the queue rules in `test_ao3_library`.

### Native app 0.14.1: tighter AO3 Library cards

- **More fics per page:** the space inside and between cards is cut to just enough that nothing
  touches (top 4, under the title 4, around the pills 4, under the summary 2, bottom 6 design px),
  and the pills fit their text. At Medium, 5 fics fit on a page (was 4).
- **A smaller AO3 square:** each quarter is about three quarters of a small line, with its letters
  in their own smaller size so they sit inside with room to spare and stay legible at every
  interface text size. The EPUB / TXT badge uses the same size.

### Native app 0.14.0: AvesO3's reader menu, live text settings, orientation, auto turn

- **The reader menu is now AvesO3 / CrossPoint's toolbar.** Tap the middle of the page or swipe up
  from the bottom edge: a sheet over the page with the **chapter scrub row** (‹ previous chapter,
  a progress track — tap or drag to jump anywhere in the book — next chapter ›), the chapter and
  "page 2 of 4 · 10%", and **Contents · Text · More**. Swipe down or tap the page to put it away
  (a full refresh, no ghosts).
- **Text** panel: Reading font, **Font size** (15 steps, 7–32 pt), **Line spacing** (Compact,
  Tight, Normal, Wide, Extra Wide — wider and tighter than AvesO3's, for the big screen),
  **Margins** (Narrow to Extra Wide) and **Paragraph alignment** (Justify, Left, Center, Right),
  each with − / + steps. **Every change shows at once** on the page behind the menu — no waiting
  for the menu to close. All are remembered.
- **More** panel: Bookmarks, Bookmark this page, Night mode, Frontlight, **Orientation**,
  **Auto turn pages**, Book status (for AO3 Library books), File Browser, Go home.
- **Reading orientation:** Portrait, Landscape, Upside down, Landscape (left). The reader, its
  menu and your touches all turn; the rest of the app (and the sleep and wake screens) stay
  upright. Remembered, and the book reopens turned.
- **Auto turn pages:** Off, 1, 3, 6 or 12 pages a minute, as on AvesO3 (for this reading
  session); a touch starts the wait again.
- Tests: `orientation_script`, `autoturn_script`; reader, bookmarks and delete scripts use the
  new menu.

### Native app 0.13.0: the AO3 Library's menu pane; a notice when a book won't open

- **More room for fics:** the AO3 Library's buttons moved into a **menu pane** that slides up from
  the bottom — tap **▲ Menu** at the bottom, or swipe up from the bottom edge (a swipe up anywhere
  else still turns the page). It holds Sort, Sort & Filter, Index New Books, Browse All Files and
  Home (and Back to the previous list after tapping a tag). Opening and closing it cleans the
  screen (a full refresh), so nothing ghosts; tap above it or swipe down to close it. A single
  small line under the header shows the count, page, sort and "Filtered". At the Medium text size
  4 fics fit on a page; at Large, 3–4.
- **A book that won't open says so:** a notice explains it couldn't be opened and why, that it's
  been noted in `aveso3/ao3/failures.log`, and taken out of the AO3 Library — the file stays on
  the Kindle. Books that can't be opened aren't listed in the AO3 Library at all (they're still in
  the failures list after indexing); one the reader couldn't open is only looked at again if the
  file changes.
- **"Back to the Archive" is now "Home".**
- Tests: `notice_script`; the AO3 scripts use the menu pane.

### Native app 0.12.2: swipe back from a fic's first page

- **Opened a fic by mistake?** On a book's first page, swipe in from the **left edge** and you're
  back where you opened it (the AO3 Library, File Browser, Bookmarks…), in the same place. Only a
  swipe starting at the edge counts, so taps on page one still do what they did.
- A book that can't be opened now returns you to where you tapped it, instead of the File Browser.
- Test: `edge_back_script` (open a fic from the AO3 Library, swipe back from the edge).

## 2026-11-24

### Native app 0.12.1: readable books are never called broken; fixes from a bug check

- **Fixed: ordinary EPUBs were listed as "couldn't be read".** The indexer refused any book with a
  `META-INF/encryption.xml`, but publishers' and Calibre's EPUBs often have one only to scramble
  their embedded *fonts* — that isn't DRM, and the reader opens them fine. Now only encrypted text
  (real DRM) counts, by the book engine's own rule. And when the indexer's quick read trips on
  anything else (an unusual contents list, a very big book), the book engine — the reader's own way
  of opening books — gets a second look; if it opens the book, it's listed normally with its title,
  author, words and chapters (or as an AO3 fic, if it is one). Only a book the engine can't open is
  marked, and the wording no longer says it's damaged: "DRM-protected", "can't be opened (not a
  zip file)", "too big to open". Books marked before are looked at again by the next Index New Books.
- **Fixed (found in a bug check): indexing could drain the battery while the Kindle slept** — it
  paused, but the app kept checking without a rest, as fast as it could.
- Each screen can hold more tap targets (160), so small text on a big Kindle never loses buttons.
- The Sort drop-down is as wide as its longest choice (no more "Recently…"), and uses two columns
  if one wouldn't fit the screen. It closes when you leave the library.
- Tapping a tag you're already filtered to doesn't add a "back" step. Reindex Book on a file that's
  gone says so.
- Tests: three new made-up books — fonts-only obfuscation (listed), text encryption (DRM), and a
  huge zip directory (opened by the engine's second look).

### Native app 0.12.0: choose the interface text size

- **Settings > Display > Interface text size**, right under Interface font: **A−** and **A+**
  step through Smallest, Small, Medium, Large (the default, twice AvesO3's size, as before) and
  Largest. Smaller text fits more on every screen — on the AO3 Library page about 5 fics instead
  of 3 (6 books instead of 4 when some have no summary). The reader keeps its own sizes. The
  choice is remembered (`ui_text_size` in `settings.cfg`); the font list, buttons, panes and
  carousel all re-measure at once.

### Native app 0.11.2: the AO3 Library indexes the whole Kindle

- **Index New Books looks through the whole Kindle drive** (everything you see over USB), not just
  `documents`: any EPUB or TXT in any folder of yours is found, AO3 fic or not. It skips the
  system's folders at the top of the drive (`system`, `extensions`, `kmc`/`kpm`,
  `aveso3`, `mrpackages`, `libkh`, `linkss`, `linkfonts`, `usbnet`, `fonts`, `screensaver`,
  `updates`), other readers' folders, hidden folders and files, `.sdr` folders and Windows' `System Volume
  Information` / `$RECYCLE.BIN`.
- Test: a pretend drive with books in `documents/` and a folder of your own (found) and in system
  folders (skipped); TXT words and chapters.

### Native app 0.11.1: bookmarks survive a text-size change

- **Fixed: after changing the text size, a bookmarked page lost its corner tab** and "Add bookmark"
  could add a near-duplicate. A bookmark is now "on this page" anywhere from the page's first
  letter up to the next page's, so it's found after the text re-flows, and Remove bookmark removes
  it. (Unit-tested in `test_bookmarks`.)

### Native app 0.11.0: a Sort drop-down, tap a tag to filter, Fandom and Character

- **Sort drop-down** at the top left of the library: Title A–Z / Z–A, Author A–Z / Z–A, Shortest
  First, Longest First, Recently Updated (AO3's updated date), Newest / Oldest Added, Series and
  Fandom A–Z. It applies at once; tap anywhere else to close it.
- **Tap a fandom or tag pill** on a card to show just the fics with it. The bottom button then
  reads **Back to the previous list** and takes you back (filters and page), one step per tap.
  A tapped tag shows in Sort & Filter as **Tag** (clear it with ×).
- **Character** filter in Sort & Filter (AO3's Characters filter): pick one from a list with
  counts, narrowed to your fandom if you've chosen one. **Sort by Fandom** too.
- "Back to the bookshelf" is now **"Back to the Archive"**.
- The count sits between the two buttons ("17 books · 1/4", "3 of 17" while filtered).
- Tests: Fandom sort, Character filter and its list, saving them; `ao3_sort_script` (drop-down,
  tag tap, Back).

### Native app 0.10.1: other books get counts and covers

- **Books that aren't AO3 fics show chapters and words** like the fics ("Chapters: 3   Words: 2,550
  EPUB (not AO3)"): an EPUB's words are counted from the whole book while indexing, and every spine
  file with real text (50+ words) counts as a chapter; a TXT file's chapters are its "Chapter …"
  lines. Books indexed before this are read once more to get their counts. (PDFs, once the reader
  can open them, will show a page count.)
- **Their covers:** a book that isn't an AO3 fic but has a cover shows it where the AO3 square
  would be (AO3 fics keep the square: it's where their rating, status and warnings are).
- Tests: word counting, TXT chapters, and a non-AO3 EPUB's counts.

### Native app 0.10.0: Sort & Filter, and a fic's menu

- **AO3 Library entries look like AvesO3's:** the square beside the title (in the bold header font)
  and "author • 2 of *Series*"; the fandom as a dark pill and the first tags as outlined pills; up
  to three lines of summary; then "Chapters: 5/?   Words: 23,456   Updated: …". Each card is as tall
  as what it shows, so a page holds as many as fit (three on the Paperwhite).
- **Sort & Filter** (the button at the top right; it turns black and says "Filtered" while a filter
  is on, and the header names the fandom). As on AvesO3, nothing changes until **Apply**:
  - **Fandom** (with how many fics each has; a crossover counts in all its fandoms), then
    **Relationship** in that fandom, or **None** for gen fics;
  - **Title starts** / **Author starts:** a keyboard-shaped grid of letters to tick (É counts as E);
  - **Status:** Favorite, Unread, Reading, Finished, Waiting for Chapter, New Chapter Available,
    WIP, Completed in AO3 — any tick in a group matches; **Combine** All or Any across groups;
  - **Text or tag**, typed on a new **on-screen keyboard**: words (any one is enough), "a phrase"
    in quotes, and -word to leave fics out; it looks through titles, authors, series, fandoms,
    relationships, characters and tags;
  - **Sort by** Title, Author, Word Count, Date Added or Series (parts in order); **Order**.
  - Each choice has a **×** to clear it, and **Clear all**; the top line says how many fics the
    choices would show. Your choices are remembered (`aveso3/ao3/view.cfg`).
- **Long-press a fic** for its menu (AvesO3's book menu): **Mark as Favorite** (a heart),
  **Book Status** (pick one of the five), **Reindex Book**, and **Delete** (asks first, then the
  same full wipe as the File Browser's).
- **Opening an unread fic marks it Reading**, as on AvesO3.
- **Deleting a book leaves no trace in the AO3 Library either:** its index row (title, tags,
  summary) and its lines in `failures.log` are erased too. The index stays on the Kindle; nothing is
  sent anywhere.
- **Every book is listed, not just AO3 fics:** EPUBs without AO3 formatting, plain-text (TXT) files
  and even files that couldn't be read appear in the same alphabetical list, each with what could
  be found (an EPUB's own title, author, description and subjects; otherwise its file name), a
  file-type badge (EPUB, TXT) where the AO3 square would be, and "not AO3 formatted", "plain text"
  or "couldn't be read". Status, favorite, letters and search work on them; the fandom filter and
  WIP / Completed (AO3 details) leave them out.
- **The header reads "Archive of Our Own Library"** when it fits with your font, otherwise
  "AO3 Library" (and the fandom's name while you filter to one).
- Index New Books and Browse All Files share one row to leave room for the fics — or stack, when a
  wide font wouldn't fit their names; the Sort & Filter button grows to fit its name too.
- Fixed: "bold" text (the chosen Settings tab) wasn't bold — the body font has no bold, so bold
  text now uses the bold header font.
- Tests: `test_ao3_query` (every filter, sort and search rule, and saving the choices); the indexer test checks a delete erases the book
  from the index and the failures log; `ao3_script` drives the whole thing in the simulator.

### Native app 0.9.0: the AO3 Library, AvesO3's home menu, and Settings

- **The AO3 Library** (port of AvesO3's Ao3Librarian and AO3 Library, resized for the Kindle). The
  app reads each fic's details from the book itself — the AO3 preface page of AO3-downloaded EPUBs,
  or FanFicFare's title page: rating, warnings, fandoms, relationships, characters, tags, series and
  part, words, chapters, complete / in progress, dates, summary and work id.
- **Index New Books** looks through the `documents` folder one book at a time, with a progress bar
  and a **Stop** button, then shows what it found (new, updated, unchanged, other books, couldn't
  read, gone) and up to 10 books it couldn't read. Unchanged books are skipped, changed ones re-read,
  moved or deleted ones dropped, and your status and favorite are kept. Hidden `._` files and `.sdr`
  folders are skipped; failures go to `aveso3/ao3/failures.log` (kept small). The index is
  `aveso3/ao3/index.tsv`, saved crash-safely every 100 books and at the end. No book limit.
- **AO3 Library rows:** AvesO3's four-quarter square (rating; your status; warnings; a tick for
  complete or a cross for in progress), the title, "author • 2 of *Series*", and "fandom · words ·
  Chapters 5/?". Tap to read; swipe for more pages.
- **The home menu follows AvesO3:** AO3 Library, Bookmarks, Settings, Exit. The file browser moved
  into the AO3 Library as **Browse All Files** (and the reader settings tile "Library" is now
  "File Browser"). Recent books are the carousel; the Touch test is gone from the menu.
- **Settings**, laid out as AvesO3's: tabs (Display, Reader) and a row per setting with its value
  on the right. Display: Interface font, Home screen (Carousel / List), Night mode. Reader: Reading
  font. The font list opened from here returns to Settings.
- The app reopens on Settings or the AO3 Library if that's where you left it.
- **Guard against lost buttons:** the UI library silently drops action handlers and hit targets past
  its fixed limits (an overflow once broke the carousel, Back and Exit). The limits are now roomier
  (96 targets / 48 handlers) and the simulator fails loudly if a screen ever goes over.
- Tests: the indexer and scraper unit tests (`test_ao3meta`, `test_ao3_library`, with made-up fics
  from `tests/make_ao3_books.py`); the script tests' taps moved to the new menu (persist now checks
  that Settings comes back; delete goes AO3 Library → Browse All Files).

### Native app: wake fixes from the device log, flowing ripples, gentle light, faster Exit

- **Fixed: the wake screen popped up by itself after sleeping**, and the Kindle kept waking itself.
  The device log showed why: falling into deep sleep, this Kindle reports `readyToSuspend` (counting
  down 10, 8, 7, 6…), which the backup check counted as awake — so it showed the wake screen, whose
  timeout then "pressed" the power button, which *woke* the Kindle, round and round. Now only
  `active` counts as awake, and the power button is only pressed when the Kindle really is awake.
- **The wake signal on this Kindle is `goingToPasswdDlg`,** never `outOfScreenSaver` (it has a
  passcode set, so it wakes toward its own password screen, which can't show while AvesO3 runs). The
  app now treats that as the wake, so the wake screen appears at once instead of after a few
  seconds. The Kindle's housekeeping wakes while still asleep (`wakeupFromSuspend`,
  `readyToSuspend`) are no longer mistaken for wakes.
- **The ripples flow the whole time** the wake screen is up: rings are born at the blade, drift
  outward and fade (a gentle fast refresh every 0.6 s), and spread wider as you pull the sword up.
- **Waking doesn't blast light any more:** the wake screen uses your brightness and warmth (from
  the app), re-applied the moment it wakes and again a moment later and on unlocking, whatever level
  the Kindle chose. On Kindles with a light sensor (Voyage, Oasis 2/3, Paperwhite 5 Signature,
  Scribe, Colorsoft — detected via powerd's `alsLux`), whose auto-brightness may be on (that switch
  can't be read), the app follows the Kindle's level but never lets it wake brighter than yours. The
  log records what the Kindle had and what was done.
- **Exit answers at once:** "Closing the book..." appears the instant you tap Exit, the power
  listeners are stopped immediately (killed, not asked — one could keep closing waiting for its next
  event), and `launch.sh` starts the Kindle's home screen first and no longer saves and restores an
  old screenshot of it. Each step of closing is timed in `aveso3.log`, to find any remaining delay.
- New tests: `popback_script` (readyToSuspend is asleep: no pop-up; a real wake still works),
  `light_wake_script` (bright wake without a sensor → your level; dim auto wake with a sensor → the
  Kindle's; bright wake with a sensor → yours), `exit_script` (goodbye page at once, app closes).
  New simulator lines: `settle`, `wakebright N`, `wakesensor N`.

### Native app: the wake slider becomes a sword in a moonlit pond

- **Pull the sword from the water to wake:** a mildly ornate sword stands point-down in the pond —
  an outlined blade with a fuller down its middle, a crossguard with curled ends and a gem, a wrapped
  grip and a pommel with a gem. At rest the hilt and a little blade stand above the water. Swiping up
  pulls it out; its tip clears the surface exactly when the swipe is long enough to unlock.
- **The moon and stars** are now fixed in the sky above, off to the side so the rising sword
  never crosses them.
- **The ripples move when you swipe:** still at rest, they spread wider as the sword comes up, as if
  pulling it out stirs the water. The ripples' far halves pass behind the blade and their near
  halves in front of it, so it really stands *in* the water.
- Still "Swipe Up / Adventure Awaits", 8 seconds, and the 4-pixel white border (the test passes on
  the new drawing over solid black).

### Native app: a bigger reading status line

- The status line at the bottom of a book (chapter on the left, page and percent on the right) is
  now **20 design pixels** (was 16, originally 15) — about 26 real pixels on the Paperwhite, scaled the
  same way on every Kindle — so it's easier to read. The right-hand slot is wider to match, so long
  books' "123 / 456   100%" isn't cut off. Pages hold a line or so less text as a result.

### Native app 0.8.0 — private sleep, deleting books

Bumped to **0.8.0** (in `package/manifest.json`; it reaches the Kindle with the next install). Since
0.7.0: sleep blanks the screen and the app stays running through it; waking shows the swipe-up wake
slider ("Swipe Up — Adventure Awaits", a crescent moon rising from still water, a 4-pixel white
border over any picture, 8 seconds to swipe); a missed wake event can no longer strand the Kindle;
long-press a book to delete it and every trace of it; the home Bookmarks list's delete dialog and
always-present Back buttons; looser long presses. All the dated entries below.

Docs: `kindle/README.md` rewritten (it still described the 0.1.0 "Hello Kindle" step and said the
power button closes the app); the project README's plan now ends in one prioritised **"What's left"**
list (known issues, then function, privacy, looks, later).

### Native app: a 4-pixel white border keeps the wake slider visible on any sleep picture

- The wake slider's words, moon, stars and ripples now keep a **white border of at least 4 screen
  pixels in every direction** over the sleep picture (it was Raincloud's rounded octagon, slightly
  thinner on the diagonals, and narrower on lower-resolution Kindles). So "Swipe Up / Adventure
  Awaits" stays readable over dark or busy pictures. Areas the slider encloses (the moon, the water
  inside the ripples) stay white, as in Raincloud.
- `outline.h` now stamps a round brush around the edges of the ink instead of growing an octagon.
- New test: the wake screen is drawn over a blank and over a solid black sleep background, and a
  checker (`tests/check_border.py`) confirms every pixel within 4 px of the slider is white over the
  black (and fails, as it should, when asked for 6 px). A computer-only test switch,
  `AVESO3_SLEEP_TEST=black|stripes`, fakes a sleep picture; it isn't in the Kindle build.

### Native app: the wake slider — a moon rising from still water, and 8 seconds to swipe

- The words now read **"Swipe Up"** (bold) and **"Adventure Awaits"** below it, centred, in the
  interface font you chose.
- **The water stays still** (moving water didn't make sense): three flattened ripples form a
  horizon near the bottom edge. A larger **crescent moon** rests on it with its foot in the water,
  between two fixed stars.
- **Swiping up lifts the moon** out of the water and into the sky; it reaches the top exactly when
  the swipe is long enough to unlock, so "moon fully up" means "let go". Let go early and it sinks
  back. The ripple pulse and the teardrop are gone.
- **8 seconds to swipe** (was 5) before it goes back to sleep.

### Native app: the wake slider becomes a water drop with ripples, and it moves

- The wake line reads **"Swipe to return to your adventure?"**
- The rounded dashes became **water ripples**: a teardrop pointing up (which way to swipe) near the
  bottom edge, with three flattened rings around it that fade as they spread, like a drop on a pond.
- **It moves now** (gently — it's e-ink): while waiting, the ripples pulse outward every 0.7 s; when
  you put your thumb on the drop and drag up, the drop and its ripples follow your finger (a few fast
  refreshes a second). Let go far enough up and it unlocks; let go too soon and the drop sinks back.
- The power test now also checks a slow drag unlocks and that the slider animates.

### Native app: fixed — waking the Kindle could leave it stuck on a blank page

- **The bug:** after sleeping, the Kindle woke but the app never heard the "waking up" event, so it
  kept the blank sleep page and ignored every touch — the Kindle looked frozen until a restart. The
  device log showed only "going to sleep" events, no wake.
- **The fix — the app can no longer be stranded, whatever the firmware sends:**
  - While asleep, the app asks the Kindle's power service directly whether it's really asleep
    (`lipc-get-prop com.lab126.powerd state`). If the Kindle is awake, the wake
    screen appears. It checks after a 4-second settling time, then every 1.5 s (every 10 s after a
    minute); a real suspend freezes the app, so this costs nothing while properly asleep.
  - A touch while "asleep" triggers the same check at once (and if the state can't be read, the touch
    counts as awake — never stranded).
  - More wake names are accepted (`exitingScreenSaver`, `wakeupFromSuspend`), the listeners use
    the never-time-out form (`-s 0`), and a third listener logs every power event the Kindle
    sends (`power event: ...` in `aveso3.log`) so we can see what this firmware really does.
  - Going back to sleep after 5 seconds only presses the power button if the Kindle is really awake
    (pressing toggles, so pressing while asleep would wake it).
- New regression test (`tests/stuck_script.txt`, with a `wakequiet` script line that wakes the
  pretend Kindle without an event): a touch brings the wake screen, and so does the state check with
  no touch; both then unlock to the same page.
- Test cleanup in `build.sh` no longer uses bare globs (zsh errors when nothing matches).

### Native app: the wake slider asks "Return to Your Adventure?"

- The wake slider's line now reads **"Return to Your Adventure?"** (was "Swipe up to wake the story").

### Native app: private sleep, a wake slider, and deleting books

- **Sleep is private now.** The power button (or the sleep timer, or the cover) used to close the app
  without redrawing, so the page stayed on the e-ink while the light went off. The app now stays
  running through sleep: it saves your place, replaces the whole screen with the
  sleep background (a blank page for now) with a full refresh, and ignores touches while asleep.
- **Waking needs a swipe**, like the Kindle's own: a wake slider appears — a little crescent moon and
  two stars, "Swipe up to wake the story", rising dashes over a handle at the bottom edge. Swipe up
  from the bottom to return to exactly where you were. Taps don't unlock. With no swipe within 5
  seconds it presses the power button for you and goes back to sleep.
- **The wake slider follows Raincloud's rule for drawing over a background** (new `src/outline.h`,
  ported from AvesO3's `composeOutlinedBackground`): the slider is drawn on white, then the sleep
  background is laid back in around it with a white outline, so it stays readable over any picture.
  That's the groundwork for sleep pictures (see README "Ideas for later").
- **Delete a book:** long-press a book in the Library (or Recent books) for "Delete this book for
  good?" Yes erases, as a privacy feature: the book file, its page and cover cache, its reading place
  and bookmarks, any `.sdr` sidecar next to it, and every mention in the settings (recent,
  pinned, last book). The log records that a book was deleted but not which. Folders can't be
  deleted this way. (The Kindle's own library may list the title until it next rescans.)
- **Fixed before it shipped:** a book's internal id includes its file size, and the first version of
  the wipe deleted the file before working out the id — so it missed the place file and cache. It now
  works out every path first, and a new test checks that nothing is left behind.
- Power events come from two `lipc-wait-event` listeners (`goingToScreenSaver`, `outOfScreenSaver`),
  one per event; going back to sleep uses `lipc-set-prop -i com.lab126.powerd powerButton 1`.
- New tests: `test_outline` (the compositor), `tests/power_script.txt` (blank sleep, ignored touches,
  5-second timeout, tap doesn't unlock, swipe does, same page after), `tests/delete_script.txt` (every
  trace of a deleted book is gone). The simulator gained `sleep`, `wake` and `wait MS` script lines.

### Native app: fixes — the home Bookmarks list, Back buttons, and long presses

- **Fixed: long-press did nothing on the home Bookmarks list, and you could get stuck there.** The
  delete dialog's drawing code had been placed in the Contents screen by mistake, so on the home list
  a long press armed an invisible dialog — which also hid the Back button, trapping you. The dialog
  now draws on the right screen.
- **Back buttons are always there** on the bookmark lists (never hidden), and while the delete dialog
  is open, Back simply closes it. They read **Back to the story** (a book's Bookmarks, Contents) and
  **Back to the bookshelf** (the home Bookmarks list) — a little friendlier than "Back".
- **Long presses are more forgiving.** A fingertip drifts while held on the Kindle's big screen; the
  stillness allowance went from about 3 mm to about 6 mm (the same as a tap), so holds register as
  long presses instead of taps (pinning, bookmark deleting, the reader corner).
- The list hints were shortened so they fit on one line, and the home list's "Ch N  NN%" label no
  longer clips.
- The app now writes long presses and bookmark changes to `aveso3.log`, to help debug on the device.
- New regression test (`tests/bookmarks_script.txt`): corner long-press adds a bookmark; on the home
  list, No keeps it, Yes deletes it; Back goes home.

### Native app: delete bookmarks, and a corner bookmark toggle

- **Long-press a bookmark** in either list (a book's own list, or the home all-books list) to delete
  it: a "Are you sure you'd like to delete this bookmark?" dialog with **Yes** / **No**. Yes removes
  it and saves; No just closes. While the dialog is up the list behind it is inert (only Yes/No
  respond).
- **Long-press the top-right corner** of a page in the reader to add or remove this page's bookmark
  silently — the corner tab just appears or disappears, no menu needed. (The tab's look is due a
  touch of whimsy later.)

### Native app: all-books Bookmarks screen, and a pin fix

- **Pinning now works.** Long-pressing a carousel cover did nothing before: the UI framework drops a
  long press on a hit target that only accepts taps, and the covers were tap-only. They now accept a
  long press too, so pinning registers — the pinned book jumps to the front and shows its corner dot.
- **"Bookmarks" on the home screen** gathers the bookmarks from *every* book in one list; tap one to
  open that book right at that place. Each book's file path is now saved alongside its bookmarks so
  the list can reopen it.
- **Automatic cleanup:** when a book's file is gone (deleted, moved), its saved bookmarks and reading
  position are removed the next time the Bookmarks screen is opened, so nothing stale lingers.
  (Bookmarks made before this version appear in the list once you reopen that book, which records its
  path.)

### Native app 0.7.0 — the offline reader

Bumped to **0.7.0**: plan step 5 (CrossPoint as an offline reader) is done and running on the Kindle.
Since 0.6.0 this adds the reader itself (EPUB/TXT, resumes where you left off), pinch/spread to
change the text size, bookmarks, a table of contents, pinning books to the carousel, and a larger
reading status line — all the dated entries below.

### Native app: pin books to the carousel, and a larger reading status line

- **Pin a book to the home carousel** by **long-pressing** its cover. Pinned books stay at the front
  of the carousel and aren't pushed out by newer books; a filled dot in the cover's top-right corner
  marks them. Long-press again to unpin. Up to 12 can be pinned (the carousel's size). Pins are saved
  in `settings.cfg`, so they survive reopening — like the "pin" feature in AvesO3 that keeps a title
  at the top. New pin tests (`tests/test_pins.cpp`): toggle, the cap, and persistence.
- **The reading status line** (chapter, page, percent at the bottom of a book) is one step larger,
  so it's a little easier to read.

### Native app: table of contents

- **Contents in the reader.** The settings pane has a **Contents** tile that lists the book's
  chapters (nested entries are indented); tap one to jump there. Books without a table of contents
  say so. Built on the book engine's TOC (`BookCatalog`), new `Reader::tocCount` / `Reader::tocEntry`.
- The reader test now also checks the table of contents (entries resolve to a title and a chapter).
- The pane's eighth tile keeps it at four rows, so its height — and the reader test — are unchanged.

### Native app: bookmarks

- **Bookmarks in the reader.** The settings pane has an **Add bookmark** tile (it reads **Remove
  bookmark** when the page is already bookmarked) and a **Bookmarks** tile that opens the list of
  saved places; tap one to jump there. A small tab in the top-right corner marks a bookmarked page.
- **They persist**, saved in each book's own file next to its reading position
  (`/mnt/us/aveso3/books/<id>.cfg`), so they survive closing, reopening and reinstalling — as the
  user asked. Saving bookmarks keeps the reading position untouched and vice versa.
- New storage (`src/bookmarks.h`) with its own host test (`tests/test_bookmarks.cpp`): bookmarks
  round-trip, sort, toggle on/off, and never clobber the reading position in the shared file.
- The reader settings pane now has seven tiles (was five), so it is one row taller; the reader host
  test's tap on the text-size "+" was moved to match.

### Native app: pinch and spread to change the reading font size

- **Two-finger pinch/spread in the reader** changes the text size, like the Kindle's own reader.
  Spread apart = bigger, pinch together = smaller. The target size shows in the status bar while
  the fingers move, and the book is laid out again at that size once they lift (e-ink can't re-flow
  smoothly mid-gesture, so it commits on release).
- **The input layer now reads two fingers.** It used to keep only one touch point, throwing the
  second finger away. It now tracks two multi-touch "slots" (the standard Linux type-B protocol),
  so a pinch has both fingers to measure. One-finger taps and swipes are unchanged; a second finger
  cancels any one-finger gesture in progress, so a pinch can't also turn a page.
- **Confirmed on the device first.** A throwaway probe build logged the raw touch: the Paperwhite's
  panel does report both fingers (174 two-finger frames in one test, separation sweeping 171 -> 696
  px), so the feature was safe to build. The probe logging was then removed.
- New gesture unit tests (`tests/test_gesture.cpp`): separation maps to signed size steps, and a
  second finger cancels a one-finger gesture.

### Native app: first on-device run of the reader, and a green test suite

- **The reader ran on the real Kindle for the first time** and worked as intended: opening books,
  page turns, the settings pane (both ways — middle tap and swipe up from the bottom edge), text
  size and reading font. Built the native app (reader included, still versioned 0.6.0) for the
  device and installed it over USB with 12 test books.
- **What the device log showed** (`aveso3.log`, pulled back over USB):
  - **129 font families** found on the Kindle (29 files skipped as non-English/unreadable) — the
    font scanning and the "□" skipping hold up at scale.
  - Persistence restored correctly: night mode on, UI font "Rainy", fonts page 7, brightness 24.
  - Four books opened cleanly (30, 13, 3 and 1 chapters); Wi-Fi and Bluetooth both off (Airplane
    Mode) read through `lipc`; touch on `fts_ts` (`/dev/input/event1`), mapped 1:1; clean exit.
- **Test suite is green by default again.** The font-choosing host test had been failing only
  because its stand-in fonts had gone missing; they're restored. Reader, gestures, pane, night mode,
  persistence and font-choosing all pass.

### Project: git

- **The project is in git now** (first commit). The build output (`kindle/out/`) and FBInk's source
  are left out; see `kindle/README.md` for how to fetch FBInk.
- **Missing files restored:** the app's fonts and parts of FBInk.
- **Build fixed:** `stb_truetype.h` was missing from the SDK. A copy now lives in
  `kindle/third_party/stb/` and the build uses it.
- Tests: reader and gestures pass again. (The font-choosing test was still waiting on its stand-in
  fonts.)
- Work in progress, not released yet: the reader (Home cover carousel, Library, Recent books,
  EPUB/TXT reading, bottom settings pane). It will be written up as 0.7.0 when it's finished.

## 2026-11-22

### Native app 0.6.0 — every font the same height, and everything remembered

- **Installed** on the Kindle; first run pending.
- **Every interface font is drawn the same height.** Fonts fill their "size" very differently
  (Estonia's letters are 0.38 of its size, belisa plumilla's 0.81, Ubuntu's 0.61). The app now
  measures each font's real letters (the average height of "x" and "H") and sizes it so they
  match Ubuntu's. Line spacing is measured from real letters too (tallest of "Hdlbkf", deepest of
  "gpyjq"), so no font makes buttons huge or cramped. The Fonts list previews use the same sizing.
  Very narrow fonts can still look a little smaller, because they're the same height but thinner.
- **Persistent memory:** anything you can change comes back after closing and reopening.
  - Saved by the app: Night Mode, the interface font, the screen you were on (home or Fonts), the
    page of the Fonts list, and your brightness while the Backlight is off.
  - Kept by the Kindle and read back at start: brightness, warmth, Wi-Fi, Bluetooth, Airplane Mode.
  - Settings now live in their own folder, `aveso3/settings.cfg` on the Kindle's USB drive, so
    reinstalling or updating the app can't lose them. Bookmarks and reading positions will go
    there too. Your old `aveso3.cfg` is moved there automatically on the first run.
  - Saving is crash-safe: a new file is written and then swapped in, so a power-off mid-save can't
    break it. Unknown settings (from a newer version) are kept.
- New test: change Night Mode, brightness and the screen, close, reopen, and check they're back.

### Native app 0.5.0 — bigger text, Wi-Fi and Bluetooth, no more □ fonts

- **Installed** and tried on the Kindle: everything worked.
- **Fonts that can't write English are left out** of the Fonts list. About a fifth of the list
  showed only "□" boxes. These were Arabic, Bengali and Devanagari fonts and a symbols
  font (tested), and most likely the Kindle's built-in fonts for Chinese, Japanese and Indian
  scripts. All 65 of your own font families were fine. Now each font file's character map is
  checked while scanning (a few KB per file, so it stays quick), and only fonts with every letter
  A-Z, a-z and 0-9 are listed; anything that can't be checked is left out too. The log says how
  many were skipped.
- **Text twice as big** everywhere in the app (menus, tips, buttons, the pane), as asked; the
  reader will have its own sizes. Buttons, tiles, sliders and list rows grow with the text, so
  every font fits, on every Kindle down to the 600 x 800 ones.
- Big letters stay crisp black and white: a new glyph converter (`CrispGlyphSource`) handles
  letters of any size (FreeInkUI's stops at 64 x 64 pixels, which the doubled text passes).
- **Wi-Fi and Bluetooth tiles** in the pane. When both are off the Kindle goes into **Airplane
  Mode** (the status band says so); switching either one on leaves it. The Kindle's settings
  are used through `lipc` (`com.lab126.cmd wirelessEnable`, `com.lab126.wifid enable`,
  `com.lab126.btfd BTenable` / `BTstate`), and every change and reading goes to `aveso3.log`, so
  the first run on the Kindle shows whether it agrees.
- The pane's tiles are now Wi-Fi, Bluetooth, Night Mode, Backlight. The home screen's tip is
  shorter ("Swipe down from the top for the pane.").
- Tests: radios (both off = Airplane Mode, and back), a font probe (no listed font would show
  boxes), and the light test now fails loudly instead of quietly. `tools/kindle_sync` learned
  `getdir` (copy a whole folder from the Kindle).

### Native app 0.4.0 — every font on your Kindle

- **Installed** and tried on the Kindle: choosing fonts works, and the whole app changes with it.
  About a fifth of the fonts showed only "□" boxes (fixed in 0.5.0).

- **Fonts screen** (new button on the home screen): every font family on the Kindle, each name
  drawn in its own font. Fonts come from your `fonts/` folder, the Kindle's own
  built-in fonts (Bookerly and friends) and AvesO3's. Swipe up or down for more pages.
- **Tap a font to use it everywhere** in the app: its regular style for text, its bold style for
  titles. The header, buttons and pane re-measure themselves for the new font. The choice is
  remembered (`ui_font=` in `aveso3.cfg`); **AvesO3 default (Ubuntu)** goes back to AvesO3's
  fonts. A font that can't be read is marked "(can't be used)" and nothing changes.
- Family names are tidied from file names: `NotoSansArabic-Regular.ttf` shows as "Noto Sans Arabic".
- **Night Mode and the pane:** checked that the pull-down pane turns dark with the rest of the screen
  (it always did; inversion happens for the whole screen at once). Now there's an automatic test.
- New tests in `./build.sh test`: the pane is dark in Night Mode, and a font is chosen, saved and
  used again after a restart (with the AvesO3 Picco repo's fonts standing in for the Kindle's).
- Planned for the reader (step 2): **swipe up from the bottom edge** opens reader settings, as well
  as tapping the middle of the page like on AvesO3.

### Native app 0.3.0 — fits any modern Kindle

- **Installed** on the Kindle (`bin/aveso3` and the new `fonts/` folder arrived). First run of the
  light controls pending.

- **Responsive:** every size is given in design pixels and scaled by the screen's dpi (the same
  physical size as on AvesO3), and widths and heights come from the real screen. Checked on a
  pretend Paperwhite 2024 (1272 x 1696, 300 dpi), Kindle 2019 (600 x 800, 167 dpi) and Scribe
  (1860 x 2480, 300 dpi).
- **Fonts at any size:** AvesO3's Ubuntu, Ubuntu Bold and Noto Sans are now TTF files in the
  package (`fonts/`), drawn by FreeInk's font engine (FreeInkFont) at the right size for each screen,
  crisp black and white. If a font can't be read, the built-in font is used and the log says so.
- **Colour Kindles:** the screen code now also writes 16, 24 and 32-bit framebuffers, so the
  Colorsoft models (which may not use 8-bit gray) can run it.
- Newest models checked against FBInk's device list: Basic 5, Paperwhite 6, Scribe, Scribe 2,
  Scribe 3, Colorsoft, Scribe Colorsoft and Colorsoft 2 are recognised (dpi and display driver).
- Mac test mode: `AVESO3_SCREEN=WxH@DPI` tries other screens; `AVESO3_FONTS` points at the fonts.

### Native app 0.2.0 — AvesO3's light controls

- **First run on the Kindle worked:** the app started from the library, drew the screen, read the
  touchscreen (`fts_ts`, coordinates 1:1 with the 1272 x 1696 screen) and exited cleanly.
- The pane now has AvesO3's **Brightness** and **Warmth** slider rows: drag the bar or tap - / +;
  the readout shows the level as a percentage. Warmth goes from cool (blue) to warm (amber).
  The light is set through the Kindle's own power service (`lipc`, `flIntensity` and
  `currentAmberLevel`, levels 0-24); the Kindle remembers the levels after the app
  closes. While a slider is dragged, the light is updated every 150 ms and the pane redrawn every
  250 ms.
- The **Refresh** tile became **Backlight: On / Off** (filled when on). Off remembers the brightness;
  on brings it back; dragging Brightness also turns the light on, as on AvesO3. Refresh is no
  longer needed because opening and closing the pane already does a full refresh.
- **Fixed:** a tapped tile stayed drawn filled (FreeInkUI's tap flash) until the next repaint, so
  the Backlight tile looked on when it was off. Pane controls now clear the flash.
- A slider drag can't close the pane, even if the finger drifts upward.

### Native app 0.1.0 — installed on the Kindle

- **Installed** into `kmc/kpm/packages/aveso3` (package files, `bin/aveso3`, the AvesO3 shortcut in
  `scriptlets/` and in `documents/`), checked by listing the folders afterwards. First run pending.
- New `tools/kindle_sync.c` and `./build.sh install`: copy to and from the Kindle over USB in a
  single connection, because the Kindle leaves USB mode as soon as a connection closes.
- Checked against another KPM package: same layout, same shortcut format
  (`# Name:`, `# DontUseFBInk`, `/var/local/kmc/bin/kpm launch ...`), same install of the shortcut
  into `documents/`.

- **Pull-down pane**, ported from AvesO3's control center: a card from the top of
  the screen with the clock, the battery and two tiles, **Night Mode** (inverts the screen, saved in
  `aveso3.cfg`) and **Refresh** (closes the pane and cleans the screen underneath). Opens with a tap
  on the top bar or a swipe down from the top edge; closes with a swipe up or a tap below it.
  Flip Screen and Page Touch are left out (the Kindle's only button is power); new tiles are added
  in `kindle/src/pane.h`.
- Opening and closing the pane always does a **full refresh**, so it leaves no ghosting.
- The "Full refresh" button on the home screen moved into the pane.
- Research: KUAL is legacy on current jailbreaks; the app uses KPM and scriptlets only.
- Found on the Kindle: KPM keeps packages in `kmc/kpm/packages/`.
  The first copy of AvesO3 (by hand) never arrived there.

### Project

- New `README.md` (project overview), `HOWTO.md` (step-by-step) and this `CHANGELOG.md`.

## 2026-11-21

### Native app 0.1.0 — "Hello Kindle" (built, not yet run on the Kindle)

- A native Kindle program built on FreeInkUI from the FreeInk SDK: FreeInk screens with AvesO3's
  fonts (Ubuntu, Noto Sans) at Kindle size, touch with FreeInk's tap / long-press / swipe rules,
  fast and full e-ink refreshes through FBInk.
- Built on the Mac with Zig for the Kindle's ARM chip (hard float, glibc 2.17).
- KPM package `aveso3` (`;kpm launch aveso3`): the launcher pauses the Kindle's own interface
  and always restores it; the app closes when the Kindle goes to sleep.
- A Mac test mode that saves every screen as a picture and plays scripted touches.
