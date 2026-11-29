#!/usr/bin/env python3
"""Writes a settings file with PIN Lock on and a known PIN (for the host tests), hashed exactly as
src/pin_lock.h's hashPin(): SHA-256 of "cindro3-pin\\n" + salt + "\\n" + pin, then 2000 rounds of
SHA-256(previous digest + salt).

    make_pin_settings.py OUT.cfg PIN [screen]
"""
import hashlib
import sys

out, pin = sys.argv[1], sys.argv[2]
screen = sys.argv[3] if len(sys.argv) > 3 else "home"
salt = "0123456789abcdef0123456789abcdef"
h = hashlib.sha256(("cindro3-pin\n" + salt + "\n" + pin).encode()).digest()
for _ in range(2000):
    h = hashlib.sha256(h + salt.encode()).digest()
with open(out, "w") as f:
    f.write("screen=%s\npin_lock=1\npin_salt=%s\npin_hash=%s\n" % (screen, salt, h.hex()))
