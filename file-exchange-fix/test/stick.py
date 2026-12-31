#!/usr/bin/env python3
"""stick.py fill VOLUME | gaps VOLUME | check VOLUME  --  a real USB stick for a run on a real Mac, prepared and looked at on this Mac (macOS).

  VOLUME  where it is mounted: /Volumes/PCTEST1

fill    puts a folder "MOVIES" on a stick that has just been erased as MS-DOS (FAT): so many files that its first 65,536 clusters, and a quarter
        more, are in use. From there on, File Exchange's fault shows as soon as a Mac with Mac OS 9 sees the stick. Every block of 512 bytes says
        which file it belongs to and which block of it it is. REFUSES a volume that is not FAT32, or that has any file of somebody's on it.
        ⚠ Nothing is deleted on the way: a hole among the first clusters is where Mac OS 9 puts its own files first, without any harm. (In the
        emulator nine holes of one cluster did not save a stick, but one gap of 110 clusters did.) For the same reason macOS is told not to index the
        stick, and not to log what changes on it.
gaps    the last thing before the stick is put away: a folder "GAPS" with small files of one cluster each. A real stick (not an image) gets macOS's
        search index as soon as it has been erased, some 110 clusters at its very beginning, before `fill` can say no to that. When macOS deletes
        them, they are just such holes. macOS puts new files into the lowest clusters that are free, also after a new mount [seen in the file table
        of an image, macOS 26.6], so these files close them. Before it, put the stick away and mount it again: then the index is off.
check   reads every one of those blocks again, and says which are not what they were, what else is on the stick now, and what macOS says about
        its structure. Writes nothing to the stick.

What was put on a stick is kept beside this script's caller, in ./sticks-filled/NAME.json, not only on the stick itself.
The fault: usb2-ehci/resident/pc_allocate.h.
"""
import json
import os
import plistlib
import struct
import subprocess
import sys
import time

SIZE = 32 << 20                                         # of one file
GAPS = 256                                              # small ones. macOS adds a "._" file to each, so they fill twice as many clusters
KEEP = 'sticks-filled'
MACOS = ('.Spotlight-V100', '.fseventsd', '.Trashes', '.TemporaryItems', '.DS_Store', '.metadata_never_index')       # macOS's own, and its "._" files
OS9 = ('Desktop DB', 'Desktop DF', 'FINDER.DAT', 'RESOURCE.FRK', 'TheVolumeSettingsFolder', 'Trash', 'TheFindByContentFolder', 'Temporary Items',
       'Desktop Folder', 'Desktop Folder DB', 'OpenFolderListDF', 'AppleShare PDS')


