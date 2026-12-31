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

# A message on the Kindle's screen with its own eips tool (on every Kindle), for when CindrO3 itself
# can't show one. Cleared first, so it's readable whatever was on screen. Lines stay under 40
# characters, so they fit eips's grid on a 600-pixel-wide Kindle too.
say() {
    eips -c >/dev/null 2>&1
    row=3
    for line in "$@"; do
        eips 2 "$row" "$line" >/dev/null 2>&1
        row=$((row + 2))
    done
}

restore() {
    echo "restore: start $(uptime_s)" >>"$LOG"
    killall -CONT awesome 2>/dev/null
    [ "$STATUSBAR_STOPPED" = yes ] && start statusbar >/dev/null 2>&1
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
# Which software this is (the device itself is logged by the app; never the serial number).
echo "firmware: $(head -n 1 /etc/prettyversion.txt 2>/dev/null); kernel $(uname -r)" >>"$LOG"

# CindrO3 is built for hard-float Kindle software (firmware 5.16.3 and newer). Older firmware has no
# hard-float loader and couldn't start it at all: say so, before touching the Kindle's interface.
if [ ! -e /lib/ld-linux-armhf.so.3 ]; then
    echo "this firmware is soft-float (no /lib/ld-linux-armhf.so.3): CindrO3 needs 5.16.3 or newer" >>"$LOG"
    say "CindrO3 needs firmware 5.16.3 or newer." "This Kindle's software is older." "Nothing was changed."
    exit 0
fi

lipc-set-prop com.lab126.pillow disableEnablePillow disable 2>>"$LOG"
killall -STOP awesome 2>>"$LOG"
killall -STOP volumd 2>>"$LOG"
# Firmware 5.17 and newer draws its status bar from a job of its own, which disabling pillow doesn't
# stop (as KOReader's launcher found): pause it too, and start it again in restore().
STATUSBAR_STOPPED=no
if [ -f /etc/upstart/statusbar.conf ]; then
    stop statusbar >/dev/null 2>&1 && STATUSBAR_STOPPED=yes
    echo "statusbar job stopped: $STATUSBAR_STOPPED" >>"$LOG"
fi
# restore() runs once, when this script ends. A signal (shutdown, KPM stopping us) ends it straight
# away, without the "CindrO3 stopped" message below, which would cover the restored home screen.
trap restore EXIT
trap 'exit 1' INT TERM HUP

./bin/cindro3 "$@" >>"$LOG" 2>&1
CODE=$?
echo "CindrO3 exited with code $CODE at $(uptime_s) ($(date))" >>"$LOG"
# Anything but a normal close (0) means it stopped on its own: say so on screen for a few seconds
# (otherwise all anyone sees is a flash), pointing at the log. 132 = illegal instruction (built for
# another processor), 139 = crash, 1 = it said why in the log.
if [ "$CODE" -ne 0 ]; then
    say "CindrO3 stopped (code $CODE)." "Please send its log, cindro3.log, from" "the folder kmc/kpm/packages/cindro3/"
    sleep 5
fi
