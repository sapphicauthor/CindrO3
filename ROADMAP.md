# CindrO3 roadmap

What's planned, in priority order, and which Kindles CindrO3 is built for. What's already done is in
[`CHANGELOG.md`](CHANGELOG.md).

## What's left

Everything AvesO3 and CrossPoint have that CindrO3 doesn't yet, in priority order (**function
first, then privacy, then looks**), following AvesO3 (then CrossPoint) for how each thing works, and
never overriding what the Kindle itself already does. Done items are listed in
[`CHANGELOG.md`](CHANGELOG.md). (Updated 2026-12-31, for 0.32.9.)

### Priority 1: reading and the AO3 Library, every day

1. **Check on the device:** reading orientation (taps and swipes land in the right place when
   turned), the reader menu and live text settings, the AO3 Library menu pane, indexing the whole
   Kindle, the can't-open notice, the smaller PIN pad, and that a deleted book leaves the Kindle's
   own library after you exit CindrO3.

### Other Kindles

Only the Paperwhite 2024 has been tried on a real device (the only one the creator has). What's known
about the rest, and why each item matters, is in [`docs/DEVICES.md`](docs/DEVICES.md).

- **Paperwhite 5 (2021) report:** a flash, then a white screen, on firmware 5.16.7. The log
  since 0.32.1 should show where it stops, so what's needed is `cindro3.log` from any Paperwhite 5 with
  the current version (the first reporter may not be reachable).
- **Kindles with Special Offers (lock-screen ads):** the Kindle draws its ad screen at sleep, which
  needs the window manager CindrO3 pauses. Check whether waking works on such a Kindle; if not,
  resume the window manager during sleep and pause it again on waking.
- **A soft-float build** (`kindlepw2`, glibc 2.12, Cortex-A9) for firmware older than 5.16.3:
  Paperwhite 2 and 3, Kindle 2014 and 2016, Voyage, Oasis 1 and 2, and newer Kindles kept on old
  firmware. Zig can build it; the launcher would pick the right program. The pane already hides what
  those Kindles lack (0.32.2); still to do there: on PW1–PW3 and Voyage, light level 0 isn't off.
- **Memory on 256 MB Kindles** (PW1, PW2), if the soft-float build happens: size the book engine
  from the Kindle's memory.

### Priority 2: reading extras

2. **Web links in the Kindle's browser:** a web link in a book shows a QR code of its address now
   (0.30.0); opening the Kindle's own browser would mean handing it the screen while CindrO3 runs.
3. **Animated GIFs:** the book engine skips GIF pictures today (PNG and JPEG show); play them on the
   page if the e-ink can manage it.

### Priority 3: the rest of the AO3 features

4. **Read folder** (`Ao3ArchiveHelper`): "Move to Read Folder" / "Restore to AO3 Library" in a fic's menu,
    and the rest of AvesO3's AO3 Library settings (filter mode: folder tree). (AO3 Folder, Never Index,
    Hide Finished Fics and Index on Open came in 0.31.0.)
5. **Tag merge** (`Ao3TagMergeActivity`): treat two fandom / relationship spellings as one.
6. **Fandom covers and logos** (`Ao3FandomCoverStore`, `Ao3FandomLogo`) and **cover assignment**
    (`Ao3CoverAssignmentActivity`): a picture per fandom on the cards and carousel.
7. **New chapters from AO3** (`AO3SyncActivity`, over Wi-Fi, only when you ask): check your WIPs
    for new chapters and download them.
8. **Send to AvesO3** (`Ao3ReceiveActivity`): receive fics from the browser extension over Wi-Fi.
    Answer `crosspoint.local` (mDNS) with `GET /api/status`, `GET /api/files?path=…` and
    `POST /upload?path=…&overwrite=true` (the EPUB as multipart field `file`); "/" is the AO3
    folder. Verify end to end once AO3 turns EPUB downloads back on, then change README.md, ROADMAP.md and
    HOWTO.md from "coming soon" to "works".

### Priority 4: getting books, and other formats

