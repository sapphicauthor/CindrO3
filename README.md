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

## Install

You need a **jailbroken Kindle on firmware 5.16 or newer** with **KPM**, the package manager that
comes with the current jailbreak (see [KindleModding](https://kindlemodding.org)). The Kindle needs
Wi-Fi for this.

Type each line into the Kindle's **search bar** and press Enter:

```text
;kpm add-repo https://raw.githubusercontent.com/sapphicauthor/CindrO3/main/kpm/manifest.v2.json
;kpm update
;kpm install cindro3
```

Then tap **CindrO3** in your Kindle library (it can take a moment to appear), or type
`;kpm launch cindro3`. To update later: `;kpm update`, then `;kpm upgrade`.

No Wi-Fi? See [installing over USB](HOWTO.md#install-or-update-cindro3).

## More

- **[How to use CindrO3](HOWTO.md):** everything, step by step. It's also the User Manual inside
  the app.
- **[Roadmap](ROADMAP.md):** what's coming next, including Send to AvesO3, and which Kindles it's
  built for.
- **[Changelog](CHANGELOG.md):** what changed and when.
- **[Building it yourself](kindle/README.md):** sources, build and tests.

## Credits

CindrO3 is built on [AvesO3](https://github.com/SiliconAves/AvesO3) by SiliconAves, CrossPoint, the
FreeInk SDK and [FBInk](https://github.com/NiLuJe/FBInk) by NiLuJe. Its interface font is
[Pixelify Sans](https://github.com/eifetx/Pixelify-Sans). It isn't made or endorsed by Amazon, the
Archive of Our Own or the AvesO3 authors.

CindrO3 is free software under the [GPL-3.0](LICENSE) (because it includes FBInk). The parts it
builds on are MIT-licensed, and the fonts are under their own open licences (in
`kindle/src/fonts/`).
