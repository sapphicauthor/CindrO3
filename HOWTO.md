# How to

Step-by-step instructions for CindrO3, the AO3 reader app for jailbroken Kindles. Each section stands
on its own. The **Use CindrO3** section is also the app's built-in User Manual (Settings > User
Manual).

- [Install or update CindrO3](#install-or-update-cindro3)
- [Copy books to the Kindle](#copy-books-to-the-kindle)
- [Use CindrO3](#use-cindro3)
- [Send fics from the browser (coming soon)](#send-fics-from-the-browser-coming-soon)
- [If something goes wrong](#if-something-goes-wrong)
- [Remove CindrO3](#remove-cindro3)

---

## Install or update CindrO3

You need a **jailbroken Kindle on firmware 5.16.3 or newer** with **KPM**, the Kindle Package Manager
that comes with the current jailbreak (see [KindleModding](https://kindlemodding.org)). CindrO3 is
built for Kindles that run "kindlehf" software, which is every Kindle on firmware 5.16.3 or newer
(Settings > Device Options > Device Info shows yours). Older firmware can't run it: CindrO3 says so
on the screen and changes nothing.

**Which Kindles:** CindrO3 has only been tested on the **Paperwhite (2024)**, the one Kindle its
creator has. It should also work on the Paperwhite (2018), the Kindle (2019), (2022) and (2024), the
Oasis (2019), the Scribe and the Colorsoft. On the Paperwhite (2021), one owner got a white screen
with version 0.32.0, and the cause isn't known yet. If yours isn't a Paperwhite (2024), please say how it
went (see **Reporting a problem** under [If something goes wrong](#if-something-goes-wrong)).

**Over Wi-Fi (KPM):** type each line into the Kindle's search bar and press Enter.

```text
;kpm add-repo https://raw.githubusercontent.com/sapphicauthor/CindrO3/main/kpm/manifest.v2.json
;kpm update
;kpm install cindro3
```

Then tap **CindrO3** in your Kindle library (the shortcut can take a moment to appear), or type
`;kpm launch cindro3`. You only add the repository once.

**To update over Wi-Fi:** close CindrO3 first (**Return to Kindle**), then type these into the search
bar:

```text
;kpm update
;kpm install cindro3
```

The first looks for new versions; the second installs the newest CindrO3 over the one you have. To
update everything you've installed with KPM at once, use `;kpm upgrade` as the second line instead.

**Over USB (no Wi-Fi):**

1. Download the newest `cindro3_..._kindlehf.kpkg` from the
   [`kpm/packages/cindro3/artifacts`](kpm/packages/cindro3/artifacts) folder. It's an ordinary
   `.tar.gz` archive: rename it to end in `.tar.gz` and open it, which gives you a folder of files.
2. Connect the Kindle (see [Copy books to the Kindle](#copy-books-to-the-kindle)).
3. On the Kindle, make the folder `kmc/kpm/packages/cindro3` and copy all those files into it.
4. Copy `CindrO3.sh` from them into the Kindle's `documents` folder too: that's the library
   shortcut.
5. Eject the Kindle and tap **CindrO3** in the library.

**To update over USB:** close CindrO3, then do the same steps with the newer file, replacing the old
files.

Updating keeps everything: your settings, PIN, AO3 Library, bookmarks and reading places live in
the `cindro3` folder on the Kindle, which installing never touches.

## Copy books to the Kindle

CindrO3 reads the EPUB and TXT files on your Kindle: anything you download from AO3 (choose
**EPUB**) or make with FanFicFare.

1. Plug the Kindle into your computer with a data cable (some cables only charge), and keep its
   screen awake: when it sleeps, it disconnects.
2. Newer Kindles (like the Paperwhite 2024) connect like a phone, not like a USB stick. On Windows
   and Linux they appear as a device; on a Mac, use Amazon's **Send to Kindle** app (its USB File
   Manager).
3. Copy your books into the Kindle's `documents` folder (any folder works; `documents` is usual).
4. In CindrO3, open the **AO3 Library** and tap **Index New Books** (in its menu).

## Use CindrO3

- **Getting Around:** the home screen shows your books as covers, with the menu under them: **AO3
  Library**, **Dashboard**, **Bookmarks**, **Settings** and **Return to Kindle**.
  - **Tap** to choose; a **long press** means holding your finger still for about half a second (a
    little wobble is fine).
  - **Going back:** list screens have a button at the bottom (**Back**, **Home**, **Back to the
    Story**). Anywhere there's one, you can also **swipe in from the left edge** or **swipe up from
    the bottom edge**.
  - **Return to Kindle** (the home menu's last item) closes CindrO3 and gives the screen back to the
    Kindle. The power button only
    puts the Kindle to sleep; CindrO3 is still there when it wakes.
- **The Pane:** tap the top bar, or swipe down from the top edge. Swipe up, or tap below the card, to
  close it. Opening and closing it always cleans the screen with a full refresh, which also clears
  any ghosting (faint traces of earlier screens).
  - **Brightness** and **Warmth:** drag the bar, or tap **−** / **+** for one step. Warmth goes from
    cool (left) to warm amber (right). The Kindle keeps your levels after the app closes. The pane
    shows only what your Kindle has: Warmth needs a warm light (Paperwhite 2021 and newer, Oasis 3,
    Scribe, Colorsoft).
  - **Wi-Fi** and **Bluetooth:** on / off. With both off the Kindle is in **Airplane Mode** (the top
    of the pane says so); switch either one on to leave it.
  - **Night Mode:** white on black. **Backlight:** off remembers your brightness, on brings it back.
- **AO3 Library:** your fan fiction, read from the books themselves (the AO3 page at the front of
  every work downloaded from AO3 or exported with FanFicFare).
  - **Index New Books** (in the library's menu) looks through the whole Kindle, every folder you see
    over USB except the system's own, one book at a time with a progress bar. Tap **Stop** to finish
    early; what's done is kept. At the end it says how many fics it found and lists the books it
    couldn't read (also noted in `cindro3/ao3/failures.log`). Run it again after copying new fics:
    unchanged books are skipped, so it's quick.
  - **Each fic is a card,** as in AvesO3. The **square** shows the **rating** top left (G white,
    T light grey, M dark grey, E black), **your status** top right (R reading, F finished, a
    triangle for waiting), the **warnings** bottom left (**!** archive warnings, **!?** chose not to
    warn), and a **tick** (complete) or **cross** (in progress) bottom right. Beside it: title,
    author and series part; fandom and first tags; the start of the summary; chapters (`5/?` while
    unfinished), words and the date it was updated.
  - **Other books are listed too,** in the same order: EPUBs that aren't AO3 downloads and TXT files
    show their cover (or their file type in a box), title, author, chapters and words.
  - **Tap** a fic to read it (an unread fic becomes **Reading**). Swipe up or down
    to scroll four fics at a time (fewer when four don't fit on the screen, so you never miss one).
    It loops, so swiping on from the end brings you back to the start, and the other way round.
  - **Long-press** a fic for its menu: **Mark as Favorite**, **Mark for Later**, **Show AO3 Page
    QR** (scan it with your phone to open the fic on AO3), **Show Series**, **Book Status** (Unread,
    Reading, Finished, Waiting for Chapter, New Chapter Available), **Reindex Book**, and **Delete**.
    Opened from the Dashboard, a book in Recents also has **Remove from Recents**: it leaves Recents
    and Home (unless pinned) until you read it again; the book itself stays.
  - **The menu:** tap **▲ Menu** or swipe up from the bottom edge for **Sort**, **Sort & Filter**,
    **Index New Books**, **Browse All Files**, **Explicit** and **Home**. Tap above it, or swipe down, to
    close it.
  - **Explicit** (in the menu) shows only fics rated Explicit. It's black while it's on; tap it again to
    see everything.
  - **Sort:** Title A–Z / Z–A, Author A–Z / Z–A, Shortest or Longest First, Recently Updated, Newest
    or Oldest Added, Series, or Fandom A–Z.
  - **Tap a fandom or tag** on a card to see only the fics with it; **Back to the Previous List**
    (in the menu) returns to where you were.
  - **Sort & Filter** opens a sheet; change what you like, then tap **Apply** (Back leaves things as
    they were). Filter by **Fandom**, **Relationship**, **Character**, **Title Starts** / **Author
    Starts**, **Status** (Favorite, the five statuses, WIP, Completed; **Combine: All** means a fic
    must match every group, **Any** just one) and **Text or Tag** (separate words find any of them,
    "a phrase" in quotes, -word hides fics with it). Tap **×** to clear one choice, or **Clear All**.
    While a filter is on, the line at the top says **Filtered**. Your choices are remembered.
  - **Browse All Files** shows every folder and book on the Kindle, AO3 or not. Opening a book that
    isn't in the AO3 Library yet adds it.
  - **A book that won't open** shows a notice saying why. It leaves the AO3 Library and is noted in
    `cindro3/ao3/failures.log`; the file stays on your Kindle.
- **Dashboard:** tabs **For Later**, **New Chapters**, **WIPs** and **Recents**. It opens on the
  first one with something on it. Tap a book to read it; long-press a fic for its menu.
  - **For Later** is your reading queue (up to 10): long-press a fic and tap **Mark for Later**. Its
    square shows its place in the queue. **Remove from Later List**, or giving it another status,
    takes it off.
  - **New Chapters** and **WIPs** list the fics marked New Chapter Available or Waiting for Chapter;
    **Recents**, the books you've opened lately.
- **Read a Book:** copy `.epub` or `.txt` files to the Kindle over USB (any folder; `documents` is
  the usual one). Tap the middle cover on the home screen, or open a book from the AO3 Library or
  Browse All Files. Each book reopens on the page you left.
  - **Turn the page:** tap the right side (or swipe left) for the next page, the left side (or swipe
    right) for the one before.
  - **Text size:** **pinch** two fingers together to shrink the text, **spread** them to enlarge it.
    The page re-flows when you lift your fingers.
  - **Opened the wrong fic?** On its first page, swipe in from the **left edge** to go straight back
    to the list you came from.
  - **Footnotes:** tap a note mark to read the note; tap **‹ Back to Where You Were** to go back.
  - **Pictures:** tap one to see it full screen; tap again to go back. (Text > Pictures can show
    them as a placeholder frame or hide them.)
  - **Web links:** tap a link to a web page to see its address and a QR code: scan it with your
    phone to open the page. **Back to the Story** returns to the page.
  - **The end of a fic:** turning past the last page shows the End of Book screen. The fic becomes
    **Finished** (or **Waiting for Chapter** if it's a work in progress). **Series** lists the other
    parts you have, with the next one marked; **Back to the Story** returns to the last page.
  - **Pin a book:** long-press a cover on the home screen to keep it at the front (a dot in its
    corner shows it's pinned). Long-press again to unpin. You can pin up to five.
  - **The covers on Home** are five books: your pinned ones, then the last ones you opened. Each is as
    wide as its own cover, so none is cropped. Opening another pushes the oldest off (it's still in the AO3 Library). Pinned books count towards the five
    and never get pushed off. When a book is deleted or removed from Recents, the last one pushed off
    comes back.
- **The Reader Menu:** tap the **middle** of the page, or swipe up from the **bottom edge**. At the
  top: **‹** and **›** for the previous / next chapter, and a progress track (tap or drag the dot to
  jump anywhere). Below: **Contents**, **Text** and **More**. Swipe down, or tap the page, to put it
  away. (Where a panel has more rows than fit your screen, **‹** and **›** beside its name show the rest.)
  - **Contents:** the chapters (the one you're in is bold); tap one to go there.
  - **Text:** Reading Font, Font Size, **Paragraph Style** (Indented gives the printed-book look: no
    blank lines between paragraphs, first lines indented), **Paragraph Spacing** (None, Normal — the
    book's own — or Extra), Line Spacing, **Margins** (Narrow puts the text 1 pixel from the screen's edges),
    **Paragraph Alignment** (used wherever the book
    doesn't set its own), **Hyphenation**, **Embedded Styles** (off ignores the styling written into
    each chapter) and **Pictures** (Show, Placeholder — an outlined frame where each picture goes —
    or Hide). Tap **−** or **+**; the page changes behind the menu right away.
  - **More:** Bookmarks, Bookmark This Page, Go to %, Night Mode, Frontlight, **Orientation**
    (Portrait, Landscape, Upside Down, Landscape (Left)), **Auto Turn Pages** (off, or 1–12 a
    minute), Book Status, File Browser and Go Home.
- **Bookmarks:** in the reader menu's More, tap **Bookmark This Page** (tap it again to take the
  mark off), or **long-press the top-right corner** of the page. A small tab shows on marked pages.
  - **Bookmarks** (in More) lists this book's bookmarks; the home screen's **Bookmarks** gathers
    them from *all* your books. Tap one to open the book right there.
  - **Long-press a bookmark** in either list to delete it (it asks first).
- **Settings:** tabs along the top: **Display**, **Reader** and **Library**. Tap a row to change it.
  **User Manual** (at the bottom, beside **Back**) opens this guide.
  - **Interface Font** (Display) and **Reading Font** (Reader): every font on your Kindle, each
    shown in its own style. **CindrO3 Default (Pixelify Sans)** is the app's own pixel font, made to
    match its pixel art. Every font is sized to the same letter height. To add fonts, copy `.ttf`
    or `.otf` files into the Kindle's `fonts` folder over USB (keep names like `Lora-Regular.ttf`,
    `Lora-Bold.ttf`). Fonts that can't write English letters aren't listed.
  - **Interface Text Size:** **A−** / **A+**, from Smallest to Largest. Smaller text fits more fics
    on the screen. Your books keep their own text size. (With a wide font, the largest sizes stop
    growing where the words would no longer fit your Kindle's screen.)
  - **Home Screen:** Carousel (covers) or List. **Books on Home:** Shown, or **Hidden** for privacy
    (Home then shows no covers, titles or "Continue Reading"; your books are still in the AO3
    Library). **Home Background:** **Book Cover**, **Random
    Picture**, **Chosen Picture** (then **Choose Picture**), or **None** for plain white with nothing
    behind Home. Pictures are PNG or JPEG
    files in the Kindle's `sleep` folder.
  - **Sleep Screen:** **Blank** (the private choice, and the start: white, with just "CindrO3 —
    Kindles are for fanfics." in the middle), **Math-Made Cover**, or **Random Sleep BG**. **Night Mode:** white on black.
  - **Status Bar** (Reader): what the line under the page shows: title, page in the chapter, book %,
    **time left** (learnt from how fast you read), a progress bar, battery and clock.
  - **Library** (AvesO3's AO3 Library settings):
    - **AO3 Folder:** where Index New Books looks: the **Whole Kindle** (the start; every folder you
      see over USB except the system's own), or one folder: tap names to look inside, then **Use
      This Folder**. Run **Index New Books** afterwards. Fics left out keep their statuses and
      favorites, and have them again if they come back.
    - **Never Index:** tick folders that indexing should skip (tap a name to look inside), then
      **Done**.
    - **Hide Finished Fics:** leaves Finished fics out of the AO3 Library's list (they're still on
      the Kindle and in the Dashboard's Recents).
    - **Index on Open:** runs Index New Books each time you open the AO3 Library from Home (quick
      when nothing has changed).
  - **PIN Lock** and **Set / Change PIN** (Display, at the end): see below.
- **PIN Lock:** keeps the app private with a 4-digit PIN.
  - **Set / Change PIN** asks for your current PIN (if you have one), then the new one twice;
    setting one turns PIN Lock on. Tapping **PIN Lock** asks for the PIN to turn it off or on.
  - While it's on, the app asks for the PIN when it starts and every time the Kindle wakes. The
    number pad is deliberately small and low on the screen, so it's hard to read over your
    shoulder. A wrong PIN just clears; **Exit** in the pad's corner closes the app instead. Left
    alone for 20 seconds after waking, the Kindle goes back to sleep.
  - **Deleting a book** also asks for the PIN while PIN Lock is on (after you answer Yes);
    **Back** keeps the book.
  - Only a scrambled (hashed) form of the PIN is saved. Forgot it? Connect the Kindle to a computer
    and delete the `pin_` lines from `cindro3/settings.cfg`. (It keeps the app private from a quick
    look; the books themselves can still be read over USB.)
- **Sleep and Wake:** press the **power button** and the screen goes blank (just the app's name in
  the middle, with the Blank sleep screen) before the Kindle sleeps, so nobody can see what you were
  reading. Press it again to wake: **"Swipe Up — Adventure Awaits"**
  and a pixel sword in a moonlit pond appear. Put your thumb on the sword and **swipe up** to pull
  it out of the water; once its tip clears the surface you're back where you were. With no swipe
  within 8 seconds it goes back to sleep, so a bumped button in a bag doesn't wake it. With PIN Lock
  on, waking goes straight to the PIN pad.
  - If you wake it and the screen stays blank, **touch the screen**; the wake screen appears (it
    also appears on its own within a couple of seconds).
  - Waking uses **your** brightness, so it won't dazzle you in the dark.
- **Delete a Book:** long-press it in **Browse All Files** (or long-press a fic and choose
  **Delete**), then answer **Yes** (and type the PIN, if PIN Lock is on). This erases it for good: the file, its bookmarks, its reading
  place, any `.sdr` notes folder beside it, and everything CindrO3 remembered about it. **No** keeps
  it. The Kindle's own library is asked to look again when you exit CindrO3, so the title leaves it
  shortly after.
- **Everything Is Remembered:** Night Mode, your fonts, the screen you were on, your light
  settings, where you are in every book, your bookmarks and your pinned books. It's all kept in the
  `cindro3` folder on the Kindle (`settings.cfg` is plain text). Reinstalling the app doesn't touch
  it; deleting the folder resets the app.
- **Privacy:** the AO3 Library's index (titles, tags, summaries) stays in the `cindro3` folder on the
  Kindle and is never sent anywhere; the app's log never names a book.

## Send fics from the browser (coming soon)

**This doesn't work yet.** CindrO3 is meant to work with the
[Send to AvesO3](https://addons.mozilla.org/en-US/firefox/addon/send-to-aveso3/) Firefox extension
the way AvesO3 does, with nothing to change on the browser side. Two things are still missing: the
app can't receive fics over Wi-Fi yet, and AO3 has EPUB downloads turned off, so the extension has
nothing to send. These steps will be confirmed once both are fixed.

How it is planned to work:

1. Put the Kindle and the phone or computer on the same Wi-Fi.
2. On the Kindle, start receiving in CindrO3.
3. In Firefox, open an AO3 work and press **🐦 Send to AvesO3**. The fic appears in the AO3 Library.

In Firefox, `http://crosspoint.local` will need to be an HTTPS-Only exception (on Android, turn
HTTPS-Only off).

## If something goes wrong

- **CindrO3 stopped (code ...) on the screen:** it closed on its own. Please report it (see the
  last item) with the log; the Kindle's home screen comes back by itself a few seconds later.
- **The screen seems stuck:** first touch the screen (after waking, that brings up the wake
  screen). If nothing responds, hold the power button about 15 seconds until the Kindle restarts.
  Nothing the app does is permanent.
- **CindrO3 doesn't appear in the Kindle's library after installing:** wait a minute, or type
  `;kpm launch cindro3` in the search bar. If you installed over USB, check that
  `kmc/kpm/packages/cindro3` has the files in it.
- **A book won't open:** CindrO3 says why, and notes it in `cindro3/ao3/failures.log`. Books with
  Amazon's DRM (bought from the Kindle store) can't be read by CindrO3; read them in the Kindle's own
  reader.
- **Forgot the PIN:** see **PIN Lock** above.
- **Reporting a problem:** open an issue on GitHub, and attach `kmc/kpm/packages/cindro3/cindro3.log`
  from the Kindle if you can, with your Kindle model and firmware version. The log never names your
  books or fics, and never holds your serial number.

## Remove CindrO3

Type `;kpm uninstall cindro3` in the search bar (if you installed over USB, delete the folder
`kmc/kpm/packages/cindro3` and `documents/CindrO3.sh` instead). Your settings and AO3 Library stay
in the `cindro3` folder on the Kindle; delete that folder too to remove every trace.

Building CindrO3 yourself is in [`kindle/README.md`](kindle/README.md).
