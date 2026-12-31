/*
 * fxfix_resident.c -- File Exchange Fix, part 2 of 2: the PowerPC half, which stays in memory.
 *
 * WHAT IT REPAIRS, and how, stands in usb2-ehci/resident/pc_allocate.h. That file is the repair, the whole of it, and the same one that our USB 2.0
 * extensions have in them. This one gets it into memory, gives it its first turn and keeps the log.
 *
 * WHERE IT LIVES. What an extension loads for itself is gone when the start-up ends. So this fragment is a driver in shape: InstallMe, which the
 * 68K half calls, copies it into the system heap and hands it to the Device Manager, and the Device Manager keeps it. DoDriverIO(kInitialize)
 * then runs in the copy that stays, still at start-up: the time for the trap patch on MountVol, which must be there for every program.
 * The two copies have their own variables each. The driver does nothing else: nobody opens it.
 *
 * WHEN. The repair goes in at our first turn after the start-up, or at the first MountVol if that is earlier. "Turn" = the response of a Notification
 * Manager request without mark, icon, sound or text. (When another extension shows a box while the Mac starts, there are turns already, but File
 * Exchange may not be there yet. Then ours asks for the next one, until it is.) Afterwards there is one more when File Exchange loads its PC file
 * system, at the first Allocate after that, and when it is thrown out again: for the log alone. None of them comes by the clock, so nothing here
 * keeps a Mac awake.
 *
 * WITH OUR USB 2.0 EXTENSIONS ON THE SAME MAC. They have the same repair in them. The one whose turn comes first (that is the one that loads last)
 * puts it in and says so in Gestalt ('Epca'); the other sees that and leaves File Exchange alone. Our USB 2.0 driver asks the same Gestalt before it
 * lets a PC disk in, so an older USB extension of ours, without the repair, is well served by this one.
 *
 * LEVELS. saw_allocate: any. saw_message: inside a File Manager call. Both only count and ask for a turn. The log is written in our turns and at
 * start-up, never in between: a File Manager call that waits for the one it is in would wait for ever.
 */
#include <MacTypes.h>
#include <MacMemory.h>
#include <Resources.h>
#include <Devices.h>
#include <DriverServices.h>
#include <DriverSynchronization.h>
#include <NameRegistry.h>
#include <Notification.h>
#include <Gestalt.h>
#include <Events.h>
#include "fxfix_log.h"

static void saw_allocate(void);
static void saw_message(short message, OSErr error);
static volatile int gOurs = 0;                              /* 1 = the repair has been put in by this extension, not by another one of ours */

#define blog                                log_line        /* pc_allocate.h's name for it */
#define PC_ALLOCATE_SEEN()                  saw_allocate()
#define PC_ALLOCATE_MESSAGE(message, error) saw_message(message, error)
#define PC_ALLOCATE_OURS()                  (gOurs = 1)
#define PC_ALLOCATE_NO_MEMORY               "  !! no memory for it: nothing is repaired"
#include "../usb2-ehci/resident/pc_allocate.h"

/* ---- our turns ---- */
static NMRecPtr        gTurn = 0;               /* the request; one for all */
static UInt32          gAsked = 0;              /* 1 = it is in the Notification Manager's queue: never twice */
static volatile SInt32 gAllocates = 0;          /* calls answered in File Exchange's place, since the start */
static volatile UInt32 gFirstSeen = 1;          /* 0 = File Exchange has been loaded, and no Allocate since */
static volatile SInt32 gLoaded = 0, gUnloaded = 0;      /* messages so far */
static volatile int    gIsLoaded = 0;                   /* and how it stands now */
static volatile OSErr  gLoadError = noErr;

