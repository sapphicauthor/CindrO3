#!/bin/sh
# Run by KPM when the package is removed (or before an upgrade, with the argument "upgrade").
# KPM deletes the package files itself; we only remove the library shortcut.
if [ "$1" != "upgrade" ]; then
    rm -f /mnt/us/documents/CindrO3.sh
fi
