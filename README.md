# CindrO3

**An AO3 reader for jailbroken Kindles, in whimsical pixel art.**

CindrO3 runs on the Kindle as its own app. It sorts the fan fiction you've downloaded from AO3 into a
library you can filter by fandom, relationship, tag and status, and it keeps what you read private.
It's a fork of [AvesO3](https://github.com/SiliconAves/AvesO3).

<p align="center">
  <img src="docs/screenshots/home.png" width="250" alt="The home screen: book covers and the menu">
  <img src="docs/screenshots/library.png" width="250" alt="The AO3 Library: fics with their ratings, tags and summaries">
  <img src="docs/screenshots/lock.png" width="250" alt="The PIN lock screen">
</p>
<p align="center"><sub>Every book and fic in these screenshots is made up.</sub></p>

## What it does

- **AO3 Library:** every fic on your Kindle, read from the books themselves. You see its rating,
  warnings, fandom, tags and summary, and can filter, sort and mark it Reading, Finished or For Later.
- **Dashboard:** your reading queue, new chapters, works in progress and recent books.
- **A good reader:** EPUB and TXT, pinch to resize, bookmarks, footnotes and text settings.
- **Private:** a PIN lock, a blank sleep screen, and deleting a book erases every trace of it.
  Nothing ever leaves your Kindle.
- **The Kindle's own controls:** pull down from the top for brightness, warmth, Wi-Fi and Night Mode.

## Which Kindles

CindrO3 needs a jailbroken Kindle on **firmware 5.16.3 or newer**. **Its creator only has a Kindle
Paperwhite (2024), so that's the only model it has been tested on.** Support for the others comes
from research into how each one works, automated checks and a simulator, not from trying them.

| Kindle | Does it work? |
| --- | --- |
| Paperwhite (2024) | **Yes:** tested on a real one |
| Paperwhite (2018), Kindle (2019) | Should work now: 0.32.1 fixed problems that would have stopped it. Untested |
| Kindle (2022), Kindle (2024) | Should work. Untested |
| Oasis (2019), Scribe, Colorsoft | Should work (Colorsoft in black and white). Untested |
| Paperwhite (2021) | **Not sure:** one owner got a white screen on 0.32.0, and the cause isn't known yet |
| Paperwhite (2015) and older, Kindle (2016) and older, Voyage, Oasis (2016 and 2017) | No: their firmware stops before 5.16.3 |

**Have a Paperwhite (2021)?** Your log would help the most, whether CindrO3 works on it or not. If you
try any of the untested ones, please [open an issue](https://github.com/sapphicauthor/CindrO3/issues)
and say how it went, good or bad. [What to include](HOWTO.md#if-something-goes-wrong) is in the
how-to, and the details for each model are in [`docs/DEVICES.md`](docs/DEVICES.md).

## What's new in 0.32

- **More Kindles:** the app no longer uses processor instructions the Paperwhite (2018) and Kindle
  (2019) don't have, and it understands the Kindle (2019)'s touchscreen.
- **Only the controls your Kindle has:** the pull-down pane leaves out Warmth on Kindles without a
  warm light.
- **Firmware 5.17 and newer:** the Kindle's status bar is paused so it can't draw over CindrO3.
- **Updated fics keep their place:** download a fic again with new chapters, and your place and
  bookmarks carry over.
- **It says what went wrong:** a message on the screen if CindrO3 stops or the firmware is too old,
  and a more useful log (still without your books' names or your serial number).
- **The AO3 Library scrolls:** one long list that fills the whole screen, instead of pages with a gap
  at the bottom. A swipe moves four fics; at the end it loops back to the start.
- **An Explicit button** in the library's menu shows only fics rated Explicit, until you tap it again.
- **Fractal covers:** half the books without a cover now get a fractal instead.
- **PIN pad:** the corner key now says **Back**, which fits on it (it was a cut-off "Cancel").
- **Your last five books on Home:** opening another pushes the oldest off. Pinned books
  stay, and count towards the five.
- **Every screen fits every Kindle:** the whole app was checked, in the simulator, at the size of each Kindle
  it's for, from the smallest text to the largest, and what was cut off is fixed.
- **Home's menu** sits in the middle of the space under the covers.
- **Covers keep their own shape on Home:** each card is as wide as its cover, tall, square or wide, and none are
  cropped.
- **Cut-off text ends in "...":** long titles, tags and summaries show that there's more, instead of
  just stopping.

Everything else is in the [changelog](CHANGELOG.md).

## Install

You need a **jailbroken Kindle on firmware 5.16.3 or newer** with **KPM**, the package manager that
comes with the current jailbreak (see [KindleModding](https://kindlemodding.org)). The Kindle needs
Wi-Fi for this.

Type each line into the Kindle's **search bar** and press Enter:

```text
;kpm add-repo https://raw.githubusercontent.com/sapphicauthor/CindrO3/main/kpm/manifest.v2.json
;kpm update
;kpm install cindro3
```

Then tap **CindrO3** in your Kindle library (it can take a moment to appear), or type
`;kpm launch cindro3`.

No Wi-Fi? See [installing over USB](HOWTO.md#install-or-update-cindro3).

## Update

Close CindrO3 (**Return to Kindle** on its home screen), then type these into the Kindle's search bar:

```text
;kpm update
;kpm install cindro3
```

- `;kpm update` looks for new versions.
- `;kpm install cindro3` installs the newest CindrO3 over the one you have.
- To update **everything** you've installed with KPM at once, use `;kpm upgrade` as the second line
  instead.

Your settings, PIN, library, bookmarks and reading places are kept. Installed over USB?
[Update the same way](HOWTO.md#install-or-update-cindro3), with the newer file.

## More

- **[How to use CindrO3](HOWTO.md):** everything, step by step. It's also the User Manual inside
  the app.
- **[Roadmap](ROADMAP.md):** what's coming next, including Send to AvesO3.
- **[Changelog](CHANGELOG.md):** what changed and when.
- **[Building it yourself](kindle/README.md):** sources, build and tests.

## Credits

CindrO3 is built on [AvesO3](https://github.com/SiliconAves/AvesO3) by SiliconAves, CrossPoint, the
FreeInk SDK and [FBInk](https://github.com/NiLuJe/FBInk) by NiLuJe. Its interface font is
[Pixelify Sans](https://github.com/eifetx/Pixelify-Sans). How it treats each Kindle model
is written up in [`docs/DEVICES.md`](docs/DEVICES.md). It isn't made or endorsed by Amazon, the
Archive of Our Own or the AvesO3 authors.

CindrO3 is free software under the [GPL-3.0](LICENSE) (because it includes FBInk). The parts it
builds on are MIT-licensed, and the fonts are under their own open licences (in
`kindle/src/fonts/`).