9. **OPDS Browser** (`OpdsBookBrowserActivity`, `OpdsSettings`): browse and download from catalog
    servers (the home menu's slot after Settings in AvesO3).
10. **Wireless transfer:** CrossPoint's web server (`CrossPointWebServerActivity`) and **Calibre
    connect** (`CalibreConnectActivity`).
11. **More formats:** easy: HTML, CBZ; moderate: DOCX, RTF, DRM-free MOBI/AZW3; hard: PDF (with a
    page count on its card), CBR. DRM'd books and KFX stay with Amazon's reader.
12. **Dictionary lookup** (`DictionaryDefinitionActivity`): long-press a word.

### Priority 5: looks and polish

13. **Sleep pictures**, as AvesO3: pictures from `/sleep` (each once, in random order), a chosen
    one, the book's cover, the transparent overlay (`sleep-overlay.png`), the cover filter (contrast).
    Blank stays the private default.
14. **Pixel art for the pull-down pane:** its card, sliders and switches are still FreeInkUI's
    smooth shapes (everything else is pixel art since 0.26.0).
15. **Clock** in headers (`ClockSettingsActivity`), **refresh frequency** setting (full refresh every
    N pages), **show hidden files** in the File Browser, **long-press behaviour** options.
16. **Screenshot** (from the reader's More panel).

### Known issues

- **An updated fic shows as unread until it's opened:** its new id has no record yet, so Home,
  the Dashboard and End of Book show 0% until opening it carries the old place over
  (`adoptRecordOfUpdatedBook`). Fix: a scan at start and after indexing that adopts by the AO3 index's
  title/author.
- **Slotless touch panels (Kindle 2019):** lifting one of two fingers is only seen at the next frame
  that names fingers; checked in unit tests only.

- **Rotation on the real touchscreen** can only be checked on the Kindle (the simulator can't
  touch); see item 1.

## Send to AvesO3 (coming soon)

CindrO3 is meant to work with the [Send to AvesO3](https://addons.mozilla.org/en-US/firefox/addon/send-to-aveso3/)
Firefox extension the same way AvesO3 does. You open an AO3 work in the browser, press
**🐦 Send to AvesO3**, and the fic lands in the Kindle's AO3 Library over Wi-Fi. Nothing changes on
the browser side: the Kindle answers at `http://crosspoint.local`, just as AvesO3 does.

**Status: not confirmed yet.** Two things have to happen first:

| Step | Status |
| --- | --- |
| The app answers the extension over Wi-Fi | Planned (item 8 below) |
| AO3 turns EPUB downloads back on, so the extension has a fic to send | Waiting on AO3 |
| Checked end to end on a Kindle | After both of the above |

Until then, copy fics over USB. This will say "works" once a fic has gone from the browser
to the Kindle.

## Supported Kindles

CindrO3 scales from the screen's own size and dpi, so it is built to work on any Kindle on firmware
5.16.3 or newer (the hard-float "kindlehf" software: the 2018 Paperwhite and every model since),
black-and-white or colour. **The creator only has a Paperwhite (2024) to test on:** everything else
here is worked out from research, automated checks and the simulator, where every screen of the app is
checked at every size below (since 0.32.7). Full hardware notes, including older models, are in
[`docs/DEVICES.md`](docs/DEVICES.md).

| Model | Screen | Status |
| --- | --- | --- |
| Paperwhite (2024, "PW6") | 7", 1264 x 1680 (framebuffer 1272 x 1696), 300 dpi | **Tested on the device** |
| Paperwhite 5 (2021) | 6.8", 1236 x 1648, 300 dpi | **Open problem:** a white screen on 0.32.0 (one report, firmware 5.16.7), cause not known; runs in the simulator |
| Paperwhite 4 (2018) | 6", 1072 x 1448, 300 dpi | Should work since 0.32.1 (built for its Cortex-A9); no Warmth slider since 0.32.2; untested |
| Kindle (2019) | 6", 600 x 800, 167 dpi | Should work since 0.32.1 (Cortex-A9 and its touch panel); no Warmth slider since 0.32.2; untested |
| Kindle (2022), Kindle (2024) | 6", 1072 x 1448, 300 dpi | Should work; no Warmth slider since 0.32.2; untested |
| Oasis 3 (2019) | 7", 1264 x 1680, 300 dpi | Should work by touch (the page-turn buttons aren't used); untested |
| Scribe (2022), Scribe 2 (2024) | 10.2", 1860 x 2480, 300 dpi | Should work; untested |
| Scribe 3 (2025), Scribe Colorsoft (2025) | 11", 1980 x 2640 (not confirmed), 300 dpi | Should work, in black and white for now; untested |
| Colorsoft (2024), Colorsoft 2 (2026) | 7", the Paperwhite (2024)'s size (assumed); text 300 dpi, colour 150 dpi | Should work, in black and white for now; untested |

**Not supported:** Paperwhite 1 to 3, the Kindle (2016) and older, Voyage, Oasis 1 and 2. Their firmware
stops before 5.16.3 (see "A soft-float build" above).

New models need FBInk to know them (for screen refreshes); it adds new Kindles quickly.
