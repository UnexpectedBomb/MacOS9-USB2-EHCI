# Testing your own Mac

So far I have only tested one real Mac, a PowerBook5,4. These steps show whether another Mac has the fault, and whether the extension
cures it. They take about an hour, most of it waiting.

## What you need

- A USB flash drive that you can erase. **Everything on it will be lost,** and the first half of the test damages it on purpose.
- The Mac with Mac OS 9. If it has the USB 2.0 driver from this repository, use a port that Apple's own driver runs, for example a built-in
  USB 1.1 port. The USB 2.0 driver doesn't mount PC disks.
- A second Mac with macOS and Python 3.8 or later, for `stick.py` from the [test](test) folder. It fills the drive with files whose every
  block is known, and checks them all afterwards. (Apple's Command Line Tools for Xcode include Python 3.9.)

## Preparing the drive

1. Unplug all other external drives, so that you can't erase the wrong one.
2. In Disk Utility on the second Mac, choose View > Show All Devices, select the drive itself (not the volume below it), and erase it with
   the format **MS-DOS (FAT)**, the scheme **Master Boot Record**, and the name **PCTEST1**. (The USB driver of Mac OS 9 does not show a
   drive with the scheme GUID Partition Map.)
3. In Terminal, in the folder with `stick.py` (run all of its commands there: it keeps a note in that folder of what it has written):

   ```bash
   python3 stick.py fill /Volumes/PCTEST1
   ```

   This writes about a quarter more than the numbers in the table of the [README](README.md#affected-disks): 2.5 GB on a drive larger than
   32 GB.
4. Eject the drive, unplug it, and plug it in again. Then:

   ```bash
   python3 stick.py gaps /Volumes/PCTEST1
   ```

   This fills a gap at the front of the drive that macOS can leave there. With such a gap the fault may not show.
5. Eject the drive. Don't plug it into any other Mac with Mac OS 9 first: the damage is done only the first time.

## The test

1. On the Mac with Mac OS 9, take File Exchange Fix out of the Extensions folder if it is in there, and restart. **From here until step 5
   this Mac has no protection. Don't plug any other PC disk into it.**
2. Plug the drive in. When its icon is on the desktop, wait ten seconds, drag it to the Trash, and unplug it.
3. Plug it into the second Mac, and check it:

   ```bash
   python3 stick.py check /Volumes/PCTEST1
   ```

   On my PowerBook it said "79 of 80 files are what they were. THE OTHERS ARE DAMAGED". (My drives are larger than 32 GB. On smaller ones
   there are fewer files, down to 10 on a drive of up to 8 GB.)
4. Prepare the drive again, from the first step on.
5. Install File Exchange Fix on the Mac with Mac OS 9, and restart.
6. Repeat steps 2 and 3. Now it should say that all files are what they were: "80 of 80", or whatever their number is on your drive.

Please open an [issue](https://github.com/UnexpectedBomb/MacOS9-USB2-EHCI/issues) with the result, the Mac's model, and the `File Exchange Fix Log` from
the System Folder. A result without damage in step 3 is just as interesting.
