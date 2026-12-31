#!/usr/bin/env python3
# The same script as in my ATI R3xx extensions (MacOS9-Radeon-R3xx). A fix belongs in both copies.
"""check-icon.py -- refuse a built extension whose custom icon is not the committed one.

    check-icon.py <file.bin> <icon.r>

A custom icon needs both halves (scripts/custom-icon-to-r.py explains why): the family at -16455 in the resource fork,
and the hasCustomIcon Finder flag. This checks, in the MacBinary <file.bin>:
  * hasCustomIcon (0x0400; MacBinary byte 73 holds the flags' high byte) is set, and the MacBinary II CRC-16 over
    bytes 0..123 verifies (StuffIt Expander checks it);
  * the resource fork holds, at -16455, exactly the resources <icon.r> defines, byte for byte, and no other;
  * where <icon.r> holds an 'icns' and classic icons both, each classic icon equals the icns element of its type.
Exit status 0 only if all of it holds.
"""
import re
import struct
import sys

kCustomIconResource = -16455
CLASSIC = ('ICN#', 'icl4', 'icl8', 'ics#', 'ics4', 'ics8')


def crc16(data):
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def icon_r(path):
    """{type: bytes} for every data 'TYPE' (-16455) block of a generated icon .r"""
    text = open(path, encoding='utf-8').read()
    out = {}
    for m in re.finditer(r"data '(.{4})' \((-?\d+)\) \{(.*?)\};", text, re.S):
        typ, rid, body = m.group(1), int(m.group(2)), m.group(3)
        if rid != kCustomIconResource:
            raise SystemExit('ERROR: %s defines %r at %d, not at -16455' % (path, typ, rid))
        hexes = ''.join(re.findall(r'\$"([0-9A-Fa-f ]*)"', body)).replace(' ', '')
        out[typ] = bytes.fromhex(hexes)
    if 'ICN#' not in out:
        raise SystemExit('ERROR: %s has no ICN#' % path)
    return out


def resources(rf):
    dOff, mOff, dLen, mLen = struct.unpack('>IIII', rf[0:16])
    m = rf[mOff:mOff + mLen]
    tlOff = struct.unpack('>H', m[24:26])[0]
    ntypes = struct.unpack('>h', m[tlOff:tlOff + 2])[0] + 1
    for i in range(ntypes):
        e = tlOff + 2 + i * 8
        typ = m[e:e + 4].decode('mac-roman')
        count = struct.unpack('>h', m[e + 4:e + 6])[0] + 1
        rlOff = struct.unpack('>H', m[e + 6:e + 8])[0]
        for k in range(count):
            r = tlOff + rlOff + k * 12
            rid = struct.unpack('>h', m[r:r + 2])[0]
            dofs = struct.unpack('>I', b'\0' + m[r + 5:r + 8])[0]
            blen = struct.unpack('>I', rf[dOff + dofs:dOff + dofs + 4])[0]
            yield typ, rid, rf[dOff + dofs + 4:dOff + dofs + 4 + blen]


def icns_elements(icns):
    out, p = {}, 8
    while p + 8 <= len(icns):
        t = icns[p:p + 4].decode('mac-roman')
        n = struct.unpack('>I', icns[p + 4:p + 8])[0]
        if n < 8:
            break
        out[t] = icns[p + 8:p + n]
        p += n
    return out


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip().splitlines()[2].strip())
        return 2
    path, rpath = sys.argv[1], sys.argv[2]
    want = icon_r(rpath)
    h = open(path, 'rb').read()
    bad = []
    if len(h) < 128:
        raise SystemExit('ERROR: %s is too short to be MacBinary' % path)
    name = h[2:2 + h[1]].decode('mac-roman')
    if not h[73] & 0x04:
        bad.append('hasCustomIcon (0x0400) is not set (Finder flags high byte 0x%02X)' % h[73])
    if struct.unpack('>H', h[124:126])[0] != crc16(h[0:124]):
        bad.append('the MacBinary II CRC does not verify')
    dlen, rlen = struct.unpack('>II', h[83:91])
    roff = 128 + ((dlen + 127) // 128) * 128
    rf = h[roff:roff + rlen]
    if len(rf) != rlen or rlen < 16:
        bad.append('no resource fork of the length the header gives (%d)' % rlen)
        have = {}
    else:
        have = {t: b for t, rid, b in resources(rf) if rid == kCustomIconResource}
    for t, b in want.items():
        if t not in have:
            bad.append("%r -16455 is missing" % t)
        elif have[t] != b:
            bad.append("%r -16455 differs from %s" % (t, rpath.split('/')[-1]))
    for t in have:
        if t not in want:
            bad.append("%r -16455 is in the file but not in %s" % (t, rpath.split('/')[-1]))
    if 'icns' in want:
        el = icns_elements(want['icns'])
        for t in CLASSIC:
            if t in want and t in el and el[t] != want[t]:
                bad.append("the classic %r differs from the icns element of that type" % t)
    if bad:
        for b in bad:
            print('check-icon: %s: %s' % (name, b))
        print('check-icon: FAIL (%d problem(s))' % len(bad))
        return 1
    print('check-icon: %s: hasCustomIcon set, CRC verifies, the icon family %s at -16455 matches %s'
          % (name, ', '.join(t for t in ('ICN#', 'icl4', 'icl8', 'icns', 'ics#', 'ics4', 'ics8') if t in want),
             rpath.split('/')[-1]))
    return 0


if __name__ == '__main__':
    sys.exit(main())
