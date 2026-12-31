/*
 * pc_allocate.h -- PC disks: the File Manager's Allocate call is answered here, in File Exchange's place (rom33b, 2026-12-30).
 *
 * WHAT IS WRONG IN MAC OS 9. File Exchange 3.0.5 keeps the number of a file's first cluster in 32 bits, except in this one call: its
 * DoAllocate cuts it to 16, once on the way in and once on the way out. [read: all 299 routines of its PC file system were looked
 * through for such a cut; this is the only one that hits a cluster] On a FAT32 disk whose first 65,536 clusters are in use, the file that
 * the call was made for then begins, as its folder has it, in the middle of somebody else's file. That one is cut off and written over.
 * And a call for 0 bytes sets the file's first cluster to 0: what the file held is lost to it [read].
 *
 * NOBODY HAS TO DO ANYTHING FOR IT. The first time Mac OS sees a disk it makes two invisible files on it, "Desktop DB" and "Desktop DF",
 * with this very call. [emulator] A 30 GB disk with 3.2 GB of ordinary files on it lost the last 53 MB of the first one by being plugged
 * in, with Apple's own USB driver exactly as with ours. 65,536 clusters are 256 MB to 2 GB, depending on the disk.
 *
 * WHAT IS DONE. Allocate only sets room aside. SetEOF and Write find it themselves when they need it, and those two do it right. So the
 * answer is "done" (or "the disk is full", when that is certain), and nothing has been set aside. File Exchange's own routine is not
 * reached any more, whoever calls, for PC disks in every port of the Mac, not only in ours. No other file system is touched.
 *
 * WHERE. At File Exchange's own entry point for File Manager calls, which the File System Manager lets others replace (GetFSInfo,
 * SetFSInfo). ⚠ NOT with a trap patch on _Allocate, which was the first try: FSAllocateFork, the newer call for the same thing, reaches
 * File Exchange without passing the trap table, and it cut a file off with that patch in place [emulator].
 *
 * TWO STEPS, because that entry comes and goes [read in File Exchange, seen in the emulator]. File Exchange loads its file system when the
 * first PC disk arrives, throws it out after the last one, and sets the entry anew with each load. It does both in its "communication"
 * routine, which stays. So ours goes in front of that one, once and for good; and after each load it goes in front of the new entry.
 *
 * WHEN. After File Exchange has registered (it is a control panel, so after every extension) and before the first PC disk is mounted, in
 * any port. No single moment fits, so there are two: our first turn after the start (ResidentNMResponse, before our own driver runs), and
 * every MountVol until it is in place, through a trap patch that does nothing else and hands each call on. [emulator: a disk that is in
 * one of Apple's own ports from the start is mounted long before our first turn, and that MountVol does pass the patch]
 *
 * AND LEAVES NO TRACE. What File Exchange is called with goes to the disk: FlushFSInfo builds the information block of a FAT32 volume in 512
 * bytes of its stack, fills in 18 of them and writes them all, and bytes 508 and 509 are the upper half of a register that another routine
 * saved in that very place just before. That register holds the call's number, as it came in in r4 [read]. The first version of this called
 * File Exchange from C, and C hands a short on with its sign: "FF FF" where the File System Manager has "00 00" [measured], in the block of
 * 7 disks of 7, and of 0 of 49 before; macOS then says "Invalid signature in fsinfo block". So for every other call there is no call here at
 * all: gJump looks at the trap word and jumps on, with every register that File Exchange can see as it was, and the stack as well.
 *
 * AND NOBODY GETS PAST IT. ⚠ To refuse the disk is not enough: when File Exchange has been loaded and MountVol comes back with an error, Mac
 * OS tries once more by itself, and then it is there [emulator]. So an entry that is not native code (none is known) gets the same by the
 * ordinary way (pc_entry); and if ours can't be put in front, File Exchange is thrown out again at once, so the next try comes by here too.
 *
 * ANY LEVEL for the entry: UTResolveFCB looks into a table, and nothing there waits, allocates memory or writes a log. All the rest is for
 * task level.
 */
#ifndef PC_ALLOCATE_H
#define PC_ALLOCATE_H

#include <stddef.h>
#include <Patches.h>           /* NGetTrapAddress, NSetTrapAddress */
#include <Files.h>
#include <FSM.h>               /* GetFSInfo, SetFSInfo, UTResolveFCB, FCBRec */
#include <Errors.h>
#include <OSUtils.h>           /* MakeDataExecutable */
#include "../src/ehci_pc_allocate.h"

