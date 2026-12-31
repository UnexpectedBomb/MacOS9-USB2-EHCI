# File Exchange Fix

**A Mac OS 9 extension that repairs a fault in Apple's File Exchange.** Without the repair, Mac OS 9 can damage files on a PC-format
(FAT32) flash drive or memory card as soon as you plug it in. You don't have to open or copy anything, and no message appears. File
Exchange is the control panel that shows PC disks on the Mac OS 9 desktop.

> **Status: 1.0, the first release.** It works on real hardware, on one 15-inch PowerBook G4 1.5 GHz (PowerBook5,4) running Mac OS
> 9.2.2. I would appreciate reports of it on other Macs as well.

## Who needs it

**You need it** if you plug FAT32 disks into a Mac with Mac OS 9.2.1 or 9.2.2. The fault is in Mac OS 9 itself, so it makes no difference
whether the Mac has the [USB 2.0 driver](../README.md) from this repository. (I found the fault while working on that driver.)

**You don't need it** if all your disks are in Mac OS format.

The current versions of the USB 2.0 driver don't mount FAT32 disks at all, so these disks are safe in the ports that it runs. They are at risk
in the ports that Apple's own drivers run, for example the built-in USB 1.1 ports of a Power Mac that has a USB 2.0 card.

## Affected disks

A FAT32 disk is affected when about this much of it is in use, or more:

| Size of the drive or card | Affected from |
|---|---|
| 1 to 8 GB | 256 MB in use |
| 16 GB | 512 MB in use |
| 32 GB | 1 GB in use |
| larger than 32 GB | 2 GB in use |

So it doesn't have to be nearly full. These are the numbers for a drive that was erased by macOS or Windows. If it still has the format it
was sold with, the number can be higher, up to 4 GB.

The damage is usually done the first time the disk is in a Mac with Mac OS 9. Later it can still happen when a program reserves space for
a file on it.

**Not affected:** disks in Mac OS format, floppy disks, PC disks in the older FAT16 format, and exFAT disks, which Mac OS 9 can't read at
all. (Many drives and cards larger than 32 GB are sold with exFAT.)

## Compatibility

| Mac | Mac OS | Compatibility |
|---|---|---|
| PowerBook G4 15-inch 1.5 GHz (PowerBook5,4) | 9.2.2 | **Tested,** works |
| all other Macs | 9.2.1 and 9.2.2 | **Expected** |
| all Macs | earlier than 9.2.1 | Not known: I haven't looked at the File Exchange of these versions |

**Tested** means that I ran it on that Mac. **Expected** means I haven't gotten any confirmed reports of it working there, but the fault
is in File Exchange 3.0.5, which 9.2.1 and 9.2.2 have on every Mac, and the extension uses none of the Mac's hardware.

I tested with flash drives in the PowerBook's own USB ports. File Exchange treats memory cards and FireWire and SCSI disks the same way, so
it should work for those too.

## Install