static void ask_for_a_turn(void)
{
    if (gTurn && CompareAndSwap(0, 1, &gAsked) && NMInstall(gTurn) != noErr) gAsked = 0;
}
static void saw_allocate(void)
{
    (void)IncrementAtomic((SInt32 *)&gAllocates);
    if (CompareAndSwap(0, 1, (UInt32 *)&gFirstSeen)) ask_for_a_turn();
}
static void saw_message(short message, OSErr error)
{
    if (message == ffsLoadMessage)        { gLoadError = error; gIsLoaded = error == noErr; gFirstSeen = 0; gLoaded++; }
    else if (message == ffsUnloadMessage) { gIsLoaded = 0; gUnloaded++; }
    else return;
    ask_for_a_turn();
}

static void tell(const char *what, long value, const char *more)       /* "  (SECONDS s) WHAT VALUE MORE", the value only if there is more */
{
    char b[200], *p = number(add(b, "  ("), (long)(TickCount() / 60), 1);

    p = add(add(p, " s) "), what);
    if (more) add(number(p, value, 1), more);
    log_line(b);
}

static int first_turn(void)                     /* 0 = it came too early: once more */
{
    int early = gPCInPlace; OSErr e = answer_for_file_exchange();

    if (pc_too_early(e)) { ask_for_a_turn(); return 0; }
    if (e == noErr && !gOurs)        tell("the repair is in place: another extension has put it in", 0, 0);
    else if (e == noErr)              tell(early ? "the repair is in place, since the start-up" : "the repair is in place", 0, 0);
    else if (e == fsmFFSNotFoundErr)  tell("File Exchange is not there, so there is nothing to repair. The next disk will ask again", 0, 0);
    else                              tell("!! the repair could not be put in: error ", e, ". The next disk will try again");
    return 1;
}

static void tell_gone(void) { tell("the last PC-format disk is gone. Allocate answered since the start: ", gAllocates, " times"); }

static pascal void our_turn(NMRecPtr request)
{
    static int first_done = 0; static SInt32 loaded = 0, unloaded = 0, allocates = 0; SInt32 n; int came, went, back;

    (void)NMRemove(request);
    gAsked = 0;                                 /* from here on the next one may be asked for */
    if (!first_done) first_done = first_turn();
    /* A program that never gives us a turn (a game) can keep this waiting while disks come and go: then the last thing that happened comes last. */
    n = gLoaded;   came = n != loaded;   loaded = n;
    n = gUnloaded; went = n != unloaded; unloaded = n;
    back = gIsLoaded;
    if (went && back) tell_gone();
    if (came && gLoadError == noErr) tell("a PC-format disk is here: File Exchange has loaded its file system, and the repair is in front of it", 0, 0);
    else if (came)                   tell("!! a PC-format disk, but not mounted: error ", gLoadError, "");
    if ((n = gAllocates) != allocates) { allocates = n; tell("Allocate has been answered in File Exchange's place, times since the start: ", n, ""); }
    if (went && !back) tell_gone();
}

static void begin(void)                         /* at start-up, in the copy that stays */
{
    THz zone = GetZone(); NMRecPtr r;

    prepare_for_file_exchange();
    if (!gPCEntry || !gPCEntry2 || !gPCComm || NGetTrapAddress(kMountVolTrap, kOSTrapType) == gMountNext) return;   /* no memory: the log says so */
    r = (NMRecPtr)NewPtrSysClear(sizeof(NMRec));
    SetZone(SystemZone());
    if (r) { r->qType = nmType; r->nmResp = NewNMUPP(our_turn); }
    SetZone(zone);
    if (!r || !r->nmResp) { log_line("  !! no memory for the first turn: the first PC-format disk will put the repair in"); return; }
    gTurn = r;
    ask_for_a_turn();
    log_line("  in memory, and waiting for File Exchange, which starts after the extensions");
}

