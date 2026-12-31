#!/usr/bin/env python3
"""
patch-pef-main.py <file.pef> <exportedSymbolName>

It writes a temp file and renames it, so a failed write can never leave a truncated PEF behind.

Set a PEF fragment's `main` symbol to point at an already-EXPORTED symbol (e.g. DoDriverIO), by rewriting the loader
info header's mainSection/mainOffset. A Mac OS native driver fragment must have BOTH `DoDriverIO` exported AND the
fragment `main` pointing at it (Apple's shipping NVIDIA ndrv: 2 exports = DoDriverIO + TheDriverDescription, and main
offset == DoDriverIO's offset). The linker's -e drops the symbol from the export table, so the build exports it
normally and this script points main at the export's (section, offset).

PEF layout authority: PEFBinaryFormat.h. All fields big-endian.
"""
import os
import struct
import sys

MAGIC = b"Joy!peff"


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: patch-pef-main.py <file.pef> <symbol>")
    path, want = sys.argv[1], sys.argv[2]
    blob = bytearray(open(path, "rb").read())
    base = blob.find(MAGIC)
    if base < 0:
        sys.exit("patch-pef-main: no PEF 'Joy!peff' magic found")

    sec_count = struct.unpack_from(">H", blob, base + 32)[0]
    sec_hdr = base + 40
    loader_off = None
    for n in range(sec_count):
        (_no, _da, _tl, _ul, _clen, coff, kind, _s, _a, _r) = struct.unpack_from(">iIIIIIBBBB", blob, sec_hdr + n * 28)
        if kind == 4:                      # loader section
            loader_off = coff
    if loader_off is None:
        sys.exit("patch-pef-main: no loader section")

    ldr = base + loader_off
    (_main_sec, _main_off, _is, _io, _ts, _to, _imp_lib, _imp_sym, _rel_sec, _rel_off,
     strs_off, hash_off, hash_pow, exp_count) = struct.unpack_from(">iIiIiIIIIIIIII", blob, ldr)

    strs_base = ldr + strs_off
    keys_base = ldr + hash_off + (1 << hash_pow) * 4
    syms_base = keys_base + exp_count * 4
    keylen = [struct.unpack_from(">I", blob, keys_base + n * 4)[0] >> 16 for n in range(exp_count)]

    found = None
    for n in range(exp_count):
        class_and_name, value, sec_idx = struct.unpack_from(">IIh", blob, syms_base + n * 10)
        noff = class_and_name & 0x00FFFFFF
        name = blob[strs_base + noff: strs_base + noff + keylen[n]].decode("mac_roman", "replace")
        if name == want:
            found = (sec_idx, value)
            break
    if found is None:
        sys.exit("patch-pef-main: exported symbol '%s' not found" % want)

    sec_idx, value = found
    struct.pack_into(">i", blob, ldr + 0, sec_idx)   # mainSection
    struct.pack_into(">I", blob, ldr + 4, value)     # mainOffset
    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(blob)
    os.replace(tmp, path)
    print("patch-pef-main: main -> %s (sec %d, off 0x%x)" % (want, sec_idx, value))


main()
