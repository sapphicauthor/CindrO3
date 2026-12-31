#!/bin/zsh
# Builds CindrO3 for Kindle.
#
#   ./build.sh host      the app for this computer (draws to pictures; for previews and tests)
#   ./build.sh test      gesture tests + a scripted run of the host app
#   ./build.sh models    just the check that every screen fits every Kindle's screen
#   ./build.sh books     the test books (out/books), made from the FreeInk SDK's samples
#   ./build.sh kindle    the app for the Kindle (armhf), with Zig as the cross compiler
#   ./build.sh package   the KPM package: out/cindro3_<version>_kindlehf.kpkg
#   ./build.sh install   build the package and install it on the Kindle over USB (one connection)
#   ./build.sh kpm       build the package and add it to the KPM repository in ../kpm
#
# FREEINK_SDK points at the FreeInk SDK (default: the copy in third_party/freeink-sdk, with CindrO3's
# four small changes already applied: LayoutParams::skipBlankParagraphs, ellipsisText(), a DisplayTarget
# that can be extended, and FreeInkApp::interactions()).
set -eu
cd "$(dirname "$0")"
FREEINK_SDK=${FREEINK_SDK:-"third_party/freeink-sdk"}
UI="$FREEINK_SDK/libs/ui/FreeInkUI"
FONT="$FREEINK_SDK/libs/font/FreeInkFont"
BOOK="$FREEINK_SDK/libs/book/FreeInkBook"
FBINK=third_party/FBInk
# stb_truetype (public domain, v1.26) is kept here, so the build does not depend on the SDK copy.
STB=third_party/stb
VERSION=$(sed -n 's/.*"version": *\[\([0-9]*\), *\([0-9]*\), *\([0-9]*\)\].*/\1.\2.\3/p' package/manifest.json)
mkdir -p out

# The book engine's "large" memory profile (the Kindle has plenty of RAM: bigger caches, faster pages).
# The font cache sizes must match everywhere, so they're set here for every file.
PROFILE=(-DFREEINK_BOOK_LARGE=1 -DFREEINK_FONT_ADVANCE_SLOTS=2048 -DFREEINK_FONT_GLYPH_SLOTS=512)
BOOK_INCLUDES=(-I"$BOOK/include" -I"$BOOK/third_party/expat" -I"$BOOK/third_party/miniz"
  -I"$BOOK/third_party/libunibreak" -I"$BOOK/third_party/pngle" -I"$BOOK/third_party/tjpgd")
COMMON=(-std=c++17 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -O2 -Isrc -Ithird_party/qrcode -I"$UI/include"
  -I"$FONT/include" -I"$STB" "${BOOK_INCLUDES[@]}" "${PROFILE[@]}")
# FreeInkFont's TTF engine (stb_truetype) draws the fonts at any size, for any screen; FreeInkBook
# opens, lays out and draws books.
BOOK_SOURCES=("$BOOK/src/BookCatalog.cpp" "$BOOK/src/FreeInkBook.cpp" "$BOOK/src/epub/ZipCatalog.cpp"
  "$BOOK/src/epub/XmlSax.cpp" "$BOOK/src/epub/PackageParsers.cpp" "$BOOK/src/epub/ImageProbe.cpp"
  "$BOOK/src/text/EntityFilter.cpp" "$BOOK/src/text/Hyphenator.cpp" "$BOOK/src/css/Css.cpp"
  "$BOOK/src/layout/ChapterLayout.cpp" "$BOOK/src/cache/PageCache.cpp" "$BOOK/src/render/ImageRenderer.cpp"
  "$BOOK/src/render/PageRenderer.cpp")
BOOK_C=(miniz_impl expat_xmlparse expat_xmlrole expat_xmltok unibreak_impl pngle_impl tjpgd_impl)
SOURCES=(src/main.cpp src/reader.cpp src/covers.cpp src/ao3_epub.cpp src/picture_file.cpp src/panel_file.cpp "$UI/src/FreeInkUI.cpp" "$FONT/src/TtfFont.cpp"
  "$FONT/src/Gpos.cpp" "${BOOK_SOURCES[@]}")

# The book engine's C libraries (ZIP, XML, line breaking, PNG, JPEG), compiled once into out/DIR.
# Usage: book_c_objects DIR COMPILER... ; leaves the object files in $BOOK_OBJECTS.
book_c_objects() {
  local dir=$1
  shift
  mkdir -p "$dir"
  BOOK_OBJECTS=()
  for name in "${BOOK_C[@]}"; do
    if [ ! -f "$dir/$name.o" ]; then
      "$@" -O2 -std=c99 -w "${BOOK_INCLUDES[@]}" -I"$STB" -I"$FONT/include" \
        -c "$BOOK/src/vendor/$name.c" -o "$dir/$name.o"
    fi
    BOOK_OBJECTS+=("$dir/$name.o")
  done
  # The QR code maker (Richard Moore's QRCode, MIT, as AvesO3 uses), kept in third_party/qrcode.
  if [ ! -f "$dir/qrcode.o" ]; then
    "$@" -O2 -std=c99 -w -c third_party/qrcode/qrcode.c -o "$dir/qrcode.o"
  fi
  BOOK_OBJECTS+=("$dir/qrcode.o")
}

build_host() {
  book_c_objects out/obj-host cc
  c++ "${COMMON[@]}" "${SOURCES[@]}" "${BOOK_OBJECTS[@]}" -o out/cindro3-host
  echo "built out/cindro3-host"
}

# Test books, made from the FreeInk SDK's own samples (never your books): a small book with styles and
# pictures plus a long generated chapter, a 30-chapter "omnibus", and a plain text file. Also the
# hyphenation patterns, compiled for the reader.
make_test_books() {
  local books=out/books stage=out/books-stage
  if [ -f "$books/Harbour_Lights.epub" ] && [ -f out/hyph-en-us.fibh ]; then return; fi
  rm -rf "$books" "$stage" && mkdir -p "$books" "$stage"
  cp -R "$BOOK/test/fixtures/minimal" "$stage/minimal"
  python3 -I "$BOOK/test/fixtures/gen_big_chapter.py" "$stage/minimal/OEBPS/text/ch2.xhtml"
  mkdir -p "$stage/minimal/OEBPS/images"
  python3 -I "$BOOK/test/fixtures/gen_test_image.py" "$stage/minimal/OEBPS/images/pattern.png"
  sips -s format jpeg "$stage/minimal/OEBPS/images/pattern.png" --out "$stage/minimal/OEBPS/images/pattern.jpg" \
    > /dev/null
  (cd "$stage/minimal" && zip -X -q ../../books/minimal.epub mimetype && zip -X -q -r ../../books/minimal.epub META-INF OEBPS)
  python3 -I "$BOOK/test/fixtures/gen_omnibus.py" "$books/omnibus.epub" 30 > /dev/null
  python3 -I - "$books/notes.txt" <<'PY'
import sys
words = "the quiet rain fell over the harbour while the lanterns of the night market swayed".split()
paras = [" ".join(words[(i + j) % len(words)] for j in range(60 + i % 40)).capitalize() + "." for i in range(120)]
open(sys.argv[1], "w").write("\n\n".join(paras) + "\n")
PY
  python3 -I tests/make_cover_books.py "$books"
  python3 -I "$BOOK/tools/hyphc.py" "$BOOK/third_party/hyphen-patterns/hyph-en-us.pat.txt" out/hyph-en-us.fibh > /dev/null
  rm -rf "$stage"
}

# Whether two simulator frames show the same picture (their second line is the kind of refresh).
same_picture() {
  cmp -s <(tail -n +3 "$1") <(tail -n +3 "$2")
}