/* ---- the shape of a driver ---- */
typedef struct { UInt8 len; char s[31]; } DStr31;
typedef struct { UInt8 a, b, c, d; } DVersion;
typedef struct {
    OSType signature; UInt32 descVersion; DStr31 nameInfoStr; DVersion version; UInt32 runtime; DStr31 driverName; UInt32 reserved[8];
    UInt32 services; OSType category, type; DVersion serviceVersion;
} FxDriverDescription;
FxDriverDescription TheDriverDescription = {
    0x6D74656AUL /* 'mtej' */, 0, { 11, "fxfx,resdnt" }, { FX_VERS_MAJOR, FX_VERS_MINOR, FX_VERS_STAGE, FX_VERS_REV },
    3 /* loaded and opened at once */, { 9, "FXFixDrvr" }, { 0, 0, 0, 0, 0, 0, 0, 0 },
    1, 0x6E647276UL /* 'ndrv' */, 0x6D697363UL /* 'misc' */, { FX_VERS_MAJOR, FX_VERS_MINOR, FX_VERS_STAGE, FX_VERS_REV }
};

/* Which build is this? Two files with the same number can't be told apart otherwise. build.sh prints the same sum (adler32). */
static void tell_the_sum(const UInt8 *code, Size size)
{
    static const char digit[] = "0123456789ABCDEF"; UInt32 x = 1, y = 0; int i; char b[80], *p = add(b, "  the part that stays: checksum ");

    while (size-- > 0) { x = (x + *code++) % 65521; y = (y + x) % 65521; }
    for (y = y << 16 | x, i = 28; i >= 0; i -= 4) *p++ = digit[(y >> i) & 15];
    *p = 0;
    log_line(b);
}

void InstallMe(void)                            /* called by the 68K half, in the copy that goes */
{
    Handle h = Get1Resource('PPC ', 128); Ptr copy; Size size; RegEntryID devices, node; DriverRefNum ref = 0; OSErr e; char b[160], *p;

    if (!h) { log_line("  !! InstallMe: its own code is missing: nothing is repaired"); return; }
    size = GetHandleSize(h);
    if (!(copy = NewPtrSys(size))) { log_line("  !! InstallMe: no memory: nothing is repaired"); return; }
    /* ⚠ No HLock and HUnlock here: this very code runs in that block. The 68K half keeps it locked until we are back; unlocked, the next call that
     * needs memory could move it away from under us. */
    BlockMoveData(*h, copy, size);
    tell_the_sum((const UInt8 *)copy, size);
    (void)HoldMemory(copy, size);               /* with virtual memory on. The system heap is held anyway, so a "no" changes nothing */
    e = RegistryCStrEntryLookup(0, "Devices", &devices);
    if (e == noErr) {
        e = RegistryCStrEntryCreate(&devices, "FileExchangeFix", &node);
        (void)RegistryEntryIDDispose(&devices);
    }
    if (e != noErr) {
        DisposePtr(copy);
        p = number(add(b, "  !! InstallMe: error "), e, 1); add(p, " from the Name Registry: nothing is repaired");
        log_line(b);
        return;
    }
    e = InstallDriverFromMemory(copy, size, "\pFXFixDrvr", &node, 48, 127, &ref);
    if (e == noErr) return;                     /* begin() has written the rest */
    /* ⚠ The copy stays all the same: begin() may have run in it before the Device Manager said no, and then every MountVol goes through it. */
    p = number(add(b, "  !! InstallMe: error "), e, 1);
    add(p, " from the Device Manager: the repair is only there if the line before this one says \"in memory\"");
    log_line(b);
}

OSErr DoDriverIO(AddressSpaceID space, IOCommandID command, IOCommandContents contents, IOCommandCode code, IOCommandKind kind)
{
    OSErr e = noErr;

    (void)space; (void)contents;
    switch (code) {
    case kInitializeCommand: begin();           break;      /* never an error: with one the Device Manager would throw us out */
    case kReadCommand: case kWriteCommand: e = ioErr;       break;
    case kStatusCommand:                   e = statusErr;   break;
    case kOpenCommand: case kCloseCommand: case kFinalizeCommand: case kSupersededCommand: case kReplaceCommand: case kKillIOCommand:
    case kControlCommand:                                   break;
    default:                               e = paramErr;    break;
    }
    return (kind & kImmediateIOCommandKind) ? e : (OSErr)IOCommandIsComplete(command, e);
}
