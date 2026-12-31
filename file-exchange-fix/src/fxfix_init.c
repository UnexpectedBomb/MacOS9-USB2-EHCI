/*
 * fxfix_init.c -- File Exchange Fix, part 1 of 2: the small 68K half that Mac OS runs at start-up.
 *
 * It begins the log and calls InstallMe in the PowerPC half (the 'PPC ' 128 resource beside this code), which stays in memory. The same way in
 * as in our other extensions: Retro68 makes no PowerPC 'INIT', and only PowerPC code can hand a driver to the Device Manager.
 * If anything fails, it says so in the log and the Mac starts as if the extension were not there.
 */
#include <OSUtils.h>
#include <MacMemory.h>
#include <Resources.h>
#include <Gestalt.h>
#include <CodeFragments.h>
#include <MixedMode.h>
#include <DateTimeUtils.h>
#include "Retro68Runtime.h"
#include "fxfix_log.h"

static void failed(const char *what, long error)
{
    char b[120], *p = add(b, "  !! not in memory, nothing is repaired: ");

    p = add(p, what);
    if (error) number(add(p, ", error "), error, 1);
    log_line(b);
}

static void begin_log(void)
{
    char b[200], *p; short ref, volume; long end = 0, system = 0, machine = 0; unsigned long now = 0; DateTimeRec d;

    if (log_open(&ref, &volume)) {
        if (GetEOF(ref, &end) == noErr && end > kLogStartsOver) (void)SetEOF(ref, 0);
        (void)FSClose(ref);
    }
    GetDateTime(&now);
    SecondsToDate(now, &d);
    (void)Gestalt(gestaltSystemVersion, &system);
    (void)Gestalt(gestaltMachineType, &machine);
    p = add(b, "=== " FX_NAME " " FX_VERSION ", ");
    p = number(p, d.year, 4);              p = number(add(p, "-"), d.month, 2);   p = number(add(p, "-"), d.day, 2);
    p = number(add(p, " "), d.hour, 2);    p = number(add(p, ":"), d.minute, 2);  p = number(add(p, ":"), d.second, 2);
    p = add(p, ", Mac OS ");
    p = number(p, ((system >> 12) & 15) * 10 + ((system >> 8) & 15), 1);
    p = number(add(p, "."), (system >> 4) & 15, 1);
    if (system & 15) p = number(add(p, "."), system & 15, 1);
    p = number(add(p, ", machine type "), machine, 1);
    log_line(b);
}

void _start(void)
{
    long attr = 0; Handle h; CFragConnectionID half = 0; Ptr entry; CFragSymbolClass kind; Str255 name; UniversalProcPtr install; OSErr e;

    RETRO68_RELOCATE();
    Retro68CallConstructors();
    begin_log();

    /* Mac OS X's Classic can be started from the same System Folder. The disks are Mac OS X's there, so nothing of ours has any business in it. */
    if (Gestalt(gestaltMacOSCompatibilityBoxAttr, &attr) == noErr && (attr & (1L << gestaltMacOSCompatibilityBoxPresent))) {
        log_line("  this is Classic, where Mac OS X takes care of the disks: nothing to repair, and not in memory");
        goto out;
    }
    if (Gestalt(gestaltCFMAttr, &attr) != noErr || !(attr & (1L << gestaltCFMPresent))) { failed("this Mac has no PowerPC processor", 0); goto out; }
    if (!(h = Get1Resource('PPC ', 128))) { failed("the PowerPC half is missing", ResError()); goto out; }
    HLock(h);
    /* This copy is there for InstallMe alone, and goes with the start-up. The one that stays is made in there. */
    e = GetMemFragment(*h, GetHandleSize(h), "\p" FX_NAME, kPrivateCFragCopy, &half, &entry, name);
    if (e != noErr) failed("the PowerPC half doesn't load", e);
    else {
        /* ⚠ ...Trap: on 68K, NewRoutineDescriptor is a macro that does nothing, and PowerPC code would be run as 68K. */
        if ((e = FindSymbol(half, "\pInstallMe", &entry, &kind)) != noErr) failed("no InstallMe in it", e);
        else if (!(install = NewRoutineDescriptorTrap((ProcPtr)entry, kCStackBased, kPowerPCISA))) failed("no memory", 0);
        else {
            (*(void (*)(void))install)();
            DisposeRoutineDescriptorTrap(install);
        }
        (void)CloseConnection(&half);
    }
    HUnlock(h);
out:
    Retro68FreeGlobals();
}
