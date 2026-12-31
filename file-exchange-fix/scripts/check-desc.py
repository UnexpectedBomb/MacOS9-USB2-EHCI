#!/usr/bin/env python3
"""check-desc.py FILE ... -- what Extensions Manager says about FILE under "Show Item Information", and whether it is well made.

Extensions Manager reads the file's 'hfdr' -5696 for that box (GetResource('hfdr', -5696), its code in Mac OS 9.2.2): the resource
Balloon Help shows over the file in the Finder. Apple System Profiler shows the same text. Without one the box says "No additional
information is available for this item." The resource is laid out as ATI's own extensions have it: Help Manager version 2, no
options, one string. That string must
  - start with the file's own name and an empty line (two Returns);
  - have at most 255 characters (Rez cuts a longer one and says nothing), so one that fills all 255 is refused too;
  - hold printable characters and Returns only: Retro68's Rez makes \\n a line feed, so the .r must say \\r;
  - not say the file's own version number: 'vers' says that (scripts/check-vers.py).

FILE is a MacBinary file, or a file on this Mac with a resource fork. Exit status: 0 good, 1 not, 2 cannot tell. Read-only.
"""
import os
import re
import struct
import sys

HELP_ID = -5696         # kHMHelpID


class CannotTell(Exception):
    pass


def name_and_fork(path):
    raw = open(path, "rb").read()
    if len(raw) >= 128 and raw[0] == 0 and raw[74] == 0 and raw[82] == 0 and 1 <= raw[1] <= 63:
        dlen, rlen = struct.unpack(">II", raw[83:91])
        start = 128 + (dlen + 127) // 128 * 128
        if rlen and start + rlen <= len(raw):
            return raw[2:2 + raw[1]].decode("mac_roman"), raw[start:start + rlen]
    fork = path + "/..namedfork/rsrc"
    if os.path.exists(fork) and os.path.getsize(fork):
        return os.path.basename(path), open(fork, "rb").read()
    raise CannotTell("neither a MacBinary file nor a file with a resource fork")


def resources(fork, wanted):
    """{(type, id): data} of the resources whose type is in wanted"""
    try:
        doff, moff, _dlen, mlen = struct.unpack(">IIII", fork[:16])
        m = fork[moff:moff + mlen]
        tl = struct.unpack(">H", m[24:26])[0]
        found = {}
        for i in range(struct.unpack(">h", m[tl:tl + 2])[0] + 1):
            rtype, n, ro = struct.unpack(">4shH", m[tl + 2 + 8 * i:tl + 10 + 8 * i])
            for j in range(n + 1 if rtype in wanted else 0):
                rid, _name, where = struct.unpack(">hhI", m[tl + ro + 12 * j:tl + ro + 12 * j + 8])
                at = doff + (where & 0xFFFFFF)
                found[rtype, rid] = fork[at + 4:at + 4 + struct.unpack(">I", fork[at:at + 4])[0]]
        return found
    except (struct.error, IndexError) as e:
        raise CannotTell("its resource fork cannot be read (%s)" % e)


def judge(name, found):
    """(the text or None, what is wrong with it)"""
    ids = [rid for rtype, rid in found if rtype == b"hfdr"]
    if ids != [HELP_ID]:
        return None, ["its 'hfdr' resources are %s, not one with the ID %d" % (ids or "none", HELP_ID)]
    d = found[b"hfdr", HELP_ID]
    if len(d) < 17:
        return None, ["the 'hfdr' is %d bytes: no string in it" % len(d)]
    version, options, proc, variation, items, size, kind, n = struct.unpack(">HIHHHHHB", d[:17])
    raw = d[17:17 + n]
    text = raw.decode("mac_roman")
    bad = []
    if (version, options, proc, variation, items, kind) != (2, 0, 0, 0, 1, 1):
        bad.append("the 'hfdr' starts %s: not Help Manager version 2, no options, one string item" % d[:16].hex(" "))
    if len(raw) != n or size != 5 + n + (1 - n % 2) or len(d) != 12 + size:
        bad.append("the 'hfdr' lengths do not fit: %d bytes, an item of %d, a string of %d" % (len(d), size, n))
    if n == 255:
        bad.append("the string fills all 255 characters: Rez may have cut it")
    if not text.startswith(name + "\r\r") or len(text) < len(name) + 12:
        bad.append("the text does not start with the name %r, an empty line and a sentence" % name)
    odd = sorted({c for c in raw if (c < 32 and c != 13) or c == 127})
    if odd:
        bad.append("the text holds control characters %s (\\n in the .r is a line feed: write \\r)" % odd)
    if (b"vers", 1) in found:
        v = found[b"vers", 1]
        number = v[7:7 + v[6]].decode("mac_roman").lstrip("v")
        if number and re.search(r"(?<![\d.])" + re.escape(number) + r"(?![\d.]\d)", text):
            bad.append("the text says the version, %s: that is for 'vers'" % number)
    return text, bad


def main():
    paths = sys.argv[1:]
    if not paths or paths[0].startswith("-"):
        print(__doc__)
        return 2
    status = 0
    for path in paths:
        try:
            name, fork = name_and_fork(path)
            text, bad = judge(name, resources(fork, (b"hfdr", b"vers")))
        except (CannotTell, OSError) as e:
            print("check-desc: CANNOT TELL: %s: %s" % (path, e))
            status = max(status, 2)
            continue
        print("%s (%s characters)" % (os.path.basename(path), "no" if text is None else len(text)))
        for line in (text or "").split("\r"):
            print("  | " + line)
        for b in bad:
            print("check-desc: FAIL: " + b)
        if bad:
            status = max(status, 1)
        else:
            print("check-desc: OK: Extensions Manager has this to show for %s" % name)
    return status


if __name__ == "__main__":
    sys.exit(main())