/* For a program that keeps a log of what happens here: File Exchange Fix, which is this repair alone. SEEN comes with each Allocate, at any
 * level; MESSAGE after each of File Exchange's messages, inside a File Manager call. So neither may write a file. OURS comes once, when the
 * repair is in place and it was not another extension. With nothing defined they are nothing, and our USB extensions come out byte for byte as
 * without them. */
#ifndef PC_ALLOCATE_SEEN
#define PC_ALLOCATE_SEEN()
#define PC_ALLOCATE_MESSAGE(message, error)
#define PC_ALLOCATE_OURS()
#define PC_ALLOCATE_NO_MEMORY  "  PC disks: no memory for the repair. The driver will refuse them."
#endif

#define kFileExchangeFSID   0x4953    /* its PC file system [measured: it is registered as "DOS", and vcbFSID of FAT12, FAT16, FAT32] */
#define kMountVolTrap        0xA00F
#define kOSDispatchTrap      0xA88F
#define kUnimplementedTrap   0xA89F
#define kVolLockedByDisk     0x0080    /* vcbAtrb */
#define kVolLockedBySoftware 0x8000

/* The fields used below, where Apple's headers (and File Exchange's own code) have them. A compiler that packs them otherwise stops here. */
typedef char pc_allocate_layout[(offsetof(VCB, vcbAtrb) == 18 && offsetof(VCB, vcbAlBlkSiz) == 28 && offsetof(VCB, vcbFreeBks) == 42 &&
                                 offsetof(FCBRec, fcbFlags) == 4 && offsetof(FCBRec, fcbVPtr) == 20 && offsetof(IOParam, ioTrap) == 6 &&
                                 offsetof(IOParam, ioReqCount) == 36 && offsetof(IOParam, ioActCount) == 40 && sizeof(FSDRec) == 196 &&
                                 offsetof(FSDRec, fileSystemCommProc) == 116 && offsetof(FSDRec, fsdHFSCI.compInterfProc) == 136) ? 1 : -1];

enum {
    kParamBlockTrapInfo = kRegisterBased | RESULT_SIZE(SIZE_CODE(sizeof(long))) | REGISTER_RESULT_LOCATION(kRegisterD0)
        | REGISTER_ROUTINE_PARAMETER(1, kRegisterD1, SIZE_CODE(sizeof(UInt16)))         /* the trap word */
        | REGISTER_ROUTINE_PARAMETER(2, kRegisterA0, SIZE_CODE(sizeof(ParmBlkPtr)))
};

/* The entry for File Manager calls: pascal OSErr (VCBPtr r3, short code r4, void *pb r5, void *globals r6, short fsid r7). File Exchange
 * tells its calls apart by the trap word in the parameter block [read], and so does this. 0xA210, AllocContig, goes on: File Exchange
 * answers every one of them with "the disk is full", before the fault [emulator].
 * r2 is not a TOC here but gWay (that is what gJumpTV says), so this needs no other register than r0, and nothing on the stack. */
static UInt32 gWay[4];                  /* where to: code and TOC of File Exchange's entry, then those of pc_allocate */
static UInt32 gJump[] = {
    0x28050000,                         /*       cmplwi  r5,0             no parameter block: on             */
    0x41820014,                         /*       beq     on                                                  */
    0xA0050006,                         /*       lhz     r0,6(r5)         ioTrap ...                         */
    0x540005A8,                         /*       rlwinm  r0,r0,0,22,20    ... without 0x0400, "asynchronous" */
    0x2800A010,                         /*       cmplwi  r0,0xA010        Allocate?                          */
    0x41820014,                         /*       beq     ours                                                */
    0x80020000,                         /* on:   lwz     r0,0(r2)                                            */
    0x80420004,                         /*       lwz     r2,4(r2)                                            */
    0x7C0903A6,                         /*       mtctr   r0                                                  */
    0x4E800420,                         /*       bctr                                                        */
    0x80020008,                         /* ours: lwz     r0,8(r2)                                            */
    0x8042000C,                         /*       lwz     r2,12(r2)                                           */
    0x7C0903A6,                         /*       mtctr   r0                                                  */
    0x4E800420                          /*       bctr                                                        */
};
static UInt32 gJumpTV[2];               /* its transition vector: gJump, gWay */

