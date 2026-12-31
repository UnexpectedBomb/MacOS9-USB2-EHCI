#!/bin/bash
# build.sh  --  File Exchange Fix, packed as MacBinary: build/File Exchange Fix.bin, and every check that needs no Mac.
#
#   1. fxfix_resident.pef   the PowerPC half (cmake; MakePEF, then main -> DoDriverIO). The repair itself is usb2-ehci/resident/pc_allocate.h
#   2. fxfix_init.flt       the 68K half
#   3. Rez, and the Finder flag for the custom icon
#   4. the checks: exports that Mac OS can find, the icon, the number alone in Get Info, a description, no name of a person or a folder of this
#      computer in it
set -eu
here="$(cd "$(dirname "$0")" && pwd)"; tools="$here/../scripts"; bd="$here/build"
rb="$HOME/Retro68-build"; export PATH="$rb/toolchain/bin:$PATH"
lib="$(dirname "$(find "$HOME/Retro68" "$rb" -name Retro68.r 2>/dev/null | head -1)")"
get() { sed -n "s/^#define $1  *\"\([^\"]*\)\".*/\1/p" "$here/fxfix_ver.h"; }
name="$(get FX_NAME)"; number="$(get FX_VERSION)"; out="$bd/not checked yet.bin"      # it gets its own name when every check is passed
[ -n "$name" ] && [ -n "$number" ] || { echo "no name or number in fxfix_ver.h" >&2; exit 1; }

rm -rf "$bd"; mkdir -p "$bd"
cmake -S "$here" -B "$bd/ppc" -DCMAKE_TOOLCHAIN_FILE="$rb/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake" > "$bd/log.txt" 2>&1 \
  && cmake --build "$bd/ppc" --target fxfix_pef >> "$bd/log.txt" 2>&1 || { tail -30 "$bd/log.txt" >&2; exit 1; }
"$rb/toolchain-m68k/bin/m68k-apple-macos-gcc" -Wall -Wextra -Wno-multichar -Werror=type-limits -O2 -ffunction-sections -fdata-sections \
  -Wl,--mac-flat -Wl,-gc-sections "$here/fxfix_init.c" -o "$bd/fxfix_init.flt" >> "$bd/log.txt" 2>&1 || { tail -30 "$bd/log.txt" >&2; exit 1; }
if grep -E "warning:|error:" "$bd/log.txt" >&2; then echo "not without a warning" >&2; exit 1; fi

cp "$bd/ppc/fxfix_resident.pef" "$here/fxfix.r" "$here/fxfix_ver.h" "$here/fxfix_icon.r" "$bd/"
( cd "$bd" && Rez -I. -I"$lib" -I"$rb/toolchain-m68k/m68k-apple-macos/RIncludes" fxfix.r -o raw.bin -t INIT -c FXfx )
python3 -I "$tools/set-custom-icon.py" "$bd/raw.bin" "$out" --name "$name"
rm "$bd/raw.bin"

python3 -I "$tools/check-pef-exports.py" "$bd/fxfix_resident.pef"
python3 -I "$tools/check-icon.py" "$out" "$here/fxfix_icon.r"
python3 -I "$tools/check-vers.py" "$out" "$number"
python3 -I "$tools/check-desc.py" "$out"
# (the name with slashes around it, as in a path: many a name, such as "ed", is also a part of ordinary words)
if LC_ALL=C grep -a -i -F -e "$HOME/" -e "/$(id -un)/" "$out" > /dev/null; then echo "a name or a folder of this computer is in it" >&2; exit 1; fi
sum="$(python3 -I -c 'import sys, zlib; print("%08X" % zlib.adler32(open(sys.argv[1], "rb").read()))' "$bd/fxfix_resident.pef")"
mv "$out" "$bd/$name.bin"; out="$bd/$name.bin"
echo "$out: $number, $(stat -f %z "$out") bytes, md5 $(md5 -q "$out"); its log says: checksum $sum"
