# Kindle hardware reference (touch Paperwhites and base Kindles)

What every touch Paperwhite and touch base Kindle is, what CindrO3 needs from it, and what stops
CindrO3 running on it. Compiled 2026-12-20 (status as of 0.32.9) without test units: **the creator only
has a Paperwhite 2024, so that is the only model CindrO3 has been tested on.** "Should run" below means
research, build checks and the simulator say so, not that anyone has seen it. Sources are tagged:

- **[FBInk]** `kindle/third_party/FBInk/fbink_device_id.c` (NiLuJe's device table, Nov 2026)
- **[Ref]** another open-source reader app's Kindle code, which runs on every Kindle below (Dec 2026).
  Used as a reference only: none of its code is in CindrO3
- **[Wiki]** en.wikipedia.org "Amazon Kindle" spec table; **[MR]** MobileRead wiki "Kindle Firmware" /
  "Kindle Serial Numbers" (snapshots from 2023–24); **[KM]** kindlemodding.org
- **[?]** from memory or a single forum post: unverified, check a device log before relying on it

## The devices

| Model (year) | FBInk name · codename · platform | Screen | Chip / core | Firmware ABI | Light | CindrO3 |
|---|---|---|---|---|---|---|
| Kindle Touch (2011) | Touch · Whitney · Yoshi | 600×800 @167 | i.MX508, Cortex-A8 [?] | stuck on 5.3.x [?] → `kindle5` soft-float | none | Out of scope (needs a third build; KPM unlikely there) |
| Paperwhite 1 (2012) | PaperWhite · Celeste · Yoshime | 758×1024 @212 | i.MX508, Cortex-A8 [?] | stuck on 5.6.x [?] → `kindle5` | white; 0 is not off [Ref] | Out of scope, as above |
| Paperwhite 2 (2013) | PaperWhite 2 · Pinot · Wario | 758×1024 @212 | i.MX6 SoloLite, A9 [Wiki] | 5.12.2.2 [MR] → `kindlepw2` | white; 0 is not off | Can't start: wrong ABI |
| Kindle 7th gen (2014) | Basic · Bourbon · Wario | 600×800 @167 | i.MX6 SoloLite, A9 (iFixit teardown) | 5.12.2.2 [MR] → `kindlepw2` | **none** | Can't start: wrong ABI |
| Voyage (2014; not a Paperwhite, same family) | Voyage · Icewine · Wario | 1072×1448 @300 | i.MX6 SoloLite, A9 (iFixit) | `kindlepw2` | white, light sensor | Can't start: wrong ABI |
| Paperwhite 3 (2015) | PaperWhite 3 · Muscat · Wario | 1072×1448 @300 | i.MX6 family, A9 [?] | 5.16.2.1.1 [MR] → `kindlepw2` | white; 0 is not off | Can't start: wrong ABI |
| Kindle 8th gen (2016) | Basic 2 · Eanab · Heisenberg | 600×800 @167 | i.MX6 family, A9 [?] | 5.16.2.1.1 [MR] → `kindlepw2` | **none** | Can't start: wrong ABI |
| Paperwhite 4 (2018) | PaperWhite 4 · Moonshine · Rex | 1072×1448 @300 | **Cortex-A9, VFPv3** [Ref] | 5.16.3+ → `kindlehf`; if kept older, `kindlepw2` | white | Should run: 0.32.0 likely crashed (A7 build), **fixed in 0.32.1**; no Warmth slider since 0.32.2. Untested |
| Kindle 10th gen (2019) | Basic 3 · Jaeger · Rex | 600×800 @167 | A9 (Rex, as PW4) | as PW4 | white | Should run: 0.32.0 likely crashed, and touches never lifted, **both fixed in 0.32.1**; no Warmth slider since 0.32.2. Untested |
| Paperwhite 5 (2021), Signature | PaperWhite 5 · Malbec · Bellatrix (MediaTek) | 1236×1648 @300 | MediaTek MT8110 [Wiki; PW5 U-Boot says "MT8110 BELLATRIX"] | 5.16.3+ → `kindlehf`; if kept older, `kindlepw2` | white + warm; Signature adds a light sensor | **Reported on 5.16.7: flash, then white screen** (see below) |
| Kindle 11th gen (2022) | Basic 4 · Cava · Bellatrix | 1072×1448 @300 | MediaTek MT8113 [Wiki] | as PW5 | white | Should run on `kindlehf`; no Warmth slider since 0.32.2. Untested |
| Kindle (2024) | Basic 5 · Rossini · Bellatrix | 1072×1448 @300 | MediaTek | `kindlehf` | white | Should run; no Warmth slider since 0.32.2. Untested |
| Paperwhite 6 (2024), Signature | PaperWhite 6 · Sangria · Bellatrix4 | 1264×1680 shown, framebuffer 1272×1696 @300 | MediaTek | `kindlehf` (5.17+) | white + warm; Signature adds a light sensor | **Works** (the test device; last tried with 0.32.9) |

**Other families** (not researched in the same depth): the **Oasis 3** (2019), **Scribe** (2022, 2024,
2025), **Colorsoft** (2024, 2026) and **Scribe Colorsoft** (2025) run hard-float firmware, so CindrO3
should run there too; untested. Their screens, all 300 dpi: Oasis 3 1264×1680, Scribe 1 and 2 1860×2480,
Scribe 3 and Scribe Colorsoft 1980×2640 [?], Colorsoft as the Paperwhite 6 [?] (the last two are from
spec sheets and the family they belong to: check a device log). The **Oasis 1** (2016) and **Oasis 2** (2017) can't start it: Amazon's
last firmware for them is 5.16.2.1.1 ([Amazon's update page](https://www.amazon.com/gp/help/customer/display.html?nodeId=GKMQC26VQQMM8XSW)
for the Oasis 2, [MR] for both).

FBInk recognises every model above (and Oasis, Scribe and Colorsoft), so its refresh and
framebuffer handling cover them all. When its table gives no dpi (the 600×800 base Kindles), FBInk
falls back to 167 dpi, which is right for those.

Serial prefixes (first characters of the serial, **not** to be logged in full: the serial is
private) are in [MR] "Kindle Serial Numbers"; FBInk decodes them from `/proc/usid` internally.

## Firmware and ABI: the dividing line

- **5.16.3** (mid-2023) was the first **hard-float** (`kindlehf`) firmware. Everything below it is
  soft-float (`kindlepw2` for PW2 and newer, `kindle5` for Kindle Touch and PW1).
- Amazon shipped 5.16.3 and later **only to 10th-gen and newer** Kindles (PW4, Kindle 2019 and
  newer). PW3, the 2016 Kindle, Oasis 1 and 2 and everything older are stuck on soft-float firmware for good.
- A 10th- or 11th-gen Kindle (PW4, Kindle 2019, **PW5**, Kindle 2022) is still soft-float if its
  owner kept it on old firmware to jailbreak: LanguageBreak works only on 5.16.2.1.1 or lower, and
  many of these devices were jailbroken that way. [KM]'s WinterBreak2 page also says "below 5.16.4,
  try the original WinterBreak".
- A `kindlehf` binary on soft-float firmware does not start at all: its loader
  (`/lib/ld-linux-armhf.so.3`) doesn't exist, so the shell gives exit code 127.
- KPM's platform names [KM]: `kindle` (older than K5), `kindle5`, `kindlepw2` ("PW2 and newer"),
  `kindlehf`. A package lists the ones it supports in `supported_platforms`.
- glibc ceilings [Ref]: `kindlepw2` 2.12, `kindlehf` 2.20. CindrO3 targets 2.17 on hf.
  Zig 0.17.1 builds and links C++ for `arm-linux-gnueabi.2.12 -mcpu=cortex_a9`, so a `kindlepw2`
  build is possible with the current toolchain (checked on a test program, not on a device).

## The Paperwhite 5 report (open)

A PW5 on **firmware 5.16.7** (hard-float, so the `kindlehf` binary should start) showed a flash,
then a white screen and nothing else. Ruled out so far:

- **ABI:** 5.16.7 is above 5.16.3.
- **The divide instructions:** the PW5's MediaTek cores have hardware divide.
- **The screen size:** sanitizer runs at 1236×1648 were clean.
- **Raw framebuffer writes:** mapping the same memory at offset 0 and drawing there works on it [Ref].
- **The power state:** it starts `Awake`.

What tells the cases apart:

- **Did the flash end black?** CindrO3 paints black with a full refresh just before its first
  frame. Black means the app got that far and then stalled or drew where the panel doesn't show it.
  White means it never got there, so the flash was the Kindle reacting to `launch.sh`
  (pillow off, awesome stopped).
- **Did the Kindle's own screen come back by itself?** Yes means the app exited and `restore()`
  ran: `cindro3.log` has the exit code. No (needing a restart) means the app was still running.
- **`kmc/kpm/packages/cindro3/cindro3.log`:** it shows how far start-up got (fonts, settings and
  the touch device are logged today).

Issue 4 below (a log line per start-up step, plus FBInk's view of the device, since 0.32.1) exists to
answer this kind of report from the log alone. The first reporter may not be reachable, so a log from
any PW5 on the current version would do.

## What each model needs, going by [Ref] (reviewed 2026-12-20)

| What [Ref] does | Why | CindrO3 |
|---|---|---|
| Builds `kindlehf` for the Cortex-A9 (`-mtune=cortex-a9 -mfpu=neon`) | PW4 is an A9: VFPv3, no VFPv4 | Same since 0.32.1 (`-mcpu=cortex_a9`), with a build check |
| Builds `kindlepw2` (A9, softfp, glibc 2.12) and `kindle` (A8) separately | Pre-5.16.3 firmware | Not yet (roadmap: soft-float build) |
| Finds input devices with FBInk's `fbink_input_scan` (touchscreen, buttons, frame taps) | Device paths vary (PW5, Kindle 2022: "input device path is variable") | Own scan (multi-touch preferred over single-point); FBInk's classifier is an option if a Kindle needs it |
| Kindle 2019: "snow protocol" (no tracking id -1 on lift; lift by `BTN_TOUCH 0`; switches back at run time if a unit sends -1) | Its touch panel | `TouchDecoder` handles all of it (0.32.1) |
| Kindle Touch: scales touches from 0..4095 to 600×800 | Its IR panel | Out of scope |
| Listens to powerd `goingToScreenSaver`, `outOfScreenSaver`, `exitingScreenSaver`, `charging`, `notCharging`, `wakeupFromSuspend`, `readyToSuspend` with `lipc-wait-event -m -s 0` | Sleep/wake | The same listener; also `goingToPasswdDlg` (seen on the PW6 with a passcode) |
| Removes `/var/local/system/userpasswdenabled` while running, puts it back on exit | A passcode holds back `outOfScreenSaver` until it's entered | Not done: CindrO3 treats `goingToPasswdDlg` as the wake instead (a privacy choice too: the Kindle's passcode stays on) |
| Special Offers Kindles (`com.lab126.blanket` `load` lists `ad_screensaver`): resumes awesome during sleep, pauses it again on wake; on exit fakes a tap to wake the Kindle's UI | The Kindle must draw its ad screen | Not yet (roadmap): check waking on such a Kindle |
| Stops the `statusbar` upstart job if `/etc/upstart/statusbar.conf` exists | 5.17+ status bar draws over apps even with pillow off (PW6 5.17.1/5.19.4, PW4 5.18.1) | Same since 0.32.1 |
| Stops services to free RAM (`stored webreader kfxreader kfxview todo tmd rcm archive scanner otav3 otaupd`) | Memory | Not done (CindrO3 needs less; reconsider for 256 MB Kindles) |
| Light: powerd `flIntensity` 0–24, `currentAmberLevel` 0–24; on PW1, PW2, Voyage, PW3 level 0 isn't off, so it writes the sysfs brightness file to turn it off | `canTurnFrontlightOff = no` there | Uses the same powerd properties; "0 isn't off" not handled yet (roadmap) |
| Light sensor (`hasLightSensor`): Voyage, Oasis 2/3, PW5 Signature, Scribe, Colorsoft | Hardware | CindrO3 detects it by powerd `alsLux` (`Frontlight::hasLightSensor`) |
| MTK "fast mode" on (`MXCFB_SET_UPDATE_FLAGS_MTK`) on PW5 | Stops the driver turning fast refreshes into REAGL | Not done (cosmetic) |
| After waking from hibernation (1 h+), refreshes the bottom tenth of the screen ("waking up" banner, 1235×125 on a PW5) | The Kindle's banner lingers | CindrO3's wake screen redraws the whole screen anyway |
| Avoids `awk` in its launcher | `awk` segfaulted on a Kindle 2024 at 5.20.2 | `launch.sh` uses no `awk` |
| Dumps `/dev/fb0` before starting and writes it back on exit | Leaves a sensible screen behind | Not done: CindrO3 asks for the home screen at once instead |

## Problems found

Items 1–4 and 6 are fixed in 0.32.1, item 5 in 0.32.2 (except "level 0 isn't off" on PW1–PW3 and
Voyage, which only matters for a soft-float build); 7 and 8 are on the roadmap.

### 1. The `kindlehf` build targets the wrong CPU (PW4, Kindle 2019)

`build.sh` compiles with `-mcpu=cortex_a7`. The PW4 runs on
a Cortex-A9, which has VFPv3 and not VFPv4 [Ref]. The 0.32.0 binary contains **101 `sdiv` and 54
`udiv`** instructions (counted with `llvm-objdump`). The Cortex-A9 has no hardware divide, so it gets
SIGILL ("Illegal instruction") the first time one runs. This affects the Rex Kindles (PW4,
Kindle 2019), not the MediaTek ones.

**Fix:** `-mcpu=cortex_a9` for both FBInk and the app. Have `build.sh` check that `out/cindro3`
contains no `sdiv`/`udiv`/`vfma`.

### 2. "Snow protocol" touch: the Kindle 2019 never reports a finger lifting

The Kindle 2019 sends no `ABS_MT_TRACKING_ID -1` when a finger lifts, only `BTN_TOUCH 0` [Ref]. It also sends
no `ABS_MT_SLOT`, and some newer hardware revisions behave normally. `KindleInput::readTouch` ignores
`BTN_TOUCH` on multi-touch panels, so on this Kindle the first touch never ends: no tap would ever
register.

**Fix (safe everywhere):** on `BTN_TOUCH 0`, mark every slot inactive (it means "no fingers" on all
panels). Pull the event parser out of `kindle_input.cpp` into a pure class, and unit-test it with
both event shapes.

### 3. No feedback when the app can't start

If `bin/cindro3` can't run (wrong ABI, a crash, no touchscreen), `launch.sh` has already disabled
pillow and stopped awesome; then it restores them. The user sees a flash and nothing else, and the
reason is only in `cindro3.log`.

**Fix:** in `launch.sh`, before touching the Kindle's UI, check for `/lib/ld-linux-armhf.so.3`. If it
is missing, use the soft-float binary (once there is one), or say on screen with `eips` that
CindrO3 needs firmware 5.16.3 or newer. Log the firmware version (`/etc/prettyversion.txt`) and the
exit code. If the app exits non-zero, `eips` a one-line "CindrO3 couldn't start; see cindro3.log".

### 4. The log can't say which device or where start-up stopped

**Fix:** at start, log FBInk's device name, id, platform, `is_mtk`, screen W×H@dpi, bpp, stride,
rotation, inverted-grayscale flag and touch quirks, plus `MemTotal` and the firmware version (never
the serial). Log a line before each slow start-up step (fonts, settings, touch, power listeners,
first frame), so a hang shows where it stopped.

### 5. The light and radio tiles assume a PW6

The pane always shows warmth (only PW5, PW6, Oasis 3, Scribe and Colorsoft have warm light) and a
light slider (the 2014 and 2016 Kindles have no light). It always shows Bluetooth too (PW1–PW3 and
the 2014/2016 Kindles have none). On PW1–PW3 and Voyage, light level 0 is not off [Ref].

**Fixed in 0.32.2:** `src/hardware.h` maps FBInk's model name to light / warm light / Bluetooth (an
unknown model keeps every control); the pane hides what the Kindle lacks, and the light and radios
skip lipc writes for missing parts. On hard-float firmware this matters for warmth: PW4 and Kindle
2019/2022/2024 have no warm light (nor does Oasis 2, which is soft-float only). Oasis 1's Bluetooth is [?].

### 6. Firmware 5.17+ status bar

The status bar runs as a job of its own, so disabling pillow doesn't stop it drawing over apps (seen
on a PW6 at 5.17.1.0.4 and 5.19.4.0.1, and a PW4 at 5.18.1 [Ref]). `launch.sh` should stop the
`statusbar` upstart job when `/etc/upstart/statusbar.conf` exists, and start it again in `restore()`.

