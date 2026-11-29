#!/bin/sh
# Started by `;kpm launch cindro3` (KPM runs this from the package folder).
#
# The Kindle's own interface has to step aside while CindrO3 owns the screen, and come back
# afterwards. This follows KOReader's launcher (platform/kindle/koreader.sh) for firmware 5.16+:
#   - disable "pillow" (the status bar and Kindle dialogs) and pause "awesome" (the window manager)
#   - pause "volumd", so plugging in USB doesn't pull the storage away from under us
# Everything is undone on exit, even if the app crashes (the trap below). On the way out the Kindle's
# home screen is started as early as possible — it's the slow, visible part — and each step's time
# (seconds since boot) goes into the log, so slow closing can be tracked down.

cd "$(dirname "$0")" || exit 1
LOG="$(pwd)/cindro3.log"

uptime_s() { cut -d' ' -f1 /proc/uptime; }

restore() {
    echo "restore: start $(uptime_s)" >>"$LOG"
    killall -CONT awesome 2>/dev/null
    lipc-set-prop com.lab126.pillow disableEnablePillow enable 2>/dev/null
    lipc-set-prop com.lab126.appmgrd start app://com.lab126.booklet.home 2>/dev/null
    echo "restore: home requested $(uptime_s)" >>"$LOG"
    killall -CONT volumd 2>/dev/null
    # A book deleted in CindrO3 can linger in the Kindle's own library until it rescans: the app
    # leaves this flag, and the Kindle's document scanner is asked to look again, once, now that its
    # home screen is back (the same scan it does after USB; it runs in the background).
    if [ -e /mnt/us/cindro3/rescan-library ]; then
        rm -f /mnt/us/cindro3/rescan-library
        lipc-set-prop com.lab126.scanner doFullScan 1 2>>"$LOG" &&
            echo "restore: asked the Kindle to rescan its library $(uptime_s)" >>"$LOG"
    fi
    echo "restore: done $(uptime_s)" >>"$LOG"
}

echo "CindrO3 starting $(date)" >"$LOG"
lipc-set-prop com.lab126.pillow disableEnablePillow disable 2>>"$LOG"
killall -STOP awesome 2>>"$LOG"
killall -STOP volumd 2>>"$LOG"
trap restore EXIT INT TERM HUP

./bin/cindro3 "$@" >>"$LOG" 2>&1
echo "CindrO3 exited with code $? at $(uptime_s) ($(date))" >>"$LOG"
