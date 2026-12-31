/*
 * fxfix_log.h -- the log of File Exchange Fix, for both of its halves (68K and PowerPC): some lines a start, some more for each PC disk.
 *
 * Every line opens the file, goes to its end, writes, closes and flushes. So the two halves share one file without knowing of each other, and
 * a Mac that is switched off keeps what was written. TASK LEVEL ONLY, and never inside a File Manager call: see fxfix_resident.c.
 * No printf: this needs a dozen lines and no library.
 */
#ifndef FXFIX_LOG_H
#define FXFIX_LOG_H

#include <Files.h>
#include <Folders.h>
#include <Script.h>
#include <Errors.h>
#include "fxfix_ver.h"

#define kLogStartsOver  100000L         /* bytes: at a start, a longer log begins anew */
#define kLogFull       1000000L         /* and within one start it never gets longer than this */

static Boolean log_open(short *ref, short *volume)
{
    FSSpec file; long folder; OSErr e = FindFolder(kOnSystemDisk, kSystemFolderType, kDontCreateFolder, volume, &folder);

    if (e != noErr) return false;
    e = FSMakeFSSpec(*volume, folder, "\p" FX_LOG_NAME, &file);
    if (e == fnfErr) e = FSpCreate(&file, 'ttxt', 'TEXT', smSystemScript);
    return (e == noErr || e == dupFNErr) && FSpOpenDF(&file, fsRdWrPerm, ref) == noErr;
}

static void log_line(const char *s)
{
    short ref, volume; long end = 0, n = 0, one = 1;

    if (!log_open(&ref, &volume)) return;
    while (s[n]) n++;
    if (GetEOF(ref, &end) == noErr && end + n < kLogFull && SetFPos(ref, fsFromStart, end) == noErr && FSWrite(ref, &n, s) == noErr)
        (void)FSWrite(ref, &one, "\r");
    (void)FSClose(ref);
    (void)FlushVol(0, volume);
}

/* To put a line together: each adds to the text at p and returns its new end. */
static char *add(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *number(char *p, long value, int digits)            /* at least this many digits */
{
    char t[12]; int i = 0; unsigned long v = (unsigned long)value;

    if (value < 0) { *p++ = '-'; v = 0UL - v; }
    do { t[i++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (i < digits) t[i++] = '0';
    while (i) *p++ = t[--i];
    *p = 0;
    return p;
}

#endif