static HFSCIUPP         gPCEntry = 0;                      /* the entry: ours */
static HFSCIUPP         gPCEntry2 = 0, gPCNext2 = 0;       /* the same in front of one that is not native code (pc_entry), and that one */
static FSDCommUPP       gPCComm = 0, gPCCommNext = 0;      /* the File System Manager's messages ("load", "unload"): ours, and File Exchange's */
static UniversalProcPtr gMountNext = 0;
static volatile int     gPCInPlace = 0;

/* The answer to one Allocate. The File System Manager puts it into ioResult and calls the completion routine, as with File Exchange's. */
static pascal OSErr pc_allocate(VCBPtr volume, short code, void *pb, void *globals, short fsid)
{
    IOParam *io = (IOParam *)pb; FCBRecPtr f = 0; VCBPtr v; UInt32 want = (UInt32)io->ioReqCount;

    (void)volume; (void)code; (void)globals; (void)fsid;
    PC_ALLOCATE_SEEN();
    io->ioActCount = 0;
    if (UTResolveFCB(io->ioRefNum, &f) != noErr || !f || !(v = f->fcbVPtr)) return rfNumErr;
    if (!(f->fcbFlags & fcbWriteMask))     return wrPermErr;
    if (v->vcbAtrb & kVolLockedByDisk)     return wPrErr;
    if (v->vcbAtrb & kVolLockedBySoftware) return vLckdErr;
    /* Full? File Exchange counts the free room in big units and rounds down, so "one more than it says" is certain, and the last unit is
     * left to the write itself to find out. */
    if (v->vcbAlBlkSiz > 0 && want / (UInt32)v->vcbAlBlkSiz > v->vcbFreeBks) return dskFulErr;
    io->ioActCount = (long)want;
    return noErr;
}

/* What gJump does, for an entry that it can't jump to. ⚠ Not CallHFSCIProc: its number is a short, and this one goes on without a sign (see
 * "leaves no trace"). */
static pascal OSErr pc_entry(VCBPtr volume, short code, void *pb, void *globals, short fsid)
{
    if (pb && ((UInt16)((IOParam *)pb)->ioTrap & 0xFBFF) == 0xA010) return pc_allocate(volume, code, pb, globals, fsid);
    return (OSErr)CallUniversalProc((UniversalProcPtr)gPCNext2, uppHFSCIProcInfo, volume, (UInt16)code, pb, globals, fsid);
}

/* The transition vector behind a routine descriptor, or 0 if gJump can't jump there: it must be native code, ready to run. */
static UInt32 *native_code(UniversalProcPtr upp)
{
    RoutineDescriptor *d = (RoutineDescriptor *)upp; RoutineRecord *r = &d->routineRecords[0];

    if (d->goMixedModeTrap != _MixedModeMagic || d->routineCount != 0 || r->procInfo != uppHFSCIProcInfo || (r->ISA & 0x0F) != kPowerPCISA ||
        (r->routineFlags & (kProcDescriptorIsRelative | kFragmentNeedsPreparing))) return 0;
    return (UInt32 *)r->procDescriptor;
}

/* Ours goes in front of File Exchange's entry, if it is loaded, and (messages != 0) of its communication routine. */
static OSErr go_in_front(int messages)
{
    FSDRec fsd; short size = sizeof(fsd); int change = 0;
    OSErr e = GetFSInfo(fsmGetFSInfoByFSID, kFileExchangeFSID, &size, &fsd);

    if (e != noErr) return e;                                   /* -431: File Exchange is off, or has not registered yet */
    if (fsd.fsdHFSCI.compInterfProc && fsd.fsdHFSCI.compInterfProc != gPCEntry && fsd.fsdHFSCI.compInterfProc != gPCEntry2) {
        UInt32 *tv = native_code((UniversalProcPtr)fsd.fsdHFSCI.compInterfProc);
        if (tv) { gWay[0] = tv[0]; gWay[1] = tv[1]; fsd.fsdHFSCI.compInterfProc = gPCEntry; }
        else    { gPCNext2 = fsd.fsdHFSCI.compInterfProc; fsd.fsdHFSCI.compInterfProc = gPCEntry2; }
        change = 1;
    }
    if (messages && fsd.fileSystemCommProc != gPCComm) { gPCCommNext = fsd.fileSystemCommProc; fsd.fileSystemCommProc = gPCComm; change = 1; }
    if (change) e = SetFSInfo(kFileExchangeFSID, size, &fsd);   /* -432: it is at work this very moment */
    return e;
}
static int pc_loaded(void)
{
    FSDRec fsd; short size = sizeof(fsd);
    return GetFSInfo(fsmGetFSInfoByFSID, kFileExchangeFSID, &size, &fsd) == noErr && fsd.fsdHFSCI.compInterfProc != 0;
}
static pascal OSErr pc_comm(short message, void *pb, void *globals)
{
    int   loads = message == ffsLoadMessage && !pc_loaded();
    OSErr e = CallFSDCommProc(gPCCommNext, message, pb, globals);

    /* Rather no PC disk than one without the repair: out with it again, and the error goes back to MountVol. (The unloading's own error would
     * change nothing here.) */
    if (loads && e == noErr && (e = go_in_front(0)) != noErr) (void)CallFSDCommProc(gPCCommNext, ffsUnloadMessage, pb, globals);
    PC_ALLOCATE_MESSAGE(message, e);
    return e;
}

