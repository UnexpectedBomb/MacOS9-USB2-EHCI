# Building File Exchange Fix

All paths on this page start in this folder, `file-exchange-fix`. It has everything that the extension is built from, and the build uses
nothing from the rest of the repository.

## What you need

- A Mac running macOS, with [Retro68](https://github.com/autc04/Retro68) built for **both** targets, PowerPC and 68K. The script expects the
  source in `~/Retro68` and the build in `~/Retro68-build`, the PowerPC compiler in `toolchain/` and the 68K one in `toolchain-m68k/`.
  Retro68 puts both into `toolchain/`, so link the second name to it, once: `ln -s toolchain ~/Retro68-build/toolchain-m68k`. The
  release was built with GCC 12.2.0 from Retro68's commit 83b9c8d2c5. Retro68 of December 2026 has GCC 16.1, which I have not tried.
- With Homebrew's Boost 1.90 that commit stops at once, because Boost has no separate `system` library any more. Take the word
  `system` out of the line `find_package(Boost COMPONENTS ...)` in the `CMakeLists.txt` of Retro68's `ConvertObj`, `PEFTools`,
  `ResourceFiles` and `Rez`.
- Apple's Universal Interfaces 3.4, put into Retro68 before it is built (Retro68's README says how). The interfaces that come with
  Retro68 lack some of the headers used here, such as `NameRegistry.h` and `DriverServices.h`.
- CMake 3.13 or later, and Python 3.

## Build

```bash
src/build.sh
```

The result is `src/build/File Exchange Fix.bin`, a MacBinary file to copy to the Mac and expand with StuffIt Expander. The script stops at the
first failure, and when the finished file's version, description or icon is not what it should be. Its last line has a checksum. It is the same
one that the extension writes into its log at each startup, so you can tell which build a Mac is running.

## Reproducing the release

| release file | bytes | md5 | checksum in the log |
|---|---|---|---|
| `FileExchangeFix_1.0.bin` | 24,704 | `455b818b56863cfe9cd2f5d36b8efe58` | AFBA71BC |

Your build has another md5, because of the date and time in the MacBinary header. Everything else is the same with the same Retro68.

## Source

| file | what it is |
|---|---|
| `usb2-ehci/resident/pc_allocate.h` | the repair itself. Its first comment says how it works, and why it is made this way |
| `usb2-ehci/src/ehci_pc_allocate.h` | how one extension tells another that the repair is in place |
| `src/fxfix_init.c` | the 68K part that Mac OS 9 runs at startup: it begins the log and starts the PowerPC part |
| `src/fxfix_resident.c` | the PowerPC part, which stays in memory: it puts the repair in, and keeps the log |
| `src/fxfix_log.h`, `fxfix_ver.h` | the log, for both parts; the name and the version |
| `src/fxfix.r`, `fxfix_icon.r` | the resources, and the Finder icon (made by a script of mine that is not here) |
| `src/build.sh`, `CMakeLists.txt`, `fxfix_resident.exp` | the build |
| `test/stick.py` | prepares and checks a flash drive for a test on a real Mac; see [TESTING.md](TESTING.md) |
| `scripts/` | the build's helpers and checks |

## Reading the comments

- **"Our USB 2.0 driver" and "our USB 2.0 extensions"** are the [USB 2.0 driver](../README.md) of this repository, in versions that are not
  released yet. The repair was written for them first, which is why two files here are in a folder called `usb2-ehci`. **rom33b** is one of
  these versions. The released ones don't mount PC disks.
- **[measured]** means seen in a log, in memory or on a disk, **[read]** seen in code, and **[emulator]** seen on an emulated Mac (QEMU).
- **Allocate, SetEOF, MountVol** and other words like these are calls of Mac OS 9's File Manager.
- The files in `scripts/` come from my other Mac OS 9 projects, and their comments speak of those, too.