def blocks(n, at, size):
    """The contents of file n from byte `at` on."""
    return b''.join(struct.pack('>4sII', b'FXFX', n, b) * 42 + b'........' for b in range(at // 512, (at + size) // 512))


def info(volume):
    r = subprocess.run(['diskutil', 'info', '-plist', volume], capture_output=True)
    d = plistlib.loads(r.stdout) if r.returncode == 0 else {}
    if os.path.realpath(d.get('MountPoint') or '/') != os.path.realpath(volume) or os.path.realpath(volume) == '/':
        sys.exit('%s is not a mounted volume' % volume)
    return d


def fill(volume):
    d, v = info(volume), os.statvfs(volume)
    kind = d.get('FilesystemName') or d.get('FilesystemUserVisibleName') or d.get('Content') or '?'
    if '32' not in kind:
        sys.exit('REFUSED: the format of %s is "%s", not FAT32' % (volume, kind))
    others = [f for f in os.listdir(volume) if f not in MACOS and not f.startswith('._')]
    if 'Desktop DB' in others:
        sys.exit('REFUSED: a Mac with Mac OS 9 has already seen it ("Desktop DB" is on it), so it would show nothing any more: erase it whole first')
    if others:
        sys.exit('REFUSED: there is something on it: ' + ', '.join(sorted(others)[:8]))
    cluster = v.f_frsize
    files = -(-(65536 * 5 // 4) * cluster // SIZE)
    if files * SIZE > v.f_bavail * v.f_frsize * 9 // 10:
        sys.exit('REFUSED: too small: %d MB are needed, %d MB are free' % (files * SIZE >> 20, v.f_bavail * v.f_frsize >> 20))
    name, t = os.path.basename(os.path.realpath(volume)), time.time()
    print('%s: %s, clusters of %d KB: %d files of %d MB' % (name, kind, cluster >> 10, files, SIZE >> 20), flush=True)
    open(volume + '/.metadata_never_index', 'w').close()
    os.makedirs(volume + '/.fseventsd', exist_ok=True)
    open(volume + '/.fseventsd/no_log', 'w').close()
    os.mkdir(volume + '/MOVIES')
    for n in range(1, files + 1):
        with open('%s/MOVIES/MOVIE%03d' % (volume, n), 'wb', buffering=0) as f:
            for at in range(0, SIZE, 1 << 20):
                f.write(blocks(n, at, 1 << 20))
            os.fsync(f.fileno())
    os.makedirs(KEEP, exist_ok=True)
    with open('%s/%s.json' % (KEEP, name), 'w') as f:
        json.dump({'files': files, 'size': SIZE, 'cluster': cluster, 'uuid': d.get('VolumeUUID'), 'when': time.strftime('%Y-%m-%d %H:%M')}, f)
    print('filled in %d s. Now: put it away (diskutil eject %s)' % (time.time() - t, volume))


def gaps(volume):
    name = os.path.basename(os.path.realpath(volume)); info(volume)
    with open('%s/%s.json' % (KEEP, name)) as f:
        was = json.load(f)
    before = os.statvfs(volume)
    os.mkdir(volume + '/GAPS')
    for n in range(1, GAPS + 1):
        with open('%s/GAPS/GAP%03d' % (volume, n), 'wb', buffering=0) as f:
            f.write(blocks(1000 + n, 0, was['cluster'])); os.fsync(f.fileno())
    was['gaps'] = GAPS
    with open('%s/%s.new' % (KEEP, name), 'w') as f:
        json.dump(was, f)
    os.replace('%s/%s.new' % (KEEP, name), '%s/%s.json' % (KEEP, name))
    print('%s: %d small files, %d clusters. Now: put it away, and into no other Mac before the one that is to be tested' % (
        name, GAPS, before.f_bfree - os.statvfs(volume).f_bfree))


def check(volume):
    d, name = info(volume), os.path.basename(os.path.realpath(volume))
    with open('%s/%s.json' % (KEEP, name)) as f:
        was = json.load(f)
    if was['uuid'] != d.get('VolumeUUID'):
        print('NOTE: this is not the volume that was filled: %s, then %s' % (d.get('VolumeUUID'), was['uuid']))
    bad = 0
    for n in range(1, was['files'] + 1):
        p, said = '%s/MOVIES/MOVIE%03d' % (volume, n), []
        try:
            if os.path.getsize(p) != was['size']:
                said.append('it is %d bytes long, not %d' % (os.path.getsize(p), was['size']))
            with open(p, 'rb', buffering=0) as f:
                for at in range(0, was['size'], 1 << 20):
                    a, b = f.read(1 << 20), blocks(n, at, 1 << 20)
                    if a != b:
                        i = next((i for i in range(0, 1 << 20, 512) if a[i:i + 512] != b[i:i + 512]), 0)
                        k = sum(a[i:i + 512] != b[i:i + 512] for i in range(0, 1 << 20, 512))
                        said.append('%d blocks in the MB from %d on are something else, first at byte %d: %s' % (k, at >> 20, at + i, a[i:i + 24].hex(' ')))
        except OSError as e:
            said.append('cannot be read to its end: %s' % e.strerror)
        if said:
            bad += 1
            print('  !! MOVIE%03d: %s%s' % (n, '; '.join(said[:3]), '; and %d more' % (len(said) - 3) if len(said) > 3 else ''))
    lost = []
    for n in range(1, was.get('gaps', 0) + 1):
        try:
            with open('%s/GAPS/GAP%03d' % (volume, n), 'rb') as f:
                if f.read() != blocks(1000 + n, 0, was['cluster']):
                    lost.append('GAP%03d' % n)
        except OSError as e:
            lost.append('GAP%03d (%s)' % (n, e.strerror))
    more = [f for f in sorted(os.listdir(volume)) if f not in MACOS + ('MOVIES', 'GAPS') and not f.startswith('._')]
    print('%s: %d of %d files are %s' % (name, was['files'] - bad, was['files'], 'what they were' if not bad else 'what they were. THE OTHERS ARE DAMAGED'))
    if 'gaps' in was:
        print('  of the %d small ones: %s' % (was['gaps'], '!! damaged: ' + ', '.join(lost[:6]) if lost else 'all'))
    bad += len(lost)
    print('  Mac OS 9 has seen it: %s; also on it: %s' % ('yes' if 'Desktop DB' in more else 'NO: this shows nothing',
                                                          ', '.join(f for f in more if f not in OS9) or 'nothing'))
    r = subprocess.run(['diskutil', 'verifyVolume', volume], capture_output=True, text=True)
    said = [x.strip() for x in (r.stdout + r.stderr).splitlines() if x.strip()]
    print('  its structure, as macOS sees it (%d):\n    %s' % (r.returncode, '\n    '.join(said[:14])))
    return bad


if __name__ == '__main__':
    if len(sys.argv) != 3 or sys.argv[1] not in ('fill', 'gaps', 'check'):
        sys.exit(__doc__)
    sys.exit(1 if {'fill': fill, 'gaps': gaps, 'check': check}[sys.argv[1]](sys.argv[2].rstrip('/')) else 0)