/* noErr = it is in place, and the driver can see that (the Gestalt selector). Task level; may be called as often as one likes. */
static OSErr answer_for_file_exchange(void)
{
    long v = 0; OSErr e;

    if (gPCInPlace) return noErr;
    if (!gPCEntry || !gPCEntry2 || !gPCComm) return memFullErr;
    /* The other extension of ours does it already. Two of them, each in front of the other, would call each other for ever. */
    if (Gestalt(EHCI_PC_GESTALT, &v) == noErr) { gPCInPlace = 1; return noErr; }
    e = go_in_front(1);
    if (e == noErr) e = NewGestaltValue(EHCI_PC_GESTALT, EHCI_PC_VERSION);
    if (e == noErr) { gPCInPlace = 1; PC_ALLOCATE_OURS(); }
    return e;
}

/* Do programs run yet, or are we still among the extensions? On an ordinary start-up nobody has a turn before the last extension is in [measured on
 * a PowerBook, 30 starts: the first one 5 s after a control panel had loaded; emulator]. But an extension that shows a box gives everybody turns
 * while it is up [emulator: 40 to 150 of them in 6 seconds].
 * How it is told: _OSDispatch, which the Process Manager brings, is not there before. Apple's Notification Manager asks the same way [read]. */
static int programs_run(void)
{
    return NGetTrapAddress(kOSDispatchTrap, kToolboxTrapType) != NGetTrapAddress(kUnimplementedTrap, kToolboxTrapType);
}
/* Did that answer come from a turn that was too early, with File Exchange still to come? Then the one who asked has to ask again in its next turn.
 * With programs, -431 means that File Exchange is off, and asking again would never end. */
static int pc_too_early(OSErr e) { return e == fsmFFSNotFoundErr && !programs_run(); }
static long pc_mount(UInt16 trap, ParmBlkPtr pb)
{
    if (!gPCInPlace) (void)answer_for_file_exchange();          /* no answer needed: the driver looks for the selector, the log has the word */
    return CallOSTrapUniversalProc(gMountNext, kParamBlockTrapInfo, trap, pb);
}

/* Called once, while the Mac starts, from the copy that stays: a trap patch made later belongs to a single program. */
static void prepare_for_file_exchange(void)
{
    UniversalProcPtr mount; THz zone = GetZone(); UInt32 *ours = (UInt32 *)(void *)pc_allocate;      /* a function's name = its transition vector */

    gWay[2] = ours[0]; gWay[3] = ours[1];
    gJumpTV[0] = (UInt32)gJump; gJumpTV[1] = (UInt32)gWay;
    MakeDataExecutable(gJump, sizeof(gJump));    /* it came in as data: write it out of the data cache, and make the instruction cache forget it */
    SetZone(SystemZone());                       /* they must outlive whatever this start-up runs in, like the NM's descriptor */
    gPCEntry  = NewHFSCIProc((HFSCIProcPtr)(void *)gJumpTV);
    gPCEntry2 = NewHFSCIProc(pc_entry);
    gPCComm   = NewFSDCommProc(pc_comm);
    mount     = NewRoutineDescriptor((ProcPtr)pc_mount, kParamBlockTrapInfo, GetCurrentISA());
    SetZone(zone);
    gMountNext = NGetTrapAddress(kMountVolTrap, kOSTrapType);
    if (gPCEntry && gPCEntry2 && gPCComm && mount && gMountNext) NSetTrapAddress(mount, kMountVolTrap, kOSTrapType);
    else blog(PC_ALLOCATE_NO_MEMORY);
}

#endif