### 7. Memory on the oldest supported models

The PW1 and PW2 have 256 MB of RAM [?]. The book engine's large profile and its 96 MB retry arena
(`engineRead`) could fail there. If a `kindlepw2` build ships, size the arenas from `MemTotal`.

### 8. Smaller things

- MediaTek "fast mode" can be turned on for the PW5 [Ref], so the driver doesn't quietly turn fast refreshes
  into slower REAGL ones (`_MTK_ToggleFastMode`): cosmetic.
- 600×800 @167 dpi rendered without errors, but its screens were cramped and some text was cut off:
  **fixed in 0.32.7** (see "Checked in the simulator").

## Checked in the simulator (no device)

**Every screen, every size (0.32.7).** `kindle/tests/check_models.py` walks through the whole app by pressing
its buttons, at the seven sizes the supported Kindles have: 600×800@167, 1072×1448, 1236×1648, 1264×1680,
1272×1696, 1860×2480 and 1980×2640. It does so with the smallest, default and largest interface text, in
landscape in the reader, and with the widest font there is to pick. It fails on text that's cut off, off the
screen or over other text, on touch targets that are too small or cross each other, and on a home menu
that isn't centred. It runs in every `./build.sh test`. It can't show what a real panel does: refreshes,
ghosting, touch, or rows hidden under a frame (known only for the Paperwhite 6: 16 rows).

**Start-up and memory (0.32.0).** The host build at 1236×1648@300 (PW5), 1264×1680, 1072×1448, 758×1024@212, 600×800@167 and
1860×2480 starts and draws the home screen. A copy built with AddressSanitizer and UBSan ran ten
test scripts (pane, reader, ao3, contents, power, pictures, picture_full, statusbar, end_of_book,
bookmarks) at 1236×1648 and 600×800 with **no memory or undefined-behaviour errors**. So the PW5's
width (not a multiple of 8, unlike every other model) is not the problem.

## Testing without devices

- Run the walks above under sanitizers too (the sizes themselves are part of `build.sh test` since 0.32.7).
- Fail the device build if the binary contains A9-illegal instructions (`llvm-objdump`).
- Optional: a Linux VM (Docker/colima) with `qemu-arm -cpu cortex-a9` and Debian armhf/armel
  sysroots can run the ARM binaries in `--host` mode. That catches illegal instructions and loader
  problems for both ABIs (not installed on the dev Mac today).
- Ask testers for `kmc/kpm/packages/cindro3/cindro3.log` and the firmware version (Settings >
  Device Options > Device Info). Once issue 4 is fixed, the log alone identifies the device.
