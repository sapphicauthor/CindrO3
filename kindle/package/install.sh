#!/bin/sh
# Run by KPM after the package is unpacked: put the CindrO3 shortcut in the Kindle library.
cd "$(dirname "$0")" || exit 1
chmod +x launch.sh bin/cindro3 2>/dev/null
cp -f CindrO3.sh /mnt/us/documents/CindrO3.sh