1. Download `FileExchangeFix_1.0.bin` from [its release page](https://github.com/UnexpectedBomb/MacOS9-USB2-EHCI/releases/tag/file-exchange-fix-1.0), and
   expand it with StuffIt Expander.
2. Drop **File Exchange Fix** into the **Extensions** folder in the System Folder, and restart.

Install it on every Mac with Mac OS 9.2.1 or 9.2.2 that you plug such disks into. To remove it, drag it out of the Extensions folder and
restart.

## If a disk has been in a Mac with Mac OS 9 before

The extension prevents the damage. It can't bring back a file that is damaged already, and such a file looks the same in the Finder as
before. To check a disk:

1. **First copy everything on it to another disk.** The check in step 2 can also repair the disk, and that can cut off a damaged file. Keep
   your older backups as well: if a file is damaged, it is damaged in the new copy, too.
2. Check the disk with First Aid in Disk Utility, on a Mac with Mac OS X or macOS. If it says that something is "cross-linked", Mac OS 9 has
   most likely written into one of your files. Often it names only "Desktop DB" and "Desktop DF", and not the file that is damaged.
3. If so, compare your files with a backup from before the disk was in the Mac with Mac OS 9, and replace what is damaged. Then erase the
   disk before you use it again.

If the check finds nothing, that is a good sign, but no proof. After an earlier repair the disk looks fine, and the file is still damaged.

## Good to know

- It has no window and no settings. It changes neither File Exchange nor any other file of Apple's: the repair is made in memory each time
  the Mac starts up.
- It writes `File Exchange Fix Log` in the System Folder: a few lines at each startup, when the first PC disk comes, and when the last one
  is gone. The line "the repair is in place" means that it works. A line with "!!" says what went wrong. The log starts over when it has
  passed 100 KB.
- Some programs reserve space for a file before they write it. On a PC disk the extension tells them that this is done, but sets no space
  aside. If the disk gets full, the program finds out while it writes.
- It is made to do nothing in Mac OS X's Classic, where Mac OS X takes care of the disks.

## If something goes wrong

- **The Mac does not finish starting up:** hold Shift during startup, which turns all extensions off, and take the extension out.
- **Anything else:** open an [issue](https://github.com/UnexpectedBomb/MacOS9-USB2-EHCI/issues) with your Mac's model, the size of the disk, and the `File Exchange Fix Log`.

## What was tested

| Where | What | Result |
|---|---|---|
| the PowerBook5,4 | two flash drives of 62 GB with 2.5 GB of files on each, plugged in without the extension | both damaged: on each, one file was overwritten in the middle, and the disk's structure was broken |
| the PowerBook5,4 | the same two drives, erased, filled again and plugged in with the extension | every file on both intact, and the structure as well |
| emulated Power Macs (QEMU), Mac OS 9.2.1 | disks with 3, 6 and 100 GB of files; small FAT32, FAT16 and FAT12 disks; copies made in the Finder; Erase Disk; a restart with the disk plugged in | every file intact |

The tests on the PowerBook were made with the last test version, 1.0d1. The part that makes the repair is the same in 1.0. New since then
are the version number, the description, and the check for Classic.

If you would like to test your own Mac, [TESTING.md](TESTING.md) says how. It takes a flash drive that you can erase, and a second Mac.

## How it works

The first time Mac OS 9 sees a disk, it makes two invisible files on it, "Desktop DB" and "Desktop DF". It asks File Exchange to reserve
some space for them (the File Manager's Allocate call), and that is where the fault is.

FAT32 divides a disk into clusters and counts them with numbers of up to 28 bits. File Exchange handles these numbers correctly everywhere
except in its answer to this one call: there it keeps only the lower 16 bits of the number of a file's first cluster. A new file gets the
free space nearest to the front of the disk. While there is enough of it among the first 65,536 clusters, no harm is done. When all of them
are in use, the file gets a cluster further back. Its number, cut to 16 bits, then points to a cluster near the front of the disk, in the
middle of another file, and Mac OS 9 writes there.

The extension answers this one call in File Exchange's place. Reserving space is only a precaution: when a file is written, File Exchange
finds the space for it anyway, and that part of it works correctly. So the extension checks that the file may be written and that the disk
has enough room, answers that the space is reserved, and leaves it at that. Every other call goes to File Exchange as before. The details are
in the first comment of [pc_allocate.h](usb2-ehci/resident/pc_allocate.h).

## Building

See [BUILD.md](BUILD.md). The release file is built from this source.

## Credits and license

Developed by UnexpectedBomb, with engineering assistance from Claude (Anthropic).

Released under the **MIT License**, like the rest of this repository; see [LICENSE](../LICENSE). [Retro68](https://github.com/autc04/Retro68)
is the compiler and toolchain. The Finder icon is Mac OS 9's own picture for an extension, a puzzle piece by Apple, with a PC disk and a check
mark drawn into it.

Mac OS, PowerBook and FireWire are trademarks of Apple Inc. This is an independent, unofficial project, not affiliated with or endorsed by Apple.
