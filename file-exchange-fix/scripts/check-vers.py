#!/usr/bin/env python3
"""check-vers.py FILE NUMBER [--product NAME] -- what Mac OS 9's windows say about FILE's version, and whether it is the number alone.
check-vers.py --show FILE ...                 -- only show it, for any number of files; judges nothing.

The rule here: a file's version is its number and nothing more, in Get Info, in Extensions Manager and in Apple System Profiler.

Which window reads which field (seen in Mac OS 9.2.1 in QEMU):
  Get Info               "Version:"                'vers' 1, the long string
                         the line under the name   'vers' 2, the long string
  Extensions Manager     Version                   'vers' 1, the short string
                         Package                   'vers' 2, the long string (a dash without one)
  Apple System Profiler  Version in the list       'vers' 1, the four numeric bytes
                         Version in the lower part 'vers' 1, the short string
                         Package info              'vers' 2, the long string

So 'vers' 1 must say NUMBER in all three of its forms, and there must be no 'vers' 2. With --product 'vers' 2 must be there and say
"<NAME> <NUMBER>": the product line that Sleep Assistant has, and still no description.
What else a build has to say about itself (a tag, a date, what it is for) belongs in the first line of its log.

FILE is a MacBinary file, or a file on this Mac with a resource fork. Exit status: 0 good, 1 not, 2 cannot tell. Read-only.
"""
import os
import re
import struct
import sys

STAGES = {0x20: "d", 0x40: "a", 0x60: "b", 0x80: "f"}


class CannotTell(Exception):
    pass


def resource_fork(path):
    raw = open(path, "rb").read()
    if len(raw) >= 128 and raw[0] == 0 and raw[74] == 0 and raw[82] == 0 and 1 <= raw[1] <= 63:
        dlen, rlen = struct.unpack(">II", raw[83:91])
        start = 128 + (dlen + 127) // 128 * 128
        if rlen and start + rlen <= len(raw):
            return raw[start:start + rlen]
    fork = path + "/..namedfork/rsrc"
    if os.path.exists(fork) and os.path.getsize(fork):
        return open(fork, "rb").read()
    raise CannotTell("neither a MacBinary file nor a file with a resource fork")


def versions(fork):
    """{id: (the four numeric bytes, the short string, the long string)} of every 'vers' resource"""
    try:
        doff, moff, _dlen, mlen = struct.unpack(">IIII", fork[:16])
        m = fork[moff:moff + mlen]
        tl = struct.unpack(">H", m[24:26])[0]
        found = {}
        for i in range(struct.unpack(">h", m[tl:tl + 2])[0] + 1):
            rtype, n, ro = struct.unpack(">4shH", m[tl + 2 + 8 * i:tl + 10 + 8 * i])
            for j in range(n + 1 if rtype == b"vers" else 0):
                rid, _name, where = struct.unpack(">hhI", m[tl + ro + 12 * j:tl + ro + 12 * j + 8])
                at = doff + (where & 0xFFFFFF)
                v = fork[at + 4:at + 4 + struct.unpack(">I", fork[at:at + 4])[0]]
                short = v[7:7 + v[6]]
                rest = v[7 + v[6]:]
                if len(short) != v[6] or len(rest) < 1 + rest[0]:
                    raise CannotTell("'vers' %d is cut off" % rid)
                found[rid] = (bytes(v[:4]), short.decode("mac_roman"), rest[1:1 + rest[0]].decode("mac_roman"))
        return found
    except (struct.error, IndexError) as e:
        raise CannotTell("its resource fork cannot be read (%s)" % e)


def numeric(number):
    """the four bytes of a number: 1.2 is 01 20 80 00, 1.0d7 is 01 00 20 07, 1.0.1f89 is 01 01 80 59"""
    m = re.fullmatch(r"(\d{1,2})\.(\d)(?:\.(\d))?(?:([dabf])(\d{1,3}))?", number)
    if not m or int(m.group(5) or 0) > 255:
        raise CannotTell("%r is not a version number like 1.0, 1.0.1, 1.0b5 or 1.0.1f89" % number)
    stage = {letter: code for code, letter in STAGES.items()}[m.group(4) or "f"]
    return bytes([int(m.group(1), 16), int(m.group(2)) << 4 | int(m.group(3) or 0), stage, int(m.group(5) or 0)])


def in_words(b):
    """the numeric bytes as Apple System Profiler's list writes them"""
    s = "%x.%x" % (b[0], b[1] >> 4) + (".%x" % (b[1] & 15) if b[1] & 15 else "")
    return s if b[2] == 0x80 and not b[3] else s + STAGES.get(b[2], "?") + str(b[3])


def show(path, found):
    print("%s" % os.path.basename(path))
    if 1 not in found:
        print("  no 'vers' 1: no version in any of the three windows")
        return
    num, short, long_ = found[1]
    second = found[2][2] if 2 in found else None
    print("  Get Info               Version: %s" % long_)
    if second is not None:
        print("                         under the name: %s" % second)
    print("  Extensions Manager     Version: %s   Package: %s" % (short, "-" if second is None else second))
    print("  Apple System Profiler  list: %s   lower part: %s" % (in_words(num), short))


def judge(found, number, product):
    want = numeric(number)
    bad = []
    if 1 not in found:
        return ["there is no 'vers' 1"]
    if 2 in found and product is None:
        bad.append("there is a 'vers' 2 (%r): Get Info would show it under the name" % found[2][2])
    if 2 not in found and product is not None:
        bad.append("there is no 'vers' 2 with the product line")
    for rid, says in ((1, number), (2, "%s %s" % (product, number))):
        if rid not in found or (rid == 2 and product is None):
            continue
        num, short, long_ = found[rid]
        if num != want:
            bad.append("'vers' %d's numeric bytes are %s (%s), not %s (%s)" % (rid, num.hex(" "), in_words(num), want.hex(" "), number))
        if short != number:
            bad.append("'vers' %d's short string is %r, not %r" % (rid, short, number))
        if long_ != says:
            bad.append("'vers' %d's long string is %r, not %r" % (rid, long_, says))
    return bad


def main():
    args = sys.argv[1:]
    try:
        if args[:1] == ["--show"] and len(args) > 1:
            for path in args[1:]:
                try:
                    show(path, versions(resource_fork(path)))
                except (CannotTell, OSError) as e:
                    print("%s\n  %s" % (os.path.basename(path), e))
            return 0
        product = None
        if len(args) == 4 and args[2] == "--product":
            product = args[3]
        elif len(args) != 2:
            print(__doc__)
            return 2
        found = versions(resource_fork(args[0]))
        show(args[0], found)
        bad = judge(found, args[1], product)
    except (CannotTell, OSError) as e:
        print("check-vers: CANNOT TELL: %s: %s" % (args[0], e))
        return 2
    for b in bad:
        print("check-vers: FAIL: " + b)
    if not bad:
        print("check-vers: OK: every window shows %s and nothing else%s" % (args[1], " but the product line" if product else ""))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