build_tests() {
  # iCloud (when the project is in a synced folder) sometimes leaves duplicate copies like "Book 2.epub" in
  # out/, which then get indexed as extra books: clear them, and make the generated books fresh.
  find out -name '* [2-9].*' -delete 2>/dev/null || true
  find out -name '* [2-9]' -prune -exec rm -rf {} + 2>/dev/null || true
  rm -rf out/ao3-books out/ao3-extras
  export CINDRO3_FONTS=src/fonts CINDRO3_BOOKS=out/books CINDRO3_HYPHENATION=out/hyph-en-us.fibh
  # The reader, on the test books.
  make_test_books
  book_c_objects out/obj-host cc
  c++ "${COMMON[@]}" tests/test_reader.cpp src/reader.cpp src/covers.cpp "$FONT/src/TtfFont.cpp" "$FONT/src/Gpos.cpp" \
    "${BOOK_SOURCES[@]}" "${BOOK_OBJECTS[@]}" -o out/test_reader
  rm -rf out/reader-data
  out/test_reader out/books src/fonts out/hyph-en-us.fibh out
  # The AO3 reader (on sample prefaces) and the indexer (on freshly made AO3-style epubs).
  c++ "${COMMON[@]}" tests/test_ao3meta.cpp -o out/test_ao3meta
  out/test_ao3meta
  find out -maxdepth 1 -name 'ao3-*' -exec rm -rf {} +
  python3 -I tests/make_ao3_books.py out/ao3-books out/ao3-extras
  c++ "${COMMON[@]}" tests/test_ao3_library.cpp src/ao3_epub.cpp "$FONT/src/TtfFont.cpp" "$FONT/src/Gpos.cpp" \
    "${BOOK_SOURCES[@]}" "${BOOK_OBJECTS[@]}" -o out/test_ao3_library
  out/test_ao3_library out/ao3-books out/ao3-data out/ao3-extras
  c++ "${COMMON[@]}" tests/test_ao3_query.cpp src/ao3_epub.cpp "$FONT/src/TtfFont.cpp" "$FONT/src/Gpos.cpp" \
    "${BOOK_SOURCES[@]}" "${BOOK_OBJECTS[@]}" -o out/test_ao3_query
  mkdir -p out/ao3-query
  out/test_ao3_query out/ao3-query
  # The built-in User Manual is made from HOWTO.md's "Use CindrO3" section.
  python3 -I ../tools/make_manual.py ../HOWTO.md out/manual.epub | grep -q "manual: [1-9][0-9]* topics" ||
    { echo "FAILED: the User Manual (tools/make_manual.py)" >&2; exit 1; }
  echo "manual: built from HOWTO.md"
  c++ "${COMMON[@]}" tests/test_pin_lock.cpp -o out/test_pin_lock
  out/test_pin_lock
  c++ "${COMMON[@]}" tests/test_gencover.cpp -o out/test_gencover
  out/test_gencover
  # Pictures (PNG, JPEG) for backgrounds: made from a generated pattern with the Mac's sips.
  rm -rf out/pics && mkdir -p out/pics
  out/test_gencover --pgm out/pics/src.pgm > /dev/null
  sips -s format png out/pics/src.pgm --out out/pics/a.png > /dev/null
  sips -s format jpeg out/pics/src.pgm --out out/pics/b.jpg > /dev/null
  rm -f out/pics/src.pgm
  c++ "${COMMON[@]}" tests/test_picture.cpp src/picture_file.cpp out/obj-host/pngle_impl.o out/obj-host/tjpgd_impl.o \
    out/obj-host/miniz_impl.o -o out/test_picture
  out/test_picture out/pics/a.png out/pics/b.jpg
  c++ "${COMMON[@]}" tests/test_gesture.cpp -o out/test_gesture
  out/test_gesture
  c++ "${COMMON[@]}" tests/test_bookmarks.cpp -o out/test_bookmarks
  out/test_bookmarks out/test-bookmarks.cfg
  c++ "${COMMON[@]}" tests/test_pins.cpp -o out/test_pins
  out/test_pins out/test-pins.cfg
  c++ "${COMMON[@]}" tests/test_list_scroll.cpp -o out/test_list_scroll
  out/test_list_scroll
  c++ "${COMMON[@]}" tests/test_ellipsis.cpp "$UI/src/FreeInkUI.cpp" -o out/test_ellipsis
  out/test_ellipsis
  c++ "${COMMON[@]}" tests/test_outline.cpp -o out/test_outline
  out/test_outline
  c++ "${COMMON[@]}" tests/test_touch.cpp -o out/test_touch
  out/test_touch
  build_host
  find out -name 'pane-*' -delete
  out/cindro3-host --host out/pane tests/pane_script.txt
  grep -q "night_mode=1" out/pane-settings.cfg && echo "pane: night mode saved"
  # The pane shows only what the Kindle has (hardware.h): the simulator pretends to be a model by
  # FBInk's name. Unknown (no CINDRO3_DEVICE): everything; Paperwhite 4: no warm light; Kindle 2014
  # ("Basic"): no light, no Bluetooth.
  local model expect
  for model expect in "" "2 sliders, 4 tiles" "PaperWhite 4" "1 sliders, 4 tiles" "Basic" "0 sliders, 2 tiles"; do
    find out -maxdepth 1 -name 'hw-*' -exec rm -rf {} +
    CINDRO3_DEVICE="$model" out/cindro3-host --host out/hw tests/pane_script.txt > out/hw.txt 2> out/hw.log
    if ! grep "pane:" out/hw.txt | head -1 | grep -q "pane: $expect"; then
      echo "FAILED: the pane for '${model:-an unknown model}' should show $expect (see out/hw.txt)" >&2
      exit 1
    fi
  done
  echo "pane: only the light and radio controls this Kindle has (unknown, Paperwhite 4, Kindle 2014)"
  find out -name 'light-*' -delete
  out/cindro3-host --host out/light tests/light_script.txt > out/light.txt
  if grep -q "light: off, brightness 54%, warmth 75%" out/light.txt &&
    grep "light:" out/light.txt | tail -1 | grep -q "light: on, brightness 54%, warmth 75%"; then
    echo "light: +, warmth drag and backlight off/on all work"
  else
    echo "FAILED: the light controls (see out/light.txt)" >&2
    exit 1
  fi
  # Night Mode darkens the pull-down pane too: frame 2 is the pane in day mode, frame 3 right after
  # tapping Night Mode, frame 5 the pane pulled down again at night (0 = black, 255 = white).
  local day night again
  day=$(python3 -I tests/pgm_brightness.py out/pane-002.pgm 20 60 1250 140)
  night=$(python3 -I tests/pgm_brightness.py out/pane-003.pgm 20 60 1250 140)
  again=$(python3 -I tests/pgm_brightness.py out/pane-005.pgm 20 60 1250 140)
  if [ "$day" -gt 128 ] && [ "$night" -lt 128 ] && [ "$again" -lt 128 ]; then
    echo "pane: dark in Night Mode ($day by day, $night and $again at night)"
  else
    echo "FAILED: the pane isn't dark in Night Mode ($day, $night, $again)" >&2
    exit 1
  fi
  # Radios: Wi-Fi off (Bluetooth already off) = Airplane Mode; Bluetooth on leaves it; Bluetooth off
  # again = Airplane Mode; Wi-Fi on leaves it.
  find out -name 'radios-*' -delete
  out/cindro3-host --host out/radios tests/radios_script.txt > out/radios.txt 2> out/radios.log
  if grep "radios:" out/radios.txt | sed 's/^ *radios: //' | uniq | tr '\n' '|' |
    grep -q "wifi on, bluetooth off|wifi off, bluetooth off, Airplane Mode|wifi off, bluetooth on|wifi off, bluetooth off, Airplane Mode|wifi on, bluetooth off|" &&
    grep -q "set com.lab126.cmd wirelessEnable 0" out/radios.log &&
    grep -q "set com.lab126.cmd wirelessEnable 1" out/radios.log; then
    echo "radios: Wi-Fi and Bluetooth both off = Airplane Mode, and back"
  else
    echo "FAILED: radios (see out/radios.txt and out/radios.log)" >&2
    exit 1
  fi
  # Everything you can change comes back after closing and reopening: brightness +1 (13 of 24),
  # Backlight off, Night Mode on, pane closed, then the Settings screen; then start again.
  find out -name 'persist-*' -delete
  # (A computer's pretend light starts at 12 each time, so the saved file is checked after the
  # first run; the second run's log shows what it got back.)
  out/cindro3-host --host out/persist tests/persist_script.txt > /dev/null 2> out/persist.log
  cp out/persist-settings.cfg out/persist-saved.cfg
  out/cindro3-host --host out/persist /dev/null > /dev/null 2>> out/persist.log
  if grep -q "night_mode=1" out/persist-saved.cfg && grep -q "light_level=13" out/persist-saved.cfg &&
    grep -q "screen=settings" out/persist-saved.cfg &&
    grep -q "night mode on, font CindrO3's own, screen settings, fonts page 1, light level 13" out/persist.log &&
    [ ! -e out/persist-settings.cfg.new ]; then
    echo "settings: Night Mode, brightness, screen and font page all come back after reopening"
  else
    echo "FAILED: settings after reopening (see out/persist.log and out/persist-settings.cfg)" >&2
    exit 1
  fi
  # The AO3 Library: index, give one fic "Waiting for Chapter" (a line in ao3/marks.tsv, where
  # statuses live), index again (unchanged books keep their marks), Sort & Filter to one fandom and "Waiting for Chapter", Apply,
  # long-press the fic, mark it a favorite, then delete it from its menu. Runs on a private copy of
  # the AO3 test books (one gets deleted).
  find out -maxdepth 1 -name 'ao3s-*' -exec rm -rf {} +
  cp -R out/ao3-books out/ao3s-books
  cp out/books/notes.txt out/ao3s-books/  # a plain-text book, listed with the fics
  head -5 tests/ao3_script.txt > out/ao3s-index.txt  # just Index New Books
  CINDRO3_BOOKS=out/ao3s-books out/cindro3-host --host out/ao3s out/ao3s-index.txt > /dev/null 2> out/ao3s-0.log
  printf 'out/ao3s-books/Under the Clocktower.epub\t3\t0\n' >> out/ao3s-data/ao3/marks.tsv
  rm -f out/ao3s-settings.cfg  # start on Home again, as the script expects
  CINDRO3_BOOKS=out/ao3s-books out/cindro3-host --host out/ao3s tests/ao3_script.txt > /dev/null 2> out/ao3s.log
  if grep -q "3 fics$" out/ao3s.log && grep -q "applied: 1 of 5 books" out/ao3s.log &&
    grep -q "ao3: favorite on" out/ao3s.log && grep -q "book: deleted" out/ao3s.log &&
    [ -e out/ao3s-data/rescan-library ] && grep -q "fandom=Clockwork Saga" out/ao3s-data/ao3/view.cfg && grep -q "status_mask=8" out/ao3s-data/ao3/view.cfg &&
    [ ! -e "out/ao3s-books/Under the Clocktower.epub" ] && ! grep -q "Clocktower" out/ao3s-data/ao3/index.tsv &&
    ! grep -q "Clocktower" out/ao3s-data/ao3/marks.tsv &&
    grep -q "^other	out/ao3s-books/notes.txt	" out/ao3s-data/ao3/index.tsv; then
    echo "ao3: indexed (a TXT listed too) with a Waiting status, filtered to one fic, favorited, deleted with no trace"
  else
    echo "FAILED: the AO3 Library (see out/ao3s.log, out/ao3s-data/ao3)" >&2
    exit 1
  fi
  # The library's Sort drop-down (Longest First), a tap on a tag pill (filters to it), and Back
  # (returns to the list before the tap). On a fresh copy of the AO3 test books.
  find out -maxdepth 1 -name 'ao3t-*' -exec rm -rf {} +
  cp -R out/ao3-books out/ao3t-books
  CINDRO3_BOOKS=out/ao3t-books out/cindro3-host --host out/ao3t tests/ao3_sort_script.txt > /dev/null 2> out/ao3t.log
  if grep -q "ao3: sorted by Longest First" out/ao3t.log && grep -q "ao3: filtered by a tag: 3 books" out/ao3t.log &&
    grep -q "ao3: back to the previous list: 4 books" out/ao3t.log && grep -q "^tag=$" out/ao3t-data/ao3/view.cfg &&
    grep -q "^sort=2$" out/ao3t-data/ao3/view.cfg && grep -q "^ascending=0$" out/ao3t-data/ao3/view.cfg; then
    echo "ao3: sorted Longest First from the drop-down, filtered by tapping a tag, and went back"
  else
    echo "FAILED: the AO3 Library's sort drop-down / tag tap (see out/ao3t.log, out/ao3t-data/ao3/view.cfg)" >&2
    exit 1
  fi
  # Explicit, in the library's menu: only the fic rated Explicit is listed, still so after closing and
  # reopening the app, until the button is tapped again.
  find out -maxdepth 1 -name 'expl*' -exec rm -rf {} +
  CINDRO3_BOOKS=out/ao3-books out/cindro3-host --host out/expl tests/explicit_script.txt > /dev/null 2> out/expl.log
  local on_kept=$(grep -c '^explicit_only=1$' out/expl-settings.cfg)
  printf 'tap 636 1629\ntap 318 1620\nup\n' > out/expl-off.txt
  cp "$(ls out/expl-0*.pgm | tail -1)" out/expl-last.pgm
  CINDRO3_BOOKS=out/ao3-books out/cindro3-host --host out/expl out/expl-off.txt > /dev/null 2> out/explb.log
  if grep -q "ao3: explicit only on: 1 books" out/expl.log && [ "$on_kept" = 1 ] &&
    same_picture out/expl-last.pgm out/expl-001.pgm && grep -q "ao3: explicit only off: [2-9] books" out/explb.log &&
    grep -q '^explicit_only=0$' out/expl-settings.cfg; then
    echo "ao3: Explicit lists only fics rated Explicit, until it's tapped again"
  else
    echo "FAILED: the AO3 Library's Explicit button (see out/expl.log, out/explb.log)" >&2
    exit 1
  fi
  # The library scrolls as one list, on the seven Kindles' screens (side by side): quick swipes and a slow
  # drag, four fics at a time, go through 12 fics to the end and round to the top, and every screen is full down to the Menu
  # line (tests/check_scroll.py).
  find out -maxdepth 1 -name 'll*' -exec rm -rf {} +
  mkdir -p out/ll-books
  local n size w h up
  for n in 01 02 03 04 05 06 07 08 09 10 11 12; do cp "out/ao3-books/Lantern Tide.epub" "out/ll-books/Fic $n.epub"; done
  CINDRO3_BOOKS=out/ll-books out/cindro3-host --host out/ll out/ao3s-index.txt > /dev/null 2> out/ll.log
  local screens=(1272x1696@300 1264x1680@300 1236x1648@300 1072x1448@300 600x800@167 1860x2480@300 1980x2640@300)
  for size in "${screens[@]}"; do
    w=${size%%x*} h=${${size#*x}%@*}
    cp -R out/ll-data "out/ll$w-data"
    printf 'screen=ao3\n' > "out/ll$w-settings.cfg"
    up="down $((w / 2)) $((h * 7 / 10))\nmove $((w / 2)) $((h * 4 / 10))\n"
    { printf "down $((w / 2)) $((h * 4 / 10))\nmove $((w / 2)) $((h * 6 / 10))\nup\n${up}up\n${up}wait 900\nup\n"
      for n in 1 2 3 4 5 6; do printf "${up}up\n"; done
      printf 'up\n'; } > "out/ll$w-script.txt"
    CINDRO3_BOOKS=out/ll-books CINDRO3_SCREEN=$size out/cindro3-host --host "out/ll$w" "out/ll$w-script.txt" \
      > /dev/null 2> "out/ll$w.log" &
  done
  wait
  for size in "${screens[@]}"; do
    w=${size%%x*}
    if ! python3 -I tests/check_scroll.py ${size#*@} "out/ll$w"-0*.pgm > "out/ll$w.txt" 2>&1; then
      echo "FAILED: the AO3 Library's scrolling at $size: $(cat "out/ll$w.txt") (see out/ll$w-0*.pgm)" >&2
      exit 1
    fi
  done
  echo "ao3: the library scrolls and loops with no gap above the Menu, on 7 screens from 600 x 800 to 1980 x 2640"
  # Opened a fic by mistake: on its first page, a swipe in from the left edge goes back to the AO3
  # Library it was opened from.
  find out -maxdepth 1 -name 'eb-*' -exec rm -rf {} +
  cp -R out/ao3-books out/eb-books
  CINDRO3_BOOKS=out/eb-books out/cindro3-host --host out/eb tests/edge_back_script.txt > /dev/null 2> out/eb.log
  if grep -q "reader: opened" out/eb.log && grep -q "reader: swiped back from the first page" out/eb.log &&
    grep -q "^screen=ao3$" out/eb-settings.cfg; then
    echo "reader: a swipe in from the left edge on page one goes back to the AO3 Library"
  else
    echo "FAILED: swiping back from page one (see out/eb.log)" >&2
    exit 1
  fi
  # A book that won't open: a notice says so, it's noted in failures.log and taken out of the AO3
  # Library (the file stays); OK goes back to where it was tapped (the File Browser).
  find out -maxdepth 1 -name 'nt-*' -exec rm -rf {} +
  cp -R out/ao3-books out/nt-books
  CINDRO3_BOOKS=out/nt-books out/cindro3-host --host out/nt tests/notice_script.txt > /dev/null 2> out/nt.log
  if grep -q "a book couldn't be opened; noted and taken out of the AO3 Library" out/nt.log &&
    grep -q "Broken.epub	reader: " out/nt-data/ao3/failures.log &&
    grep -q "^failed	out/nt-books/Broken.epub	" out/nt-data/ao3/index.tsv && [ -e out/nt-books/Broken.epub ] &&
    grep -q "^screen=library$" out/nt-settings.cfg; then
    echo "reader: a book that won't open gets a notice, a failures.log line, and leaves the AO3 Library (not the Kindle)"
  else
    echo "FAILED: the can't-open notice (see out/nt.log, out/nt-data/ao3)" >&2
    exit 1
  fi
  # Reading orientation: More > Orientation + turns the reader to landscape (the page is laid out
  # 1696 wide), it's saved, and the reader comes back turned after reopening.
  find out -maxdepth 1 -name 'or-*' -exec rm -rf {} +
  out/cindro3-host --host out/or tests/orientation_script.txt > /dev/null 2> out/or.log
  out/cindro3-host --host out/or /dev/null > /dev/null 2>> out/or.log
  if [ "$(grep -c "reader: orientation 1 (1696 x 1272)" out/or.log)" -ge 2 ] &&
    grep -q "^reader_orientation=1$" out/or-settings.cfg; then
    echo "reader: More > Orientation turns the reader to landscape, and it stays turned after reopening"
  else
    echo "FAILED: reading orientation (see out/or.log)" >&2
    exit 1
  fi
  # Auto turn pages: More > Auto turn pages + (1 a minute); a minute later the page has turned.
  find out -maxdepth 1 -name 'at-*' -exec rm -rf {} +
  out/cindro3-host --host out/at tests/autoturn_script.txt > out/at.txt 2> /dev/null
  if grep -q "reader: chapter 1, page 2 of" out/at.txt; then
    echo "reader: auto turn pages turns a page after a minute"
  else
    echo "FAILED: auto turn pages (see out/at.txt)" >&2
    exit 1
  fi
  # The Dashboard: long-press a fic, Mark for Later, then Home > Dashboard opens on For Later with it.
  find out -maxdepth 1 -name 'db-*' -exec rm -rf {} +
  cp -R out/ao3-books out/db-books
  CINDRO3_BOOKS=out/db-books out/cindro3-host --host out/db tests/dashboard_script.txt > /dev/null 2> out/db.log
  if grep -q "dashboard: For Later, 1 books" out/db.log && grep -q "Lantern Tide.epub" out/db-data/ao3/later.txt; then
    echo "dashboard: Mark for Later puts a fic in the queue, and the Dashboard opens on For Later"
  else
    echo "FAILED: the Dashboard (see out/db.log)" >&2
    exit 1
  fi
  # End of Book: read a completed fic to its end; it becomes Finished and the End of Book screen shows.
  find out -maxdepth 1 -name 'eo-*' -exec rm -rf {} +
  cp -R out/ao3-books out/eo-books
  CINDRO3_BOOKS=out/eo-books out/cindro3-host --host out/eo tests/end_of_book_script.txt > /dev/null 2> out/eo.log
  if grep -q "reader: the end of the book (finished)" out/eo.log &&
    awk -F'\t' '$1 ~ /Lantern Tide/ && $2 == 2' out/eo-data/ao3/marks.tsv | grep -q .; then
    echo "reader: the end of a fic marks it Finished and shows the End of Book screen"
  else
    echo "FAILED: End of Book (see out/eo.log)" >&2
    exit 1
  fi
  # The reader menu's Contents panel: tap a chapter, and the book is there.
  find out -maxdepth 1 -name 'ct-*' -exec rm -rf {} +
  out/cindro3-host --host out/ct tests/contents_script.txt > out/ct.txt 2> /dev/null
  if tail -1 out/ct.txt | grep -q "reader: chapter 3, page 1 of"; then
    echo "reader: the menu's Contents panel jumps to a chapter"
  else
    echo "FAILED: the Contents panel (see out/ct.txt)" >&2
    exit 1
  fi
  # Footnotes: tap a note mark, the note's page shows (with "‹ Back to where you were"); tap that,
  # and you're back where you were.
  find out -maxdepth 1 -name 'fn-*' -exec rm -rf {} +
  mkdir -p out/fn-books
  python3 -I tests/make_footnote_book.py out/fn-books/Footnotes.epub
  CINDRO3_BOOKS=out/fn-books out/cindro3-host --host out/fn tests/footnote_script.txt > out/fn.txt 2> out/fn.log
  if grep -q "reader: followed a link" out/fn.log && grep -q "reader: back from a link" out/fn.log &&
    grep -q "reader: chapter 2, page 10 of 10" out/fn.txt && tail -1 out/fn.txt | grep -q "chapter 1, page 1 of"; then
    echo "reader: a footnote opens on a tap, and Back returns to the page you were on"
  else
    echo "FAILED: footnotes (see out/fn.txt, out/fn.log)" >&2
    exit 1
  fi
  # Swipe back: from Settings, a swipe in from the left edge is Back (Home); in a book, the menu
  # goes away on a swipe from the left, and a swipe up from the bottom edge leaves the book.
  find out -maxdepth 1 -name 'sb-*' -exec rm -rf {} +
  printf 'screen=settings\n' > out/sb-settings.cfg
  out/cindro3-host --host out/sb tests/swipe_back_script.txt > out/sb.txt 2> out/sb.log
  if grep -q "gesture: swiped back" out/sb.log && grep -q "reader: swiped back from the menu" out/sb.log &&
    grep -q "^screen=home$" out/sb-settings.cfg; then
    echo "gestures: an edge swipe (left, or up from the bottom) does Back, and puts the reader menu away"
  else
    echo "FAILED: swipe back (see out/sb.txt, out/sb.log)" >&2
    exit 1
  fi
  # A book opened from the File Browser before any indexing is indexed then (and marked Reading).
  find out -maxdepth 1 -name 'ix-*' -exec rm -rf {} +
  mkdir -p out/ix-books
  python3 -I tests/make_footnote_book.py out/ix-books/Footnotes.epub
  printf 'screen=library\n' > out/ix-settings.cfg
  CINDRO3_BOOKS=out/ix-books out/cindro3-host --host out/ix tests/index_on_open_script.txt > out/ix.txt 2> out/ix.log
  if grep -q "ao3: indexed a book on opening it" out/ix.log &&
    grep -q "^other	out/ix-books/Footnotes.epub	" out/ix-data/ao3/index.tsv &&
    grep -q "^out/ix-books/Footnotes.epub	1	0$" out/ix-data/ao3/marks.tsv; then
    echo "ao3: a book opened before it was indexed is indexed then"
  else
    echo "FAILED: indexing on opening (see out/ix.txt, out/ix.log)" >&2
    exit 1
  fi
  # PIN Lock: Settings > Controls > PIN Lock sets a PIN (a mismatched confirm starts again); only a
  # salted hash is saved. Started again, the app asks for it; typing, delete; sleep and wake ask
  # again; left alone it sleeps; the right PIN opens it.
  find out -maxdepth 1 -name 'pn-*' -exec rm -rf {} +
  mkdir -p out/pn-books
  printf 'screen=settings\n' > out/pn-settings.cfg
  CINDRO3_BOOKS=out/pn-books out/cindro3-host --host out/pn tests/pin_set_script.txt > out/pn.txt 2> out/pn.log
  rm -f out/pn-0*
  CINDRO3_BOOKS=out/pn-books out/cindro3-host --host out/pn tests/pin_lock_script.txt > out/pn2.txt 2> out/pn2.log
  if grep -q "pin: PINs Didn't Match" out/pn.log && grep -q "pin: a new PIN is set" out/pn.log &&
    grep -q "^pin_lock=1" out/pn-settings.cfg && grep -q "^pin_hash=[0-9a-f]\{64\}$" out/pn-settings.cfg &&
    ! grep -q "2468" out/pn-settings.cfg out/pn.log out/pn2.log &&
    head -5 out/pn2.txt | grep -q "pin: Enter PIN, 0 of 4" && grep -q "pin: Enter PIN, 3 of 4" out/pn2.txt &&
    grep -q "power: awake, asking for the PIN" out/pn2.log && grep -q "power: pressing the power button" out/pn2.log &&
    tail -1 out/pn2.log | grep -q "pin: unlocked" && ! tail -3 out/pn2.txt | grep -q "pin:"; then
    echo "pin lock: set (hashed), asked for on starting and waking, back to sleep when left, opened by the PIN"
  else
    echo "FAILED: PIN Lock (see out/pn.txt, out/pn2.txt, out/pn.log, out/pn2.log)" >&2
    exit 1
  fi
  # A contents page: the User Manual's front page lists its topics as links; a tap just above "The
  # Reader Menu" (closer to it than to "Read a Book" above) opens that chapter (chapter 7).
  find out -maxdepth 1 -name 'mn-*' -exec rm -rf {} +
  mkdir -p out/mn-books
  python3 -I ../tools/make_manual.py ../HOWTO.md "out/mn-books/User Manual.epub" > /dev/null
  CINDRO3_BOOKS=out/mn-books out/cindro3-host --host out/mn tests/manual_script.txt > out/mn.txt 2> out/mn.log
  if grep -q "reader: followed a link" out/mn.log && tail -1 out/mn.txt | grep -q "reader: chapter 7,"; then
    echo "reader: a contents page's links open their chapters (the nearest link to a tap)"
  else
    echo "FAILED: contents-page links (see out/mn.txt, out/mn.log)" >&2
    exit 1
  fi
  # Go to %: More > Go to %, +10 five times, Go: the book is at 50%.
  find out -maxdepth 1 -name 'gp-*' -exec rm -rf {} +
  out/cindro3-host --host out/gp tests/gotopercent_script.txt > out/gp.txt 2> out/gp.log
  if grep -q "reader: went to 50%" out/gp.log; then
    echo "reader: Go to % jumps to the chosen place"
  else
    echo "FAILED: Go to % (see out/gp.log)" >&2
    exit 1
  fi
  # Settings > Reader > Status bar: tap Time left once, and it's "In chapter" (saved).
  find out -maxdepth 1 -name 'ss-*' -exec rm -rf {} +
  out/cindro3-host --host out/ss tests/statusbar_script.txt > /dev/null 2> /dev/null
  if grep -q "^sb_time_left=1$" out/ss-settings.cfg; then
    echo "settings: the status bar's parts change with a tap (time left in the chapter)"
  else
    echo "FAILED: status bar settings (see out/ss-settings.cfg)" >&2
    exit 1
  fi
  # Settings > Library: the folder picker sets the AO3 folder (into Longfic, Use This Folder) and
  # Never Index (tick Longfic and Read, Done).
  find out -maxdepth 1 -name 'fp-*' -exec rm -rf {} +
  cp -R out/ao3-books out/fp-books
  mkdir -p out/fp-books/Read
  printf 'screen=settings\n' > out/fp-settings.cfg
  CINDRO3_BOOKS=out/fp-books out/cindro3-host --host out/fp tests/folder_picker_script.txt > /dev/null 2> out/fp.log
  if grep -q "^ao3_folder=out/fp-books/Longfic$" out/fp-settings.cfg && grep -q "^never_index_0=out/fp-books/Longfic$" out/fp-settings.cfg &&
    grep -q "^never_index_1=out/fp-books/Read$" out/fp-settings.cfg; then
    echo "settings: the folder picker chooses the AO3 folder and the Never Index folders"
  else
    echo "FAILED: the folder picker (see out/fp.log, out/fp-settings.cfg)" >&2
    exit 1
  fi
  # Indexing follows them: the AO3 folder alone (1 book), or everything but a Never Index folder
  # (4 of 5); a fic left out keeps its status, and has it again when it's back. And Index on Open
  # indexes as the AO3 Library opens from Home.
  local run
  for run in folder never back auto; do
    find out -maxdepth 1 -name "ix$run-*" -exec rm -rf {} +
  done
  cp -R out/ao3-books out/ixfolder-books
  printf 'ao3_folder=out/ixfolder-books/Longfic\n' > out/ixfolder-settings.cfg
  CINDRO3_BOOKS=out/ixfolder-books out/cindro3-host --host out/ixfolder tests/index_script.txt > /dev/null 2> out/ixfolder.log
  cp -R out/ao3-books out/ixnever-books
  CINDRO3_BOOKS=out/ixnever-books out/cindro3-host --host out/ixnever tests/index_script.txt > /dev/null 2> out/ixnever.log
  printf 'out/ixnever-books/Longfic/The Long Road Home.epub\t2\t1\n' > out/ixnever-data/ao3/marks.tsv
  rm -f out/ixnever-settings.cfg
  printf 'never_index_0=out/ixnever-books/Longfic\n' > out/ixnever-settings.cfg
  CINDRO3_BOOKS=out/ixnever-books out/cindro3-host --host out/ixnever tests/index_script.txt > /dev/null 2>> out/ixnever.log
  local kept
  kept=$(grep -c "Long Road Home" out/ixnever-data/ao3/marks.tsv)
  printf 'never_index_0=\n' > out/ixnever-settings.cfg
  CINDRO3_BOOKS=out/ixnever-books out/cindro3-host --host out/ixnever tests/index_script.txt > /dev/null 2>> out/ixnever.log
  cp -R out/ao3-books out/ixauto-books
  printf 'auto_index=1\n' > out/ixauto-settings.cfg
  printf 'press AO3 Library\nwait 500\nwait 500\n' > out/ixauto-script.txt
  CINDRO3_BOOKS=out/ixauto-books out/cindro3-host --host out/ixauto out/ixauto-script.txt > /dev/null 2> out/ixauto.log
  if grep -q "ao3: indexing 1 books" out/ixfolder.log && grep -q "ao3: indexing 4 books" out/ixnever.log &&
    [ "$kept" = 1 ] && grep -q "^out/ixnever-books/Longfic/The Long Road Home.epub	2	1$" out/ixnever-data/ao3/marks.tsv &&
    [ "$(grep -c 'ao3: indexing 5 books' out/ixnever.log)" = 2 ] && grep -q "ao3: indexing 5 books" out/ixauto.log; then
    echo "ao3: indexing follows the AO3 folder and Never Index (statuses kept for fics left out); Index on Open"
  else
    echo "FAILED: AO3 folder / Never Index / Index on Open (see out/ixfolder.log, out/ixnever.log, out/ixauto.log)" >&2
    exit 1
  fi
  # Paragraph style: an AO3-style book (a blank line around every paragraph, and blank lines typed as
  # empty paragraphs) takes far fewer pages "Indented" (no gaps, indented first lines) than as the
  # book has it.
  find out -maxdepth 1 -name 'ps-*' -exec rm -rf {} +
  mkdir -p out/ps-books
  python3 -I tests/make_paragraph_book.py out/ps-books/Paragraphs.epub
  local own indented
  printf 'reader_book_style=1\n' > out/ps-settings.cfg
  own=$(CINDRO3_BOOKS=out/ps-books out/cindro3-host --host out/ps tests/paragraph_script.txt 2>/dev/null | grep "reader: chapter" | tail -1 | sed 's/.* of \([0-9]*\),.*/\1/')
  find out -maxdepth 1 -name 'ps-*' ! -name 'ps-books' -exec rm -rf {} +
  printf 'reader_book_style=0\n' > out/ps-settings.cfg
  indented=$(CINDRO3_BOOKS=out/ps-books out/cindro3-host --host out/ps tests/paragraph_script.txt 2>/dev/null | grep "reader: chapter" | tail -1 | sed 's/.* of \([0-9]*\),.*/\1/')
  if [ -n "$own" ] && [ -n "$indented" ] && [ "$indented" -lt "$own" ]; then
    echo "reader: Paragraph style Indented closes the gaps ($own pages as the book has it, $indented indented)"
  else
    echo "FAILED: paragraph style ($own / $indented pages)" >&2
    exit 1
  fi
  # A link to the web in a book: tapping it shows the Web Link screen (its address and a QR code),
  # and Back to the Story returns to the page.
  find out -maxdepth 1 -name 'wl-*' -exec rm -rf {} +
  mkdir -p out/wl-books
  python3 -I tests/make_link_book.py out/wl-books/Links.epub
  CINDRO3_BOOKS=out/wl-books out/cindro3-host --host out/wl tests/web_link_script.txt > out/wl.txt 2> out/wl.log
  if grep -q "reader: a link to the web, shown as a QR code" out/wl.log && ! grep -q "archiveofourown" out/wl.log &&
    tail -1 out/wl.txt | grep -q "reader: chapter 1, page 1"; then
    echo "reader: a web link shows its address as a QR code (never logged), and Back returns to the page"
  else
    echo "FAILED: web links (see out/wl.txt, out/wl.log)" >&2
    exit 1
  fi
  # Pictures in books (the reader's Text > Pictures): Show draws the picture (dark), Placeholder an
  # outlined frame with "Picture" (mostly white), Hide nothing (white). Paragraph Spacing None, Normal
  # and Extra lay the page out differently, and Embedded Styles off drops the book's paragraph margins
  # (a different page from Normal).
  local m
  local -a pcs
  for m in 0 1 2; do
    find out -maxdepth 1 -name "pc$m-*" -exec rm -rf {} +
    mkdir -p "out/pc$m-books"
    python3 -I tests/make_picture_book.py "out/pc$m-books/Pictures.epub"
    printf 'reader_images=%s\n' "$m" > "out/pc$m-settings.cfg"
    CINDRO3_BOOKS="out/pc$m-books" out/cindro3-host --host "out/pc$m" tests/open_middle_script.txt > /dev/null 2> "out/pc$m.log"
    pcs+=("$(python3 -I tests/pgm_brightness.py "out/pc$m-003.pgm" 500 400 760 600 1)")
  done
  for m in 0 1 2 e; do  # Paragraph Spacing None, Normal, Extra; and Normal with Embedded Styles off
    find out -maxdepth 1 -name "ps$m-*" -exec rm -rf {} +
    mkdir -p "out/ps$m-books"
    python3 -I tests/make_picture_book.py "out/ps$m-books/Pictures.epub"
    if [ "$m" = e ]; then printf 'reader_embedded=0\n' > out/pse-settings.cfg
    else printf 'reader_para_spacing=%s\n' "$m" > "out/ps$m-settings.cfg"; fi
    CINDRO3_BOOKS="out/ps$m-books" out/cindro3-host --host "out/ps$m" tests/open_middle_script.txt > /dev/null 2> "out/ps$m.log"
  done
  if [ "${pcs[1]}" -lt 100 ] && [ "${pcs[2]}" -gt 200 ] && [ "${pcs[2]}" -lt 255 ] && [ "${pcs[3]}" = 255 ] && ! cmp -s out/ps0-003.pgm out/ps1-003.pgm &&
    ! cmp -s out/ps1-003.pgm out/ps2-003.pgm && ! cmp -s out/pse-003.pgm out/ps1-003.pgm; then
    echo "reader: Pictures shows, frames or hides pictures; Paragraph Spacing and Embedded Styles change the layout"
  else
    echo "FAILED: pictures / paragraph spacing in books (brightness: ${pcs[*]}; see out/pc*-003.pgm, out/ps*-003.pgm)" >&2
    exit 1
  fi
  # Margins: Narrow puts the text 1 pixel from each edge of the screen (a design choice).
  find out -maxdepth 1 -name 'nm-*' -exec rm -rf {} +
  mkdir -p out/nm-books
  python3 -I tests/make_picture_book.py out/nm-books/Pictures.epub
  printf 'reader_margins=0\n' > out/nm-settings.cfg
  CINDRO3_BOOKS=out/nm-books out/cindro3-host --host out/nm tests/open_middle_script.txt > /dev/null 2> out/nm.log
  local extent
  extent=($(python3 -I tests/pgm_ink_extent.py out/nm-003.pgm 150 350))
  if [ "${extent[1]}" -le 3 ] && [ "${extent[2]}" -ge 1260 ]; then
    echo "reader: Narrow margins reach 1 pixel from the screen's edges (ink from x ${extent[1]} to ${extent[2]})"
  else
    echo "FAILED: Narrow margins (text ink from x ${extent[*]}; see out/nm-003.pgm)" >&2
    exit 1
  fi
  # A tap on a picture in a book shows it full screen (enlarged and dithered: dark across most of the
  # screen), and a tap goes back to the page.
  find out -maxdepth 1 -name 'pv-*' -exec rm -rf {} +
  mkdir -p out/pv-books
  python3 -I tests/make_picture_book.py out/pv-books/Pictures.epub
  CINDRO3_BOOKS=out/pv-books out/cindro3-host --host out/pv tests/picture_full_script.txt > out/pv.txt 2> out/pv.log
  if grep -q "reader: a picture, full screen" out/pv.log &&
    [ "$(python3 -I tests/pgm_brightness.py out/pv-004.pgm 100 500 1160 1200 1)" -lt 120 ] &&
    tail -1 out/pv.txt | grep -q "reader: chapter 1, page 1"; then
    echo "reader: a tap on a picture shows it full screen, and a tap goes back"
  else
    echo "FAILED: full-screen pictures (see out/pv.txt, out/pv.log, out/pv-004.pgm)" >&2
    exit 1
  fi
  # Pictures: Home background "Random picture" and Sleep screen "Random picture" use the pictures in
  # the sleep folder (out/pics here).
  find out -maxdepth 1 -name 'hp-*' -exec rm -rf {} +
  printf 'home_background=1\nsleep_screen=2\n' > out/hp-settings.cfg
  CINDRO3_PICTURES=out/pics out/cindro3-host --host out/hp tests/pictures_script.txt > /dev/null 2> out/hp.log
  if grep -q "home: background from a picture" out/hp.log && grep -q "power: sleep screen a picture" out/hp.log; then
    echo "home: a random picture behind the home screen, and on the sleep screen when chosen"
  else
    echo "FAILED: pictures (see out/hp.log)" >&2
    exit 1
  fi
  # The reader: open the middle book on the carousel, turn two pages, open the reader settings by a
  # swipe up from the bottom edge (and close them), then by a tap in the middle, make the text bigger,
  # close them, turn a page. Reopening the app comes back to that same page, at the bigger size.
  find out -name 'reading-*' -delete
  rm -rf out/reading-data
  out/cindro3-host --host out/reading tests/reader_script.txt > out/reading.txt 2> out/reading.log
  out/cindro3-host --host out/reading /dev/null > out/reading2.txt 2>> out/reading.log
  local last first
  last=$(grep "reader: chapter" out/reading.txt | tail -1)
  first=$(grep "reader: chapter" out/reading2.txt | head -1)
  if [ -n "$last" ] && [ "$last" = "$first" ] && echo "$last" | grep -q "12 pt" &&
    [ "$(grep -c "reader: chapter" out/reading.txt)" -ge 6 ]; then
    echo "reader: opened from the carousel, pages turned, settings pane both ways, text size, and back after reopening ($last)"
  else
    echo "FAILED: the reader (see out/reading.txt, out/reading2.txt, out/reading.log)" >&2
    exit 1
  fi
  # Bookmarks: long-press the reader's corner to add one, go home, open the all-books Bookmarks list,
  # long-press it and answer No (kept), long-press again and answer Yes (deleted), then Back goes home.
  # (Guards the bug where the delete dialog wasn't drawn on the home list and Back vanished.)
  find out -name 'bm-*' -delete
  rm -rf out/bm-data
  out/cindro3-host --host out/bm tests/bookmarks_script.txt > /dev/null 2> out/bm.log
  if grep -q "bookmark: added" out/bm.log && grep -q "delete dialog answered no" out/bm.log &&
    grep -q "delete dialog answered yes" out/bm.log && grep -qh "^bookmarks=0" out/bm-data/books/*.cfg &&
    grep -q "^screen=home" out/bm-settings.cfg; then
    echo "bookmarks: corner long-press adds, the home list's dialog keeps on No and deletes on Yes, Back goes home"
  else
    echo "FAILED: bookmarks (see out/bm.log and out/bm-*.pgm)" >&2
    exit 1
  fi
  # Opening a bookmark from the home screen's all-books list: three pages into a book, bookmark the
  # page (corner long-press), turn back to page 1 (where the book would reopen by itself), go home,
  # Bookmarks, tap it: the book opens on the bookmarked page, not where it was left.
  find out -name 'bo-*' -delete
  rm -rf out/bo-data
  out/cindro3-host --host out/bo tests/bookmark_open_script.txt > out/bo.txt 2> out/bo.log
  if grep -q "bookmark: added" out/bo.log && [ "$(grep -c 'reader: opened book' out/bo.log)" = 2 ] &&
    grep "reader: chapter" out/bo.txt | sed -n 9p | grep -q "page 1 of" &&
    grep "reader: chapter" out/bo.txt | tail -1 | grep -q "chapter 1, page 4 of"; then
    echo "bookmarks: a bookmark in the all-books list opens its book on that page"
  else
    echo "FAILED: opening from the all-books Bookmarks list (see out/bo.txt, out/bo.log)" >&2
    exit 1
  fi
  # Deleting a book (on a private copy of one test book, so out/books stays whole): open it, pin it,
  # long-press it in the Library and answer Yes. Every trace must go: the file, its .sdr
  # sidecar, its place file, its cache, and every mention in the settings.
  find out -maxdepth 1 -name 'del-*' -exec rm -rf {} +  # (a bare glob errors in zsh when nothing matches)
  mkdir -p out/del-books/Salt_and_Starlight.sdr
  cp out/books/Salt_and_Starlight.epub out/del-books/
  echo "notes" > out/del-books/Salt_and_Starlight.sdr/notes.txt
  CINDRO3_BOOKS=out/del-books out/cindro3-host --host out/del tests/delete_script.txt > /dev/null 2> out/del.log
  if grep -q "book: deleted" out/del.log && [ -z "$(ls -A out/del-books)" ] &&
    [ -z "$(ls -A out/del-data/books 2>/dev/null)" ] && [ -z "$(ls -A out/del-data/cache 2>/dev/null)" ] &&
    ! grep -q Salt_and_Starlight out/del-settings.cfg; then
    echo "delete: a book, its sidecar, place, cache and every settings mention are wiped"
  else
    echo "FAILED: deleting a book (see out/del.log, out/del-books, out/del-data)" >&2
    exit 1
  fi
  # An updated fic (the same file re-downloaded with new chapters: bigger, so a new id) keeps its place
  # and bookmarks when it's opened again, but a record left by a different fic that once had the same
  # file name isn't taken over. Then deleting it erases every record: its own, an older version's,
  # and a cover record from before 0.32.1 (no path in it, matched by title and author).
  find out -maxdepth 1 -name 'up-*' -exec rm -rf {} +
  mkdir -p out/up-books
  cp out/books/Salt_and_Starlight.epub out/up-books/
  CINDRO3_BOOKS=out/up-books out/cindro3-host --host out/up tests/update_read_script.txt > out/up1.txt 2> out/up1.log
  printf 'padding' >> out/up-books/Salt_and_Starlight.epub
  printf 'title=Some Other Fic\nauthor=Someone Else\nsource=out/up-books/Salt_and_Starlight.epub\nchapter=2\n' \
    > out/up-data/books/0000dddd.cfg
  CINDRO3_BOOKS=out/up-books out/cindro3-host --host out/up tests/update_reopen_script.txt > out/up2.txt 2> out/up2.log
  if grep -q "bookmark: added" out/up1.log && grep -q "book: an updated book keeps its place" out/up2.log &&
    grep "reader: chapter" out/up2.txt | head -1 | grep -q "page 4 of" &&
    [ "$(ls out/up-data/books | wc -l | tr -d ' ')" = 1 ] && grep -qh "^bookmarks=1" out/up-data/books/*.cfg &&
    ! grep -qh "Some Other Fic" out/up-data/books/*.cfg && [ "$(ls out/up-data/cache | wc -l | tr -d ' ')" = 1 ]; then
    echo "update: a re-downloaded fic keeps its place and bookmarks (not another fic's)"
  else
    echo "FAILED: reopening an updated book (see out/up2.log, out/up-data)" >&2
    exit 1
  fi
  printf 'title=Salt and Starlight\nauthor=M. Okafor\nsource=out/up-books/Salt_and_Starlight.epub\nchapter=0\n' \
    > out/up-data/books/0000aaaa.cfg
  printf 'title=Salt and Starlight\nauthor=M. Okafor\nno_cover=1\n' > out/up-data/books/0000bbbb.cfg
  printf 'title=Another Book\nauthor=Someone\n' > out/up-data/books/0000cccc.cfg
  mkdir -p out/up-data/cache/0000aaaa out/up-data/cache/0000bbbb
  CINDRO3_BOOKS=out/up-books out/cindro3-host --host out/up tests/delete_script.txt > /dev/null 2> out/up3.log
  if grep -q "book: deleted" out/up3.log && [ -z "$(ls -A out/up-books)" ] &&
    [ "$(ls out/up-data/books)" = "0000cccc.cfg" ] && [ -z "$(ls -A out/up-data/cache)" ]; then
    echo "update: deleting it erases its older versions' records and caches too"
  else
    echo "FAILED: deleting an updated book (see out/up3.log, out/up-data)" >&2
    exit 1
  fi
  # Deleting with PIN Lock on: start locked and unlock (PIN 2468), then delete a book from Browse All
  # Files: after Yes the PIN pad asks; Back keeps the book; the second time the PIN deletes it.
  find out -maxdepth 1 -name 'dp-*' -exec rm -rf {} +
  mkdir -p out/dp-books
  cp out/books/Salt_and_Starlight.epub out/dp-books/
  python3 -I tests/make_pin_settings.py out/dp-settings.cfg 2468
  CINDRO3_BOOKS=out/dp-books out/cindro3-host --host out/dp tests/delete_pin_script.txt > out/dp.txt 2> out/dp.log
  if grep -q "pin: unlocked" out/dp.log && [ "$(grep -c 'pin: asking for the PIN before deleting' out/dp.log)" = 2 ] &&
    grep -q "pin: delete cancelled, the book is kept" out/dp.log && grep -q "pin: right PIN, deleting the book" out/dp.log &&
    grep -q "book: deleted" out/dp.log && [ -z "$(ls -A out/dp-books)" ]; then
    echo "delete: with PIN Lock on, deleting a book takes the PIN (Back keeps it)"
  else
    echo "FAILED: deleting with PIN Lock (see out/dp.log)" >&2
    exit 1
  fi
  # Remove from Recents: open a fic, go home, Dashboard (it opens on Recents), long-press the fic,
  # Remove from Recents: it's off the list and kept off Home (until it's read again); the file stays.
  find out -maxdepth 1 -name 'rr-*' -exec rm -rf {} +
  cp -R out/ao3-books out/rr-books
  CINDRO3_BOOKS=out/rr-books out/cindro3-host --host out/rr tests/remove_recent_script.txt > out/rr.txt 2> out/rr.log
  if grep -q "dashboard: Recents, 1 books" out/rr.log && grep -q "dashboard: removed a book from Recents" out/rr.log &&
    ! grep -q "^recent_0=." out/rr-settings.cfg && grep -q "^off_home_0=out/rr-books/Lantern Tide.epub" out/rr-settings.cfg &&
    [ -e "out/rr-books/Lantern Tide.epub" ]; then
    echo "dashboard: Remove from Recents takes a book off Recents and Home, and keeps the file"
  else
    echo "FAILED: Remove from Recents (see out/rr.log, out/rr-settings.cfg)" >&2
    exit 1
  fi
  # Books on Home: Hidden: Home shows no books, so it never makes the Book Cover background from one.
  find out -maxdepth 1 -name 'hh-*' -exec rm -rf {} +
  printf 'screen=home\nhome_hide_books=1\nrecent_0=out/books/Salt_and_Starlight.epub\n' > out/hh-settings.cfg
  out/cindro3-host --host out/hh /dev/null > out/hh.txt 2> out/hh.log
  if [ -e out/hh-001.pgm ] && ! grep -q "home: background from the book" out/hh.log; then
    echo "home: Books on Home: Hidden shows no book (and no book cover behind Home)"
  else
    echo "FAILED: Books on Home: Hidden (see out/hh.log)" >&2
    exit 1
  fi
  # The carousel is a ring of five books, however many have been opened: five swipes come back around.
  find out -maxdepth 1 \( -name 'cr-*' -o -name 'crd-*' -o -name 'crf-*' \) -exec rm -rf {} +
  { echo "screen=home"; local at=0 book
    for book in out/books/*_*.epub out/books/omnibus.epub; do echo "recent_$at=$book"; at=$((at + 1)); done
  } > out/cr-settings.cfg
  out/cindro3-host --host out/cr tests/carousel_script.txt > out/cr.txt 2> out/cr.log
  if [ "$(grep -c '^recent_[0-9]*=out' out/cr-settings.cfg)" -ge 7 ] && [ -e out/cr-006.pgm ] &&
    same_picture out/cr-001.pgm out/cr-006.pgm && ! same_picture out/cr-001.pgm out/cr-005.pgm &&
    ! same_picture out/cr-001.pgm out/cr-002.pgm; then
    echo "home: the carousel holds the last five books"
  else
    echo "FAILED: the home carousel's five books (see out/cr.log, out/cr-*.pgm)" >&2
    exit 1
  fi
  # Deleting one of the five clears it from the carousel, and the last book pushed off comes back: Home
  # is then the same, all the way round, as a fresh start with only the other books.
  mkdir -p out/cr-books && cp out/books/*_*.epub out/books/omnibus.epub out/cr-books/
  sed 's|=out/books/|=out/cr-books/|' out/cr-settings.cfg | grep -E '^(screen|recent_[0-9]*)=.' > out/crd-settings.cfg
  CINDRO3_BOOKS=out/cr-books out/cindro3-host --host out/crd tests/carousel_delete_script.txt > out/crd.txt 2> out/crd.log
  grep -v '^recent_0=' <(sed 's|=out/books/|=out/cr-books/|' out/cr-settings.cfg | grep -E '^(screen|recent_[0-9]*)=.') > out/crf-settings.cfg
  CINDRO3_BOOKS=out/cr-books out/cindro3-host --host out/crf tests/carousel_script.txt > out/crf.txt 2> out/crf.log
  local -a crd=(out/crd-*.pgm(N)) crf=(out/crf-*.pgm(N))
  local same=0 i
  for i in 1 2 3 4 5 6; do same_picture "${crd[-i]:-none}" "${crf[-i]:-none}" 2>/dev/null && same=$((same + 1)); done
  if grep -q "book: deleted" out/crd.log && [ ! -e out/cr-books/A_Map_of_Small_Rains.epub ] && [ "$same" = 6 ]; then
    echo "home: a deleted book leaves the carousel, and the last one pushed off comes back"
  else
    echo "FAILED: deleting a book on the carousel (see out/crd.log, out/crd-*.pgm; $same of 6 screens match)" >&2
    exit 1
  fi
  # Sleep and wake: the power button blanks the screen (white, with only "CindrO3 / Kindles are for
  # fanfics." in the middle: the top and bottom thirds, where the page was, are all white), touches while
  # asleep do nothing,
  # waking shows the wake screen, no swipe in 8 s goes back to sleep, a tap doesn't unlock, and a
  # swipe up from the bottom returns to the same page.
  find out -maxdepth 1 -name 'pw-*' -exec rm -rf {} +  # (a bare glob errors in zsh when nothing matches)
  out/cindro3-host --host out/pw tests/power_script.txt > out/pw.txt 2> out/pw.log
  local blank top bottom middle
  top=$(python3 -I tests/pgm_brightness.py out/pw-004.pgm 0 0 1271 560)
  bottom=$(python3 -I tests/pgm_brightness.py out/pw-004.pgm 0 1130 1271 1695)
  middle=$(python3 -I tests/pgm_brightness.py out/pw-004.pgm 0 700 1271 1000)
  blank=$([ "$top" = 255 ] && [ "$bottom" = 255 ] && [ "$middle" -lt 255 ] && echo 255 || echo "$top/$middle/$bottom")
  # Then a slow drag (finger down near the bottom, moved up in steps) must also unlock, with the sword
  # rising with the finger: fast-refresh frames while dragging.
  if [ "$blank" = "255" ] && [ "$(grep -c 'power: asleep' out/pw.log)" = "3" ] &&
    grep -q "pressing the power button" out/pw.log && [ "$(grep -c 'unlocked by a swipe up' out/pw.log)" = "2" ] &&
    [ "$(grep -c 'fast refresh' out/pw.txt)" -ge 2 ] && tail -1 out/pw.txt | grep -q "reader: chapter 1, page 1"; then
    echo "power: sleep blanks the screen (only the app's name in the middle); the sword rises with a drag, the slider waits 8 s, then the same page"
  else
    echo "FAILED: sleep and wake (see out/pw.txt, out/pw.log, out/pw-*.pgm)" >&2
    exit 1
  fi
  # The bug that stranded a Kindle on a blank page: it woke but the wake event never arrived. A touch
  # must then bring up the wake screen, and so must the periodic state check with no touch at all.
  find out -maxdepth 1 -name 'st-*' -exec rm -rf {} +  # (a bare glob errors in zsh when nothing matches)
  out/cindro3-host --host out/st tests/stuck_script.txt > out/st.txt 2> out/st.log
  if grep -q "touched while asleep, but the Kindle is active" out/st.log &&
    grep -q "checked while asleep, but the Kindle is active" out/st.log &&
    [ "$(grep -c 'unlocked by a swipe up' out/st.log)" = "2" ] && tail -1 out/st.txt | grep -q "reader: chapter 1, page 1"; then
    echo "power: a missed wake event can't strand the Kindle (touch or state check brings the wake screen)"
  else
    echo "FAILED: missed-wake failsafe (see out/st.txt, out/st.log)" >&2
    exit 1
  fi
  # The bug where the wake screen popped up by itself: falling into deep sleep, the Kindle reports
  # readyToSuspend; that must count as asleep (no wake screen), and a real wake must still show it.
  find out -maxdepth 1 -name 'pb-*' -exec rm -rf {} +
  out/cindro3-host --host out/pb tests/popback_script.txt > /dev/null 2> out/pb.log
  if ! grep -q "while asleep, but the Kindle is" out/pb.log && grep -q "awake, waiting for a swipe up" out/pb.log &&
    grep -q "unlocked by a swipe up" out/pb.log; then
    echo "power: readyToSuspend counts as asleep (no pop-up wake screen); a real wake still works"
  else
    echo "FAILED: wake screen pop-back (see out/pb.log)" >&2
    exit 1
  fi
  # Waking must not blast light: without a light sensor the app's brightness is restored whatever the
  # Kindle woke at; with one (auto-brightness may be on) the Kindle's dimmer level is followed, but
  # never one brighter than yours.
  find out -maxdepth 1 -name 'lw-*' -exec rm -rf {} +
  out/cindro3-host --host out/lw tests/light_wake_script.txt > /dev/null 2> out/lw.log
  if [ "$(grep -c 'waking, kept at your brightness 12 (the Kindle had 24)' out/lw.log)" = "2" ] &&
    grep -q "waking, following the Kindle's 3 (it has a light sensor" out/lw.log &&
    [ "$(grep -c 'unlocking' out/lw.log)" = "1" ]; then
    echo "light: waking keeps your brightness (no sensor), follows a dimmer auto level, never wakes brighter"
  else
    echo "FAILED: light on waking (see out/lw.log)" >&2
    exit 1
  fi
  # Exit: tapping it answers at once with a goodbye page (fast refresh) and closes the app; nothing after
  # the tap is handled.
  find out -maxdepth 1 -name 'ex-*' -exec rm -rf {} +
  out/cindro3-host --host out/ex tests/exit_script.txt > out/ex.txt 2> out/ex.log
  if grep -q "exit: closing" out/ex.log && grep -q "exit: closed in" out/ex.log &&
    tail -1 out/ex.txt | grep -q "fast refresh" && ! grep -q "reader:" out/ex.txt; then
    echo "exit: a goodbye page at once, then the app closes ($(grep -o 'closed in [0-9]* ms' out/ex.log))"
  else
    echo "FAILED: exit (see out/ex.txt, out/ex.log)" >&2
    exit 1
  fi
  # The wake slider's white border: drawn over a blank sleep background and over a solid black one,
  # every pixel within 4 px of the slider's ink must be white over the black (visible on any picture).
  find out -maxdepth 1 -name 'bd-*' -exec rm -rf {} +
  printf 'sleep\nwake\n' > out/bd-script.txt
  out/cindro3-host --host out/bd-plain out/bd-script.txt > /dev/null 2>&1
  CINDRO3_SLEEP_TEST=black out/cindro3-host --host out/bd-dark out/bd-script.txt > /dev/null 2>&1
  if python3 -I tests/check_border.py out/bd-plain-003.pgm out/bd-dark-003.pgm 4 > out/bd.txt; then
    echo "wake: the slider keeps a 4 px white border over a dark sleep picture ($(cat out/bd.txt))"
  else
    echo "FAILED: the wake slider's border (see out/bd.txt, out/bd-*-003.pgm)" >&2
    exit 1
  fi
  # Fonts: pick Open Dyslexic, then start again and check it comes back. AvesO3's font sources stand in
  # for the Kindle's fonts: point AVESO3_FONTS at lib/EpdFont/builtinFonts/source in a copy of AvesO3.
  local aveso3_fonts="${AVESO3_FONTS:-}"
  if [ -d "$aveso3_fonts" ]; then
    find out -name 'fonts-*' -delete
    CINDRO3_FONT_DIRS="$aveso3_fonts" out/cindro3-host --host out/fonts tests/fonts_script.txt > /dev/null 2> out/fonts.log
    CINDRO3_FONT_DIRS="$aveso3_fonts" out/cindro3-host --host out/fonts /dev/null > /dev/null 2>> out/fonts.log
    if grep -q "ui_font=Open Dyslexic" out/fonts-settings.cfg && grep -q "now using Open Dyslexic" out/fonts.log &&
      ! grep -q "isn't available" out/fonts.log; then
      echo "fonts: Open Dyslexic chosen, saved and used again after a restart"
    else
      echo "FAILED: choosing a font (see out/fonts.log)" >&2
      exit 1
    fi
    # Every listed font can write its own name (no "□" boxes); fonts that can't are left out.
    c++ "${COMMON[@]}" tests/font_probe.cpp "$UI/src/FreeInkUI.cpp" "$FONT/src/TtfFont.cpp" "$FONT/src/Gpos.cpp" \
      -o out/font_probe
    if out/font_probe "$aveso3_fonts" | tee out/font_probe.txt | grep -q "^0 of"; then
      echo "fonts: no font in the list would show boxes ($(tail -1 out/font_probe.txt | sed 's/.*(//;s/)//'))"
    else
      echo "FAILED: some fonts would show boxes (see out/font_probe.txt)" >&2
      exit 1
    fi
  else
    echo "fonts: skipped (set AVESO3_FONTS to AvesO3's lib/EpdFont/builtinFonts/source to run it)"
  fi
  check_models
}

# Every screen of the app, at the size of every Kindle it's for (tests/check_models.py; about half a
# minute). `./build.sh models [NAME]` runs just this, once ./build.sh test has made its pictures.
check_models() {
  if python3 -I tests/check_models.py "$@" > out/models.txt 2>&1; then
    echo "models: $(cat out/models.txt)"
  else
    echo "FAILED: some screens don't fit some Kindles (out/cm-*.txt):" >&2
    cat out/models.txt >&2
    exit 1
  fi
}

build_kindle() {
  # Zig compiles for the Kindle's ARM chip (hard float, "kindlehf") and an old
  # glibc, so the program runs on the Kindle's own C library. Its C++ library is linked in.
  # The CPU is the Cortex-A9, the oldest core on a hard-float Kindle (Paperwhite 4, Kindle 2019):
  # it has no hardware divide and only VFPv3, so code built for the A7 (as before 0.32.1) dies there
  # with "Illegal instruction". A9 code runs on every later core.
  local target="arm-linux-gnueabihf.2.17"
  local cpu="-mcpu=cortex_a9"
  # FBInk's library lives in its own folder: rebuild it whenever the target changes.
  if [ ! -f "$FBINK/Release/libfbink.a" ] || [ "$(cat out/fbink-target.txt 2>/dev/null)" != "$target $cpu" ]; then
    (cd "$FBINK" && make clean >/dev/null 2>&1; make staticlib KINDLE=1 MINIMAL=true CC="zig cc -target $target $cpu" \
      AR="zig ar" RANLIB="zig ranlib" STRIP=true >/dev/null)
    echo "$target $cpu" > out/fbink-target.txt
  fi
  book_c_objects out/obj-kindle-a9 zig cc -target "$target" $cpu
  # With LLVM (Homebrew's llvm): link with symbols, check for instructions an A9 can't run (the
  # symbols mark which bytes are code and which are data, so a constant that looks like a divide
  # isn't counted), then strip with llvm-strip (Zig's objcopy can't strip ARM programs). Without
  # LLVM: Zig strips while linking, and the check is skipped with a note.
  local link=(zig c++ -target "$target" $cpu "${COMMON[@]}" -DCINDRO3_KINDLE -I"$FBINK"
    "${SOURCES[@]}" "${BOOK_OBJECTS[@]}" src/panel_kindle.cpp src/kindle_input.cpp "$FBINK/Release/libfbink.a")
  local od
  od=$(llvm_tool llvm-objdump)
  if [ -n "$od" ] && [ -x "$(dirname "$od")/llvm-strip" ]; then
    "${link[@]}" -o out/cindro3-unstripped
    check_kindle_cpu out/cindro3-unstripped
    "$(dirname "$od")/llvm-strip" -o out/cindro3 out/cindro3-unstripped
  else
    echo "note: LLVM not found (brew install llvm), so the Cortex-A9 instruction check was skipped" >&2
    "${link[@]}" -s -o out/cindro3
  fi
  echo "built out/cindro3 for Kindle ($(file -b out/cindro3 | cut -d, -f1-2))"
}

# Fails the build if the Kindle program holds instructions a Cortex-A9 can't run (hardware divide,
# VFPv4 fused multiply-add). Needs llvm-objdump (Homebrew's llvm); without it, says so and goes on.
# An LLVM tool by name: on the PATH, or in Homebrew's llvm (which isn't put on the PATH). "" if none.
llvm_tool() {
  command -v "$1" 2>/dev/null || ls "/opt/homebrew/opt/llvm/bin/$1" "/usr/local/opt/llvm/bin/$1" 2>/dev/null | head -1 || true
}

check_kindle_cpu() {
  local od
  od=$(llvm_tool llvm-objdump)
  if [ -z "$od" ]; then
    echo "note: llvm-objdump not found (brew install llvm), so the Cortex-A9 instruction check was skipped" >&2
    return 0
  fi
  local bad
  # The binary's own attributes say "A9", which would hide these from the disassembler: decode with
  # divide and VFPv4 switched on, so a stray A7-built object can't slip through.
  bad=$("$od" -d --mattr=+hwdiv-arm,+hwdiv,+vfp4 "$1" | grep -c -E '[[:space:]](sdiv|udiv|vfma|vfms|vfnma|vfnms)([.[:space:]]|$)' || true)
  if [ "$bad" -ne 0 ]; then
    echo "FAILED: $1 has $bad instructions a Cortex-A9 Kindle can't run (Paperwhite 4, Kindle 2019)" >&2
    exit 1
  fi
}

build_package() {
  build_kindle
  local stage=out/package/cindro3
  rm -rf out/package && mkdir -p "$stage/bin"
  cp package/manifest.json package/launch.sh package/install.sh package/uninstall.sh "$stage/"
  cp package/CindrO3.sh "$stage/"
  cp out/cindro3 "$stage/bin/cindro3"
  cp "$FBINK/LICENSE" "$stage/LICENSE.FBInk"
  # Hyphenation patterns for the reader (American English, from TeX's hyph-utf8; see LICENSE).
  make_test_books
  mkdir -p "$stage/data"
  cp out/hyph-en-us.fibh "$stage/data/"
  # The built-in User Manual (Settings > User Manual), made from HOWTO.md so it's always current.
  python3 -I ../tools/make_manual.py ../HOWTO.md "$stage/data/manual.epub"
  cp "$BOOK/third_party/hyphen-patterns/LICENSE" "$stage/data/LICENSE.hyphenation"
  mkdir -p "$stage/fonts"
  cp src/fonts/*.ttf src/fonts/UFL.txt src/fonts/OFL.txt src/fonts/OFL-PixelifySans.txt "$stage/fonts/"
  chmod +x "$stage"/*.sh "$stage/bin/cindro3"
  # A .kpkg is a gzip tar with manifest.json at its root. Its files belong to root, as everything on the
  # Kindle does, and not to whoever built it (tar would write their user name into the package).
  local kpkg="out/cindro3_${VERSION}_kindlehf.kpkg"
  (cd "$stage" && COPYFILE_DISABLE=1 tar --format ustar --uid 0 --gid 0 --uname root --gname root -czf "../../../$kpkg" manifest.json *.sh bin data fonts LICENSE.FBInk)
  echo "built $kpkg"
  tar -tzf "$kpkg"
}

build_install() {
  # Installs the package on the Kindle over USB in ONE connection (the Kindle leaves USB mode when a
  # connection closes, so every step has to happen in a single go). Waits up to 10 minutes for it.
  build_package
  cc -O2 -Wall -o out/kindle_sync ../tools/kindle_sync.c $(pkg-config --cflags --libs libmtp)
  cat > out/install_session.txt <<SESSION
putdir out/package/cindro3 /kmc/kpm/packages/cindro3
put out/package/cindro3/CindrO3.sh /kmc/kpm/packages/cindro3/scriptlets/CindrO3.sh
put out/package/cindro3/CindrO3.sh /documents/CindrO3.sh
ls /kmc/kpm/packages/cindro3
ls /kmc/kpm/packages/cindro3/bin
SESSION
  echo "Plug in the Kindle (screen awake, Send to Kindle closed)..."
  for _ in $(seq 1 300); do
    if [ "$(ioreg -p IOUSB -l -w0 | grep -c 'Kindle Paperwhite')" -gt 0 ]; then
      sleep 3
      out/kindle_sync out/install_session.txt
      return
    fi
    sleep 2
  done
  echo "The Kindle did not appear within 10 minutes." >&2
  return 1
}

# The KPM repository published with the project (../kpm): the package goes into
# packages/cindro3/artifacts/, and manifest.v2.json lists every package there (the fields KPM's own
# kpm-helper.py writes). Kindles add it with ;kpm add-repo <the manifest's raw URL>.
build_kpm() {
  build_package
  local repo=../kpm art=../kpm/packages/cindro3/artifacts
  mkdir -p "$art"
  cp "out/cindro3_${VERSION}_kindlehf.kpkg" "$art/"
  python3 -I - "$repo" package/manifest.json <<'PY'
import json, os, re, sys
repo, pkg_manifest = sys.argv[1], sys.argv[2]
pkg = json.load(open(pkg_manifest))
art_dir = os.path.join(repo, "packages", pkg["id"], "artifacts")
artifacts = []
for name in sorted(os.listdir(art_dir)):
    m = re.fullmatch(re.escape(pkg["id"]) + r"_(\d+)\.(\d+)\.(\d+)_kindlehf\.kpkg", name)
    if m:
        artifacts.append({"url": "packages/%s/artifacts/%s" % (pkg["id"], name),
                          "version": [int(m.group(1)), int(m.group(2)), int(m.group(3))],
                          "dependencies": pkg.get("dependencies", []),
                          "supported_platforms": pkg["supported_platforms"]})
artifacts.sort(key=lambda a: a["version"])
manifest = {"manifest_version": 2, "id": "cindro3-repo", "name": "CindrO3",
            "description": "CindrO3, an AO3 reader for jailbroken Kindles",
            "packages": {pkg["id"]: {"name": pkg["name"], "author": pkg["author"],
                                     "description": pkg["description"], "artifacts": artifacts}}}
with open(os.path.join(repo, "manifest.v2.json"), "w") as f:
    json.dump(manifest, f, indent=2)
    f.write("\n")
print("kpm: %d package version(s) in %s/manifest.v2.json, newest %s" %
      (len(artifacts), repo, ".".join(map(str, artifacts[-1]["version"]))))
PY
}

# A simulator frame (PGM) shrunk by half (2 x 2 averaging) into a PNG: half_png IN.pgm OUT.png
half_png() {
  python3 -I - "$1" "$2" <<'PY'
import struct, sys, zlib
data = open(sys.argv[1], "rb").read()
parts = data.split(b"\n", 4)
w, h = map(int, parts[2].split())
px = parts[4]
W, H = w // 2, h // 2
rows = []
for y in range(H):
    a, b = px[2 * y * w:(2 * y + 1) * w], px[(2 * y + 1) * w:(2 * y + 2) * w]
    rows.append(bytes((a[2 * x] + a[2 * x + 1] + b[2 * x] + b[2 * x + 1]) // 4 for x in range(W)))
raw = b"".join(b"\0" + r for r in rows)
def chunk(t, b): return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xffffffff)
open(sys.argv[2], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 0, 0, 0, 0)) +
                             chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
PY
}

# The README's screenshots (../docs/screenshots), from the simulator with made-up fics only
# (tests/make_showcase_books.py): Home with their covers, the AO3 Library with a few statuses, and
# the PIN pad with two digits typed.
build_screenshots() {
  build_host
  make_test_books > /dev/null  # (the hyphenation patterns)
  export CINDRO3_FONTS=src/fonts CINDRO3_HYPHENATION=out/hyph-en-us.fibh CINDRO3_BOOKS=out/shot-books
  find out -maxdepth 1 -name 'shot*' -exec rm -rf {} +
  mkdir -p out/shot-books ../docs/screenshots
  python3 -I tests/make_showcase_books.py out/shot-books
  out/cindro3-host --host out/shot tests/index_script.txt > /dev/null 2> out/shot.log  # index them
  local b=out/shot-books
  # Statuses for the Library's first page: Reading (a favourite), Waiting, Finished, New Chapter.
  printf '%s\t1\t1\n%s\t3\t0\n%s\t2\t1\n%s\t4\t0\n' "$b/A Map of Small Rains.epub" \
    "$b/Ninety-Nine Lanterns.epub" "$b/Salt and Starlight.epub" "$b/Starfall Academy Year Two.epub" > out/shot-data/ao3/marks.tsv
  local name screen
  for name in home library; do
    screen=home; [ "$name" = library ] && screen=ao3
    find out -maxdepth 1 -name 'shot-0*' -delete
    printf 'screen=%s\nhome_background=3\n' "$screen" > out/shot-settings.cfg
    out/cindro3-host --host out/shot /dev/null > /dev/null 2>> out/shot.log
    half_png out/shot-001.pgm "../docs/screenshots/$name.png"
  done
  find out -maxdepth 1 -name 'shot-0*' -delete
  python3 -I tests/make_pin_settings.py out/shot-settings.cfg 2468  # PIN Lock on, a made-up PIN
  printf 'tap 636 1166\ntap 469 1288\nup\n' > out/shot-script.txt
  out/cindro3-host --host out/shot out/shot-script.txt > /dev/null 2>> out/shot.log
  half_png "$(ls out/shot-0*.pgm | tail -1)" ../docs/screenshots/lock.png
  ls -l ../docs/screenshots
}

case "${1:-host}" in
  host) build_host ;;
  test) build_tests ;;
  models) shift; build_host; make_test_books; check_models "$@" ;;
  books) make_test_books && ls out/books ;;
  kindle) build_kindle ;;
  package) build_package ;;
  install) build_install ;;
  kpm) build_kpm ;;
  screenshots) build_screenshots ;;
  *) echo "usage: $0 host|test|models|books|kindle|package|install|kpm|screenshots" >&2; exit 2 ;;
esac
