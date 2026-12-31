# CindrO3: building the app

CindrO3 is a native app for jailbroken Kindles (firmware 5.16.3+, "kindlehf"; tested only on the
Paperwhite 2024, see [`docs/DEVICES.md`](../docs/DEVICES.md)), written in C++ on the
FreeInk SDK (the UI, font and book engines AvesO3 uses), with [FBInk](https://github.com/NiLuJe/FBInk)
drawing to the e-ink screen. This folder has its sources, the KPM package files, the build script
and the tests. How to use the app is in [`HOWTO.md`](../HOWTO.md); notes for contributors and AI
agents are in [`AGENTS.md`](../AGENTS.md).

## What you need

The build and tests are written for **macOS** (the scripts use `zsh`, and the test books are made
with macOS's `sips`).

- **Zig** (`brew install zig`, 0.17.1 tested): cross-compiles for the Kindle's ARM chip (Cortex-A9,
  hard float) against an old glibc.
- **LLVM** (`brew install llvm`, optional): `./build.sh kindle` uses its `llvm-objdump` to make sure
  the program holds no instruction a Cortex-A9 Kindle (Paperwhite 4, Kindle 2019) can't run; without
  it the check is skipped with a note.
- **libmtp** (`brew install libmtp`): only for `./build.sh install` (copying to a Kindle over USB).
- **FBInk's source**, which isn't kept in this repo:

  ```sh
  git clone --depth 1 --recurse-submodules --shallow-submodules https://github.com/NiLuJe/FBInk.git third_party/FBInk
  ```

  (Tested with FBInk commit `ded92fa`, 2026-11-11.)

Everything else is in `third_party/`: the FreeInk SDK's UI, font and book libraries
(`third_party/freeink-sdk`, MIT, with CindrO3's four small changes already made, each marked
"CindrO3" in the source), a QR code maker and `stb_truetype.h`. To build against another
copy of the SDK, set `FREEINK_SDK`.

## Building and testing

```sh
./build.sh test      # unit tests, then scripted runs in a simulator on the Mac (frames in out/*.pgm)
./build.sh models    # only the check that every screen fits every Kindle (part of `test`; about 30 s)
./build.sh kindle    # out/cindro3, the app for the Kindle
./build.sh package   # out/cindro3_<version>_kindlehf.kpkg, the KPM package
./build.sh install   # the package, copied to a Kindle over USB in one connection
./build.sh kpm       # the package, added to the KPM repository in ../kpm (for publishing)
```

The simulator runs the real app on the Mac: scripts in `tests/*_script.txt` tap, swipe, sleep and
wake it, and the tests check its log and the frames it draws. A script can press a button by its words
(`press Settings`), so it works on any screen. View a frame with
`python3 -I ../tools/pgm2png.py out/NAME.pgm frame.png`. To see another Kindle's screen, put
`CINDRO3_SCREEN=600x800@167` (width x height @ dpi) in front of `out/cindro3-host --host ...`.
The test books and fics are all generated: none are real. The font checks need AvesO3's font sources:
set `AVESO3_FONTS` to `lib/EpdFont/builtinFonts/source` in a copy of AvesO3, or they're skipped.
Everything builds into `out/`, which is safe to delete.

Over USB, a newer Kindle connects like a phone (MTP), and it leaves USB mode as soon as a connection
closes, so `./build.sh install` does all its copying in one session (`../tools/kindle_sync.c`). Keep
the screen awake and other USB apps (like Send to Kindle) closed.

## Publishing a release

1. Bump `version` in `package/manifest.json` and add a `CHANGELOG.md` entry.
2. `./build.sh test`, then `./build.sh kpm`: this adds `cindro3_<version>_kindlehf.kpkg` to
   `../kpm/packages/cindro3/artifacts/` and rewrites `../kpm/manifest.v2.json`.
3. Commit and push. Kindles get it with `;kpm update` then `;kpm install cindro3`.

## How it works

| File | What it does |
| --- | --- |
| `src/main.cpp` | the app: `State`, one screen function per `Page`, action handlers, sleep and wake, and the event loop |
| `src/reader.{h,cpp}` | the book engine (FreeInkBook): EPUB/TXT, pages, position as chapter + character, contents, pictures, links |
| `src/gesture.h` | finger down/move/up into taps, long presses, swipes and pinches |
| `src/kindle_input.{h,cpp}` | the touchscreen and the Kindle's power service (`lipc`) |
| `src/ao3_meta.h`, `src/ao3_epub.{h,cpp}` | reading a fic's AO3 details (rating, warnings, fandoms, tags, series...) from its EPUB |
| `src/ao3_library.h` | the AO3 index (`/mnt/us/cindro3/ao3/index.tsv`) and statuses (`marks.tsv`), indexing a book at a time |
| `src/ao3_query.h` | Sort & Filter and search |
| `src/settings.h`, `src/bookmarks.h` | settings (`/mnt/us/cindro3/settings.cfg`) and each book's place and bookmarks |
| `src/pin_lock.h` | PIN Lock (a salted hash; the PIN itself is never stored) |
| `src/pane.h`, `src/frontlight.h`, `src/radios.h` | the pull-down pane: light, warmth, Wi-Fi, Bluetooth |
| `src/icons.h`, `src/outline.h`, `src/gencover.h` | pixel-art icons, drawing over pictures, generated covers |
| `src/ui_fonts.h`, `src/font_library.h`, `src/scale.h` | interface fonts, every font on the Kindle, sizing by the screen's dpi |
| `src/panel_kindle.cpp`, `src/panel_file.cpp` | the screen: FBInk on the Kindle, picture files on the Mac |
| `src/hardware.h` | what each Kindle has (lights, Bluetooth) and any rows of its screen hidden under the frame |
| `src/layout_check.h`, `tests/check_models.py` | simulator only: checks that every screen fits every Kindle |
| `package/` | the KPM package: `manifest.json`, `launch.sh` (steps the Kindle's interface aside and back), `install.sh`, `uninstall.sh`, and the library shortcut `CindrO3.sh` |

Everything the app remembers lives in `/mnt/us/cindro3/` on the Kindle (never in the app's folder),
so installing or updating never touches it. The log, `kmc/kpm/packages/cindro3/cindro3.log`, never
names a book.

## Licences

FBInk is GPL-3.0-or-later, so CindrO3 as a whole is [GPL-3.0](../LICENSE). AvesO3, CrossPoint and the
FreeInk SDK are MIT. Fonts: Pixelify Sans and Noto Sans under the SIL Open Font Licence
(`src/fonts/OFL-PixelifySans.txt`, `src/fonts/OFL.txt`), Ubuntu under the Ubuntu Font Licence
(`src/fonts/UFL.txt`). The SDK's third-party parts keep their own licence files.
