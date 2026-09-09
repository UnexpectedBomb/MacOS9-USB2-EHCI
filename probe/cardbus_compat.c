/*
 * cardbus_compat.c — CardBusCompat: "will the USB 2.0 CardBus extension work HERE?"
 *
 * THREE INDEPENDENT VERDICTS, because there are three independent ways to be incompatible and a
 * user told only "no" cannot tell which one they hit, or whether a different card would help.
 *
 *   SOCKET    Did Mac OS 9 attach a socket driver to this CardBus bridge at all?
 *             The Mac OS ROM carries the socket driver as a parcel matched on
 *             device_type == "cardbus" AND compatible containing one of exactly two names,
 *             pci104c,ac1a (TI PCI1210) or pci104c,ac50 (TI PCI1410). Every ROM Apple shipped,
 *             8.7 through 10.2.1, lists those two and no others. Card Services (the PCCard
 *             library) is registered by the SAME parcel, so on a machine whose controller is not
 *             one of the two, the entire PC Card stack is absent rather than merely idle and every
 *             card appears dead. The 17" aluminium PowerBook G4 (TI PCI1510A, pci104c,ac56) is
 *             the known case. The driver,AAPL,MacOS,PowerPC property is the parcel's own
 *             footprint, so this verdict is read off the running machine, not inferred.
 *
 *   MACHINE   Can this Mac reach a CardBus card's config space the way the extension does?
 *             The extension performs raw TYPE 1 config cycles and locates the
 *             CONFIG_ADDRESS/CONFIG_DATA pair by walking up from the card's node to the first
 *             parent carrying "AAPL,address", adding +0x800000 / +0xC00000. Those offsets are the
 *             UniNorth convention; a Grackle-era machine puts the pair elsewhere.
 *             ⚠ On the TiBook that walk stops at the CARDBUS BRIDGE's own mapping, not a host bus
 *             base, and works only because UniNorth aliases the pair across its window. The host
 *             bus there carries no AAPL,address at all, so this is the only address available and
 *             not a rule that should have chosen a better property.
 *             ⇒ Two candidate bases are therefore tried, and BOTH are always run. Candidate 1 is
 *               the extension's own rule, so a pass means the SHIPPING CODE works here. Candidate 2
 *               is the canonical derivation from the host bus register base; if only it passes, the
 *               machine is fine and only our base derivation needs porting. Without candidate 2
 *               that outcome would read as a flat NO and a supportable machine would be written off
 *               on a run we cannot repeat, because the hardware belongs to someone else. Both are
 *               run even on success so the fallback path is exercised on a machine we control
 *               rather than debuting on a stranger's.
 *             ⇒ THE CYCLE TYPE IS MATCHED TO THE SUBJECT. A type-1 cycle addresses a device below
 *               a bridge and CANNOT address bus 0, and the CardBus bridge is at bus 0 device 26 on
 *               the TiBook, so using it as an oracle subject with type-1 read 0xFFFFFFFF and
 *               reported a machine we know works as "MACHINE: NO ... host bridge differs". Bus 0
 *               now uses UniNorth's type-0 one-hot form instead.
 *             ⚠ THIS IS THE QUESTION WE CANNOT ANSWER FOR ANY MACHINE WE DO NOT OWN, which is the
 *             entire reason this probe exists as a shipped tool rather than a private one.
 *
 *   BRIDGE    From 1.7, the bridge's OWN config space: command register, socket BAR, bus numbers,
 *             memory and I/O windows. The first ac56 machine in the field reported bus-range as
 *             ABSENT where the TiBook reports 1..5, and that has two causes with opposite
 *             consequences. Either Open Firmware never configured the bridge, so anything bypassing
 *             Card Services must assign bus numbers and windows itself, or bus-range is created by
 *             the socket driver and its absence is merely a symptom of the driver never binding.
 *             The Name Registry cannot separate those; config space can, because a bridge Open
 *             Firmware programmed carries the numbers whatever the registry says.
 *             It also supplies the secondary bus number for the sweep when the registry has none,
 *             which is what let the slot go unswept on that machine.
 *
 *   SLOT      A raw sweep of the bridge's secondary bus, reported whenever a base works, plus from
 *             1.7 the socket's own card-detect register, which lives in the bridge hardware rather
 *             than in Card Services and so answers "is a card physically seated" on a machine whose
 *             PC Card stack never loaded. ⚠ The detect pins read ZERO when a card is present.
 *             It sees the card itself rather than what Mac OS 9 chose to publish, which is the
 *             only way to answer "is a card present" on a machine with no Card Services. Added
 *             after the probe called a populated slot empty on our own hardware. It is also what
 *             exercises the TYPE 1 path when the oracle had to run on bus 0.
 *
 *   CARD      Is the inserted card one the extension will act on?
 *             Mac OS 9's Card Services publishes the two USB 1.1 functions of a NEC card and never
 *             publishes its USB 2.0 function, so the extension configures that function itself.
 *             That work is specific to the NEC controller, so the extension checks the vendor before
 *             touching anything and ignores everything else.
 *             ⚠ "Did Mac OS 9 publish anything" and "is it a USB card" are DIFFERENT QUESTIONS, and
 *             up to 1.5 the same OHCI-class search answered both. That mislabels every non-USB card:
 *             a FireWire CardBus card is published perfectly well as class 0c0010, the OHCI search
 *             would not see it, and the verdict announced "PRESENT but UNPUBLISHED" about a card the
 *             system had published and bound. From 1.6 every node under the bridge is listed with
 *             its class code decoded into words, and a published non-USB card is reported as exactly
 *             that: working, and none of this tool's business.
 *             ⇒ So this is a usable slot diagnostic for ANY CardBus card, not only ours. The SOCKET
 *               and MACHINE verdicts never depended on the card type, and the raw sweep identifies
 *               anything in the slot whether or not Mac OS 9 can see it.
 *
 * ★★ THE CARD TEST USES THE EXTENSION'S GATE: at least two nodes with class-code 0x000c0310 whose
 * vendor-id is 0x1033. A probe that invented friendlier criteria could say COMPATIBLE where the
 * extension declines, and then it is not a diagnostic, it is a liar.
 *
 * ⚠ ONE DELIBERATE DIFFERENCE, AND IT IS THE PROBE THAT IS RIGHT. resident/bootmain.c searches the
 * WHOLE Name Registry for those nodes; this probe searches only the CardBus bridge's descendants.
 * The first run of this probe is why: on the TiBook the unscoped search found the machine's OWN
 * BUILT-IN USB controllers (vendor 0x106b, Apple) and reported them as "the card". It reached the
 * right verdict only because Apple is not NEC. On a machine whose built-in USB happened to be NEC,
 * an unscoped search would report a compatible card in an EMPTY SLOT.
 * ⇒ The extension is safe from that today only because its INIT refuses to install at all unless a
 *   CardBus bridge exists, and no machine we can name has both a CardBus slot and built-in NEC USB.
 *   That is a real guard but it is not the same guard, and the extension should be scoped the same
 *   way. It is NOT being changed for this release: the release is validated, the card's nodes do sit
 *   under the bridge on the one machine we have, and re-scoping the search is exactly the kind of
 *   change that could break the path that works. Recorded as a follow-up, to be done with a full
 *   re-validation rather than smuggled into a release cut.
 * ⇒ Meanwhile the difference only ever makes the PROBE stricter than the extension, never looser, so
 *   it cannot promise something the driver then refuses to do.
 *
 * ★ THE MACHINE TEST IS AN ORACLE, NOT AN ASSERTION. fn0 and fn1 of any published card can be read
 * the trusted way, through ExpMgrConfigReadLong. So the probe reads the same registers BOTH ways —
 * trusted, and through the raw type-1 path the extension uses — and requires them to agree. A raw
 * path that cannot reproduce a known answer has not been shown to work; it has only been shown to
 * return something. That distinction cost five probe revisions on the MDD.
 *
 * ⚠ READ-ONLY, AND SAFE TO RUN ANYWHERE. The only register written is the bus's own config-ADDRESS
 * selector, which is how every config-space READ is addressed, including ExpMgr's. No device config
 * space is written. No BAR is assigned. No memory decode or bus mastering is enabled. Nothing is
 * reset. It cannot disturb a working machine, and it does not need the extension installed.
 */
#include <stdio.h>
#include <MacTypes.h>
#include <NameRegistry.h>
#include <PCI.h>
#include <Files.h>
#include <Folders.h>

#define CFG_RETRY_MAX   64
#define OHCI_CLASS      0x000c0310UL
#define EHCI_CLASS      0x000c0320UL
#define BRIDGE_CLASS    0x00060700UL
#define NEC_VENDOR      0x1033UL
#define NEC_EHCI_ID     0x00e01033UL   /* config dword 0: device 0x00e0, vendor 0x1033 */

/* ---------------- log: a diagnostic that cannot be read is not a diagnostic ---------------- */
static short  gLog = 0;
static short  gLogVol = 0;
static OSErr  gLogErr = 0;

static void slog(const char *s)
{
    long n = 0, one = 1; ParamBlockRec pb;
    if (!gLog) return;
    while (s[n]) n++;
    (void)FSWrite(gLog, &n, (Ptr)s);
    (void)FSWrite(gLog, &one, (Ptr)"\r");
    pb.ioParam.ioCompletion = 0; pb.ioParam.ioRefNum = gLog;
    (void)PBFlushFileSync(&pb);            /* flush per line: a crash must not cost the log */
    (void)FlushVol(0, gLogVol);
}
static int log_try(short vRef, long dirID)
{
    FSSpec sp; Str63 pn; const char *fname = "CardBus Compatibility Log"; int i = 0; OSErr e;
    while (fname[i] && i < 62) { pn[i + 1] = fname[i]; i++; } pn[0] = (unsigned char)i;
    if (FSMakeFSSpec(vRef, dirID, pn, &sp) == nsvErr) return 0;
    (void)FSpDelete(&sp);
    e = FSpCreate(&sp, 'ttxt', 'TEXT', 0);
    if (e != noErr && e != dupFNErr) { gLogErr = e; return 0; }
    if (FSpOpenDF(&sp, fsRdWrPerm, &gLog) != noErr) { gLog = 0; return 0; }
    gLogVol = sp.vRefNum; return 1;
}
static void slog_open(void)
{
    short v; long d;
    if (log_try(0, 0)) return;
    if (FindFolder(kOnSystemDisk, kSystemFolderType, kDontCreateFolder, &v, &d) == noErr &&
        log_try(v, d)) return;
    if (log_try(0, fsRtDirID)) return;
    gLog = 0;
}
static void slogx(const char *label, unsigned long val)
{
    char b[180]; int i = 0, j;
    while (label[i] && i < 140) { b[i] = label[i]; i++; }
    b[i++] = ' '; b[i++] = '0'; b[i++] = 'x';
    for (j = 7; j >= 0; j--) { int d = (int)((val >> (j * 4)) & 0xF); b[i++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); }
    b[i] = 0; slog(b);
}
/* say it once, to both places, so the screen and the log can never tell different stories */
static void say(const char *s)      { printf("%s\n", s); slog(s); }
static void sayx(const char *s, unsigned long v) { printf("%s 0x%08lx\n", s, v); slogx(s, v); }

/* ---------------- raw type-1 config access: exactly what the extension does ---------------- */
static volatile UInt32 *gCfgAddr = 0;
static volatile UInt8  *gCfgData = 0;
static UInt32 gSelRetries = 0;

static UInt32 bswap32(UInt32 v)
{
    return ((v & 0x000000FFUL) << 24) | ((v & 0x0000FF00UL) << 8) |
           ((v & 0x00FF0000UL) >> 8)  | ((v & 0xFF000000UL) >> 24);
}
/* The selector write must be retried until it reads back equal; a single discard-read is not
 * enough on this bridge, and a weak barrier there produced three different-looking symptoms. */
static void cfg_select(UInt32 caddr)
{
    int i;
    for (i = 0; i < CFG_RETRY_MAX; i++) {
        *gCfgAddr = bswap32(caddr);
        __asm__ __volatile__("sync" : : : "memory");
        if (bswap32(*gCfgAddr) == caddr) return;
        gSelRetries++;
    }
}
/* ⚠⚠ THE DATA WINDOW IS 8 BYTES WIDE: index it by (reg & 7), NEVER by (reg & 3) and never always
 * +0. Wrong here from 1.0 until 1.8, and invisible for seven versions because the probe only ever
 * read registers 0x00 and 0x08, where the two masks agree. 1.7 was the first version to read the
 * command register and the bridge windows, and every register with bit 2 set came back as the
 * SELECTOR VALUE rather than data: 0x04 read 0x04000004, 0x1c read 0x0400001c, 0x3c read
 * 0x0400003c, each exactly the caddr just written. The decoded output was then nonsense, and it
 * confidently reported "memory decode: no, bus master: YES" from a register it had never read.
 * ⇒ resident/bootmain.c has always been right, and says so in its own comment: "Rule 1: CONFIG_DATA
 *   is an 8-BYTE WINDOW; read at +(reg & 7), never always +0." The SHIPPING DRIVER IS NOT AFFECTED.
 *   This was the probe drifting from the code it claims to imitate, which is the one thing a probe
 *   must never do, and it went unnoticed because the oracle only ever exercised register 0. */
static UInt32 cfg_read(UInt32 bus, UInt32 dev, UInt32 fn, UInt32 reg)
{
    UInt32 caddr = ((bus & 0xFFUL) << 16) | ((dev & 0x1FUL) << 11) |
                   ((fn & 0x7UL) << 8) | (reg & 0xFCUL) | 1UL;
    UInt32 v;
    cfg_select(caddr);
    v = *(volatile UInt32 *)(gCfgData + (reg & 7));
    __asm__ __volatile__("sync" : : : "memory");
    return bswap32(v);
}
/* ★★ TYPE 0, added 1.5. The trailing |1 above is the TYPE 1 marker, and a type-1 cycle addresses a
 * device on a SUBORDINATE bus. It cannot address bus 0, by construction. The CardBus bridge on the
 * TiBook is at bus 0 device 26, so every attempt to use it as an oracle subject read 0xFFFFFFFF and
 * the probe reported a machine we KNOW works as "MACHINE: NO ... host bridge differs". The bridge
 * was the right idea and type-1 was the wrong instrument.
 * UniNorth's type-0 form is a one-hot IDSEL: (1 << device) | (fn << 8) | (reg & 0xFC), with no low
 * bit set, and devices below 11 are not addressable on bus 0 at all. */
#define CFG_DEV0_MIN  11
static UInt32 cfg_read0(UInt32 dev, UInt32 fn, UInt32 reg)
{
    UInt32 caddr = (1UL << (dev & 0x1FUL)) | ((fn & 0x7UL) << 8) | (reg & 0xFCUL);
    UInt32 v;
    cfg_select(caddr);
    v = *(volatile UInt32 *)(gCfgData + (reg & 7));
    __asm__ __volatile__("sync" : : : "memory");
    return bswap32(v);
}
/* bus 0 needs type 0, everything below a bridge needs type 1 */
static UInt32 cfg_read_any(UInt32 bus, UInt32 dev, UInt32 fn, UInt32 reg)
{
    if (bus == 0) return cfg_read0(dev, fn, reg);
    return cfg_read(bus, dev, fn, reg);
}

static void sbcat(char *dst, int cap, int *at, const char *s);      /* defined below */
static void say_prop_str(RegEntryID *n, const char *p);             /* defined below */

/* A PCI class code in plain words. This tool is handed to people diagnosing a slot that does
 * nothing, and "class-code 0x000c0010" does not tell them they are holding a FireWire card. */
static const char *class_name(UInt32 cc)
{
    switch (cc & 0x00FFFFFFUL) {
    case 0x000c0000UL: return "FireWire (1394, not OHCI)";
    case 0x000c0010UL: return "FireWire (1394 OHCI)";
    case 0x000c0300UL: return "USB 1.1 (UHCI)  <-- Mac OS 9 has NO driver for this";
    case 0x000c0310UL: return "USB 1.1 (OHCI)";
    case 0x000c0320UL: return "USB 2.0 (EHCI)";
    case 0x000c0330UL: return "USB 3.0 (xHCI)";
    case 0x00060700UL: return "CardBus bridge";
    case 0x00020000UL: return "Ethernet";
    case 0x00010000UL: return "SCSI";
    case 0x00010100UL: return "IDE / ATA";
    case 0x00018000UL: return "mass storage (other)";
    case 0x00070000UL: return "serial";
    case 0x00070300UL: return "modem";
    case 0x00040100UL: return "audio";
    default: break;
    }
    switch ((cc >> 16) & 0xFFUL) {
    case 0x01: return "mass storage";
    case 0x02: return "network";
    case 0x03: return "display";
    case 0x04: return "multimedia";
    case 0x06: return "bridge";
    case 0x07: return "communications";
    case 0x0c: return "serial bus";
    case 0x0d: return "wireless";
    default: return "unrecognised class";
    }
}
static void say_class(const char *label, UInt32 cc)
{
    char line[200]; int at = 0;
    sayx(label, cc);
    sbcat(line, sizeof(line), &at, "      = ");
    sbcat(line, sizeof(line), &at, class_name(cc));
    say(line);
}

/* ★ WHICH MAC, AND WHICH ROM, added 1.9. Neither is guessable and both matter for building a fix.
 * A ROM patch has to be applied to the ROM the user is actually running, and the community ROMs
 * that boot Mac OS 9 on unsupported machines are not the ones whose parcel tables we have dumped,
 * so "the parcel table contains only two CardBus IDs" is verified for Apple's ROMs and assumed for
 * anyone else's. Neither fact needs asking for: the ROM stamps its own version into the device tree
 * (a parcel matching the node named "macos" creates MacOSROMFile-version, which read 10.2f1, 9.6f1
 * and 8.7f0 in the three ROMs dumped here), and the root node carries the machine's model. */
static void say_machine(void)
{
    RegEntryID root, n;
    RegEntryIter it;
    Boolean done = false;
    int gotRom = 0;

    say("--- IDENTITY: which Mac, and which Mac OS ROM ---");
    if (RegistryCStrEntryLookup(0, "Devices:device-tree", &root) == noErr) {
        say_prop_str(&root, "model");
        say_prop_str(&root, "compatible");
    } else {
        say("  model = (the device-tree root could not be opened)");
    }
    /* the ROM's own version stamp: try the node by name first, then search by the property */
    if (RegistryCStrEntryLookup(0, "Devices:device-tree:macos", &n) == noErr) {
        say_prop_str(&n, "MacOSROMFile-version");
        gotRom = 1;
    }
    if (!gotRom && RegistryEntryIterateCreate(&it) == noErr && RegistryEntryIDInit(&n) == noErr) {
        /* a NULL value matches on the property's EXISTENCE, which is what we want: we do not know
         * the version, that is the entire point of reading it */
        if (RegistryEntrySearch(&it, kRegIterDescendants, &n, &done,
                                "MacOSROMFile-version", 0, 0) == noErr && !done) {
            say_prop_str(&n, "MacOSROMFile-version");
            gotRom = 1;
        }
        (void)RegistryEntryIterateDispose(&it);
    }
    if (!gotRom) say("  MacOSROMFile-version = (not found; this ROM does not stamp one)");
    say("");
}

static void say_flag(const char *label, int yes)
{
    char line[200]; int at = 0;
    sbcat(line, sizeof(line), &at, label);
    sbcat(line, sizeof(line), &at, yes ? " YES" : " no");
    say(line);
}

/* ★★ THE BRIDGE'S OWN CONFIG SPACE, added 1.7, and one field is the reason.
 * vectrex's ac56 machine reports bus-range = ABSENT where the TiBook reports 1..5, and that has two
 * possible causes with opposite consequences: either Open Firmware never set this bridge up, in
 * which case anything bypassing Card Services must do the whole bring-up itself, or the property is
 * CREATED by the socket driver, in which case its absence is merely a symptom of the driver never
 * binding and restoring the driver restores it too. The Name Registry cannot tell those apart. The
 * hardware can: if Open Firmware programmed the bridge, the numbers are in config space whatever
 * the registry says.
 * ⚠ Reads only, through the path the oracle has just proved on this exact machine. */
static UInt32 dump_bridge_config(UInt32 bus, UInt32 dev, UInt32 *cmdOut, UInt32 *bar0Out)
{
    UInt32 r04, r10, r18, r1c, r20, r24, r28, r2c, r30, r34, r38, r3c, sec;
    say("");
    say("--- BRIDGE: its own PCI configuration ---");
    r04 = cfg_read_any(bus, dev, 0, 0x04);
    r10 = cfg_read_any(bus, dev, 0, 0x10);
    r18 = cfg_read_any(bus, dev, 0, 0x18);
    r1c = cfg_read_any(bus, dev, 0, 0x1C);
    r20 = cfg_read_any(bus, dev, 0, 0x20);
    r24 = cfg_read_any(bus, dev, 0, 0x24);
    r28 = cfg_read_any(bus, dev, 0, 0x28);
    r2c = cfg_read_any(bus, dev, 0, 0x2C);
    r30 = cfg_read_any(bus, dev, 0, 0x30);
    r34 = cfg_read_any(bus, dev, 0, 0x34);
    r38 = cfg_read_any(bus, dev, 0, 0x38);
    r3c = cfg_read_any(bus, dev, 0, 0x3C);
    sayx("  0x04 command/status", r04);
    say_flag("    memory decode enabled:", (r04 & 0x0002UL) != 0);
    say_flag("    I/O decode enabled:", (r04 & 0x0001UL) != 0);
    say_flag("    bus master enabled:", (r04 & 0x0004UL) != 0);
    sayx("  0x10 socket register base (BAR0)", r10 & 0xFFFFFFF0UL);
    sayx("  0x18 bus numbers and CardBus latency", r18);
    sec = (r18 >> 8) & 0xFFUL;
    sayx("    primary bus", r18 & 0xFFUL);
    sayx("    SECONDARY (CardBus) bus", sec);
    sayx("    subordinate bus", (r18 >> 16) & 0xFFUL);
    sayx("  0x1c memory window 0 base", r1c);
    sayx("  0x20 memory window 0 limit", r20);
    sayx("  0x24 memory window 1 base", r24);
    sayx("  0x28 memory window 1 limit", r28);
    sayx("  0x2c I/O window 0 base", r2c);
    sayx("  0x30 I/O window 0 limit", r30);
    sayx("  0x34 I/O window 1 base", r34);
    sayx("  0x38 I/O window 1 limit", r38);
    sayx("  0x3c int line / int pin / bridge control", r3c);
    /* the verdict this whole section exists for */
    if (sec == 0 && r1c == 0 && r24 == 0) {
        say("  => UNPROGRAMMED. No secondary bus number and no memory window, so nothing has set");
        say("     this bridge up. Anything driving the slot must assign bus numbers and windows");
        say("     itself, not merely inherit them.");
    } else if (sec != 0) {
        say("  => PROGRAMMED. The bridge has a secondary bus number, so firmware or software has");
        say("     already configured it and a driver could inherit that work.");
    } else {
        say("  => PARTIAL. A window is set but no secondary bus number. Report this one; it is");
        say("     neither of the two cases expected.");
    }
    if (cmdOut)  *cmdOut  = r04;
    if (bar0Out) *bar0Out = r10 & 0xFFFFFFF0UL;
    return sec;
}

/* ★★ 2.0: THE TEXAS INSTRUMENTS VENDOR REGISTERS, 0x80..0x9F.
 *
 * WHY THIS EXISTS. Restoring CardBus on an unlisted controller means letting Apple's ti1210 socket
 * driver bind to silicon it was never told about. The driver is a generic Yenta driver, so the
 * standard header at 0x00..0x3F is the same on every part; what differs between TI generations is
 * exactly this vendor block. MFUNC pin routing at 0x8C is the specific worry: those pins are
 * multiplexed, and if firmware leaves them routed the way Mac OS X expects while a driver that
 * never writes 0x8C binds on top, the socket can be perfectly configured and still never raise an
 * interrupt.
 *
 * ⚠ THE BIT MEANINGS ARE DELIBERATELY NOT DECODED. Guessing at a TI bit layout and printing the
 * guess as a finding is exactly the failure this project has paid for before. What the log needs to
 * support is a COMPARISON: the same eight registers from a machine where CardBus works and from one
 * where it does not. A register that differs is a candidate whether or not anyone can name its bits,
 * and a register that matches removes itself from the investigation. That needs no decode at all.
 *
 * The one thing that IS decoded is the 0x90 dword's byte split, because those four are separate
 * named registers rather than one value, and reading them as a dword would hide that. */
static void dump_ti_regs(UInt32 bus, UInt32 dev)
{
    UInt32 r80, r84, r88, r8c, r90, r94, r98, r9c;
    say("");
    say("--- BRIDGE: Texas Instruments vendor registers 0x80..0x9F ---");
    say("  Raw, undecoded, on purpose. Their value is in comparing a working machine against a");
    say("  dead one; MFUNC routing at 0x8c decides whether the socket's interrupt reaches PCI.");
    r80 = cfg_read_any(bus, dev, 0, 0x80);
    r84 = cfg_read_any(bus, dev, 0, 0x84);
    r88 = cfg_read_any(bus, dev, 0, 0x88);
    r8c = cfg_read_any(bus, dev, 0, 0x8C);
    r90 = cfg_read_any(bus, dev, 0, 0x90);
    r94 = cfg_read_any(bus, dev, 0, 0x94);
    r98 = cfg_read_any(bus, dev, 0, 0x98);
    r9c = cfg_read_any(bus, dev, 0, 0x9C);
    sayx("  0x80 system control", r80);
    sayx("  0x84", r84);
    sayx("  0x88", r88);
    sayx("  0x8c MFUNC routing", r8c);
    sayx("  0x90 retry / card ctl / device ctl / diagnostic", r90);
    sayx("    0x90 retry status", r90 & 0xFFUL);
    sayx("    0x91 card control", (r90 >> 8) & 0xFFUL);
    sayx("    0x92 device control", (r90 >> 16) & 0xFFUL);
    sayx("    0x93 diagnostic", (r90 >> 24) & 0xFFUL);
    sayx("  0x94 socket DMA 0", r94);
    sayx("  0x98 socket DMA 1", r98);
    sayx("  0x9c", r9c);
    if (r80 == 0xFFFFFFFFUL && r8c == 0xFFFFFFFFUL)
        say("  => ALL ONES. This part does not implement the TI vendor block, or it is not answering.");
}

/* ★ THE SOCKET'S OWN STATE. Card detect lives in the bridge hardware, not in Card Services, so this
 * answers "is a card physically in the slot" on a machine whose PC Card stack never loaded. The
 * card-detect pins read ZERO when a card is seated, which is worth stating because it inverts. */
static void dump_socket_state(UInt32 aaplAddr, UInt32 bar0, UInt32 cmd)
{
    UInt32 page = aaplAddr & 0xFFFFF000UL, st;
    volatile UInt32 *p;
    say("");
    say("--- SLOT: the socket's own card-detect register ---");
    /* ⚠ THREE GUARDS BEFORE DEREFERENCING ANYTHING. This is the only memory read in the whole tool
     * that is not a config cycle, it runs on hardware we do not own, and an unmapped address is a
     * bus error rather than a wrong answer. So: decode must be on, Mac OS 9 must have published an
     * address for the node, and that address must agree with the BAR the hardware reports. */
    if (!(cmd & 0x0002UL)) { say("  Skipped: the bridge's memory decode is OFF, so it would not answer."); return; }
    if (!aaplAddr)         { say("  Skipped: no AAPL,address, so Mac OS 9 has mapped nothing here."); return; }
    if (!bar0)             { say("  Skipped: BAR0 is unassigned, so there is no register block."); return; }
    if (page != (bar0 & 0xFFFFF000UL)) {
        say("  Skipped: AAPL,address and BAR0 disagree, so nothing here is safe to dereference.");
        sayx("    AAPL,address page", page);
        sayx("    BAR0 page", bar0 & 0xFFFFF000UL);
        return;
    }
    p = (volatile UInt32 *)(page + 0x08);
    __asm__ __volatile__("lwbrx %0,0,%1" : "=r"(st) : "r"(p) : "memory");
    __asm__ __volatile__("sync" : : : "memory");
    sayx("  socket present state (0x08)", st);
    if (st == 0xFFFFFFFFUL) { say("  All ones: the register block is not answering."); return; }
    say_flag("    a card is SEATED (detect pins both low):", (st & 0x00000006UL) == 0);
    say_flag("    it is a CardBus card:", (st & 0x00000020UL) != 0);
    say_flag("    it is a 16-bit PC Card:", (st & 0x00000010UL) != 0);
    say_flag("    the socket reports 'not a card':", (st & 0x00000080UL) != 0);
    say_flag("    card wants 3.3V:", (st & 0x00000800UL) != 0);
    say_flag("    card wants 5V:", (st & 0x00000400UL) != 0);
    say_flag("    socket can supply 3.3V:", (st & 0x20000000UL) != 0);
    say_flag("    socket can supply 5V:", (st & 0x10000000UL) != 0);
}

/* ---------------- Name Registry helpers ---------------- */
static int prop_u32(RegEntryID *n, const char *p, UInt32 *out)
{
    UInt32 v = 0; RegPropertyValueSize sz = sizeof(v);
    if (RegistryPropertyGet(n, (char *)p, &v, &sz) != noErr) return 0;
    *out = v; return 1;
}
static void sbcat(char *dst, int cap, int *at, const char *s)
{
    int i = 0;
    while (s[i] && *at < cap - 1) dst[(*at)++] = s[i++];
    dst[*at] = 0;
}
/* ★ A registry property can be one C string or a NUL-SEPARATED LIST of them, and "compatible" is
 * the case that matters: the Mac OS ROM's parcel table binds the CardBus socket driver by asking
 * whether that list CONTAINS "pci104c,ac1a" or "pci104c,ac50". Printing only the first element
 * could hide the entry that decides the verdict, so every element is printed. */
static void say_prop_str(RegEntryID *n, const char *p)
{
    char raw[256], line[420];
    RegPropertyValueSize sz = sizeof(raw) - 2;
    int at = 0, k = 0;
    sbcat(line, sizeof(line), &at, "  ");
    sbcat(line, sizeof(line), &at, p);
    sbcat(line, sizeof(line), &at, " = ");
    if (RegistryPropertyGet(n, (char *)p, raw, &sz) != noErr || sz == 0) {
        sbcat(line, sizeof(line), &at, "(ABSENT)");
        say(line); return;
    }
    if (sz > sizeof(raw) - 2) sz = sizeof(raw) - 2;
    raw[sz] = 0; raw[sz + 1] = 0;
    while (k < (int)sz) {
        if (raw[k]) {
            sbcat(line, sizeof(line), &at, &raw[k]);
            while (k < (int)sz && raw[k]) k++;
            sbcat(line, sizeof(line), &at, " | ");
        } else k++;
    }
    say(line);
}
static int prop_present(RegEntryID *n, const char *p)
{
    RegPropertyValueSize sz = 0;
    return RegistryPropertyGetSize(n, (char *)p, &sz) == noErr;
}
/* bus/device/function from a node's "reg" phys.hi cell */
static int reg_bdf(RegEntryID *n, UInt32 *bus, UInt32 *dev)
{
    UInt32 rb[16]; RegPropertyValueSize rs = sizeof(rb);
    if (RegistryPropertyGet(n, "reg", rb, &rs) != noErr || rs < 4) return 0;
    *bus = (rb[0] >> 16) & 0xFFUL;
    *dev = (rb[0] >> 11) & 0x1FUL;
    return 1;
}
/* does a NUL-separated string list contain this exact element? */
static int prop_str_has(RegEntryID *n, const char *p, const char *want)
{
    char raw[256]; RegPropertyValueSize sz = sizeof(raw) - 2; int k = 0;
    if (RegistryPropertyGet(n, (char *)p, raw, &sz) != noErr || sz == 0) return 0;
    if (sz > sizeof(raw) - 2) sz = sizeof(raw) - 2;
    raw[sz] = 0; raw[sz + 1] = 0;
    while (k < (int)sz) {
        if (raw[k]) {
            int i = 0;
            while (want[i] && raw[k + i] && want[i] == raw[k + i]) i++;
            if (!want[i] && !raw[k + i]) return 1;
            while (k < (int)sz && raw[k]) k++;
        } else k++;
    }
    return 0;
}
static int prop_reg0(RegEntryID *n, UInt32 *out)
{
    UInt32 rb[16]; RegPropertyValueSize rs = sizeof(rb);
    if (RegistryPropertyGet(n, "reg", rb, &rs) != noErr || rs < 4) return 0;
    *out = rb[0]; return 1;
}

/* ★ 2.0: print an INTEGER-ARRAY property. say_prop_str would mangle these: they are cells, not
 * text, and a zero cell would look like a string terminator and silently truncate the output. */
/* ⚠ THE SIZE IS ASKED FOR FIRST, AND THAT IS NOT TIDINESS. RegistryPropertyGet FAILS, rather than
 * truncating, when the caller's buffer is too small. Calling it with a fixed buffer and treating any
 * error as "absent" would report a property that EXISTS as missing the moment it grew past the
 * buffer -- and assigned-addresses is five cells per BAR, so it is the likeliest one to overflow and
 * the one whose absence would be read as a finding. That is the same false-negative shape that cost
 * this probe four revisions between 1.0 and 1.4; the fix is to distinguish the three outcomes. */
static void say_prop_cells(RegEntryID *n, const char *p)
{
    enum { MAXCELL = 32 };
    UInt32 cell[MAXCELL];
    RegPropertyValueSize have = 0, sz;
    char line[480];
    int at = 0, i, ncell, total;
    sbcat(line, sizeof(line), &at, "  ");
    sbcat(line, sizeof(line), &at, p);
    sbcat(line, sizeof(line), &at, " =");

    if (RegistryPropertyGetSize(n, (char *)p, &have) != noErr) {
        sbcat(line, sizeof(line), &at, " (ABSENT)"); say(line); return;
    }
    if (have == 0) { sbcat(line, sizeof(line), &at, " (EMPTY)"); say(line); return; }

    total = (int)(have / 4);
    sz = have;
    if (sz > (RegPropertyValueSize)sizeof(cell)) sz = (RegPropertyValueSize)sizeof(cell);
    if (RegistryPropertyGet(n, (char *)p, cell, &sz) != noErr) {
        /* present, size known, but the read still failed: say so rather than calling it absent */
        sbcat(line, sizeof(line), &at, " (PRESENT but unreadable, ");
        { char d[24]; int k = 0; unsigned long b = (unsigned long)have;
          char t[12]; int m = 0;
          if (!b) t[m++] = '0';
          while (b) { t[m++] = (char)('0' + (b % 10)); b /= 10; }
          while (m) d[k++] = t[--m];
          d[k] = 0; sbcat(line, sizeof(line), &at, d); }
        sbcat(line, sizeof(line), &at, " bytes)");
        say(line); return;
    }
    ncell = (int)(sz / 4);
    if (ncell > MAXCELL) ncell = MAXCELL;
    for (i = 0; i < ncell; i++) {
        char hex[16]; int k = 0, s;
        hex[k++] = ' '; hex[k++] = '0'; hex[k++] = 'x';
        for (s = 28; s >= 0; s -= 4) hex[k++] = "0123456789abcdef"[(cell[i] >> s) & 0xF];
        hex[k] = 0;
        sbcat(line, sizeof(line), &at, hex);
    }
    if (total > ncell) sbcat(line, sizeof(line), &at, " ...(more cells not shown)");
    say(line);
}

/* ★★ 2.0: THE INTERRUPT QUESTION, AND IT IS THE ONE THING THAT COULD MAKE A CORRECT PATCH USELESS.
 *
 * Our own CardBus EHCI build is FORCE_POLLED, so it has never cared how interrupts are routed on
 * any machine. That is why it ported cleanly and it is why this was never measured.
 *
 * Apple's ti1210 socket driver is not polled. Its import table carries CreateInterruptSet,
 * InstallInterruptFunctions, GetInterruptFunctions and DeleteInterruptSet, and it reads a property
 * called driver-ist off its own node. Card Services learns that a card has been inserted or removed
 * from the socket's status-change interrupt, so:
 *
 *   ⇒ A socket driver that BINDS but never receives an interrupt is a socket that never notices a
 *     card. Both ROM gates could open, the driver could load, and the slot would still do nothing.
 *
 * Nothing has ever looked at whether these properties exist on a machine where the ROM declined the
 * node. They should be there regardless, because the Name Registry is built from the Open Firmware
 * device tree before any driver matching happens, but "should" is doing the work in that sentence
 * and this is free to check. */
static void dump_interrupt_props(RegEntryID *n)
{
    say("");
    say("--- INTERRUPTS: could a socket driver ever be TOLD about a card? ---");
    say("  Apple's socket driver installs interrupt functions and reads driver-ist; Card Services");
    say("  learns about insertion from the socket interrupt. A driver that binds with no usable");
    say("  interrupt specification is a socket that never notices a card. Our own build is polled");
    say("  and never needed any of this, which is why it has not been measured before now.");
    say_prop_cells(n, "driver-ist");
    say_prop_cells(n, "AAPL,interrupts");
    say_prop_cells(n, "interrupts");
    say_prop_cells(n, "interrupt-parent");
    say_prop_cells(n, "assigned-addresses");
    say_prop_cells(n, "AAPL,zoomed-video");
    if (!prop_present(n, "driver-ist") && !prop_present(n, "AAPL,interrupts")
        && !prop_present(n, "interrupts")) {
        /* ⚠ ASCII ONLY in anything that reaches the log: OS 9 renders it as Mac Roman, so a UTF-8
         * character here becomes mojibake in a file a stranger is asked to read and send back. */
        say("  NOTE: NONE of the three interrupt properties is present on this node. If that also holds");
        say("    on a machine where CardBus works, it means the socket driver creates them itself");
        say("    and their absence here is a CONSEQUENCE of the ROM declining the node, not a cause.");
        say("    Only the paired reading tells these apart, so send this log either way.");
    }
}
/* Run the oracle against ONE candidate config-address base and report everything it saw.
 * ⚠ Only bases derived from a node's own register properties are ever passed here, so the write
 * lands inside a decode window that belongs to the host bridge. The only register written is the
 * config-ADDRESS selector, exactly as in every config-space read including ExpMgr's. */
static int oracle_try(RegEntryID *subject, UInt32 bus, UInt32 dev, UInt32 base,
                      const char *what, int *tried)
{
    UInt32 fn, trusted = 0, raw = 0;
    int ok = 0;
    say(what);
    gSelRetries = 0;
    gCfgAddr = (volatile UInt32 *)(base + 0x800000UL);
    gCfgData = (volatile UInt8  *)(base + 0xC00000UL);
    sayx("    base", base);
    sayx("    CONFIG_ADDRESS", base + 0x800000UL);
    sayx("    CONFIG_DATA", base + 0xC00000UL);
    say(bus == 0 ? "    cycle type: 0 (the subject is on bus 0)"
                 : "    cycle type: 1 (the subject is below a bridge)");
    if (bus == 0 && dev < CFG_DEV0_MIN) {
        say("    SKIPPED: device is below 11, which bus 0 cannot address on this host bridge.");
        return 0;
    }
    for (fn = 0; fn < 8 && !ok; fn++) {
        if (ExpMgrConfigReadLong(subject, (LogicalAddress)0x00UL, &trusted) != noErr) continue;
        *tried = 1;
        raw = cfg_read_any(bus, dev, fn, 0x00);
        if (raw == trusted) ok = 1;
    }
    /* ⚠ print BOTH readings whatever happens. A failure reported as only "failed" costs a whole
     * test cycle: 0xFFFFFFFF means nothing answered, a plausible but different ID means the
     * arithmetic landed on the wrong device, and 0 means the window is dead. Three diagnoses. */
    sayx("    trusted reading (ExpMgr)", trusted);
    sayx("    raw reading (type-1)", raw);
    sayx("    selector retries (0 is ideal)", gSelRetries);
    say(ok ? "    RESULT: this base reproduced the known-good answer."
           : "    RESULT: this base did NOT reproduce the known-good answer.");
    return ok;
}
static int entry_parent(RegEntryID *child, RegEntryID *parent)
{
    RegEntryIter pit; Boolean pdone = false; int ok = 0;
    if (RegistryEntryIDInit(parent) != noErr) return 0;
    if (RegistryEntryIterateCreate(&pit) != noErr) return 0;
    if (RegistryEntryIterateSet(&pit, child) == noErr &&
        RegistryEntryIterate(&pit, kRegIterParents, parent, &pdone) == noErr && !pdone) ok = 1;
    (void)RegistryEntryIterateDispose(&pit);
    return ok;
}

int main(void)
{
    RegEntryIter it; RegEntryID node, bridge; Boolean done = false;
    UInt32 want, v, i;
    int  haveBridge = 0, nNec = 0, nFuncs = 0, nPublished = 0, oracleOK = 0, oracleTried = 0;
    UInt32 cardBus = 0, cardDev = 0, necEhciFn = 0xFFFFFFFFUL;
    int  machineOK = 0, cardOK = 0, driverBound = 0, oracleOnBridge = 0, usedCanonical = 0;
    UInt32 secBus = 0, nRaw = 0, nRawNec = 0;
    UInt32 brBus = 0, brDev = 0, brAAPL = 0;
    int  haveBrBdf = 0;
    int  haveSecBus = 0;

    printf("CardBusCompat 2.0 - USB 2.0 CardBus compatibility check.\n");
    printf("Read-only. It does not need the extension installed.\n\n");
    slog_open();
    if (!gLog) {
        printf("COULD NOT CREATE A LOG (err %d).\n", (int)gLogErr);
        printf("Everything below is on screen only. Press any key.\n");
    }
    say("=== CardBusCompat 2.0 ===");
    say("Read-only: writes only the config-address selector, which is how any config read is addressed.");
    say("");

    /* ---------------- 1. Is there a CardBus slot at all? ---------------- */
    say_machine();
    say("--- MACHINE: is there a CardBus bridge? ---");
    if (RegistryEntryIterateCreate(&it) == noErr && RegistryEntryIDInit(&node) == noErr) {
        want = BRIDGE_CLASS;
        if (RegistryEntrySearch(&it, kRegIterDescendants, &node, &done,
                                "class-code", &want, sizeof(want)) == noErr && !done) {
            haveBridge = 1;
            bridge = node;                     /* ⚠ keep it: the card scan MUST be scoped to it */
            if (prop_u32(&node, "vendor-id", &v)) sayx("  bridge vendor-id", v);
            if (prop_u32(&node, "device-id", &v)) sayx("  bridge device-id", v);
            if (prop_u32(&node, "revision-id", &v)) sayx("  bridge revision-id", v);
            /* ★★ THE SIX PROPERTIES THAT DECIDE WHETHER MAC OS 9 CAN EVER DRIVE THIS SLOT.
             * The Mac OS ROM carries the CardBus socket driver as a "parcel" that is attached to a
             * node only when device_type == "cardbus" AND compatible contains one of exactly two
             * names: pci104c,ac1a (TI PCI1210) or pci104c,ac50 (TI PCI1410). Every Mac OS ROM Apple
             * shipped, 8.7 through 10.2.1, lists those two and no others. Card Services itself
             * (PCCard) rides on the same parcel, so on a machine whose controller is not one of the
             * two, the whole PC Card stack is absent rather than merely idle.
             * driver,AAPL,MacOS,PowerPC is the parcel's own footprint: present means the ROM
             * matched this node and a driver was attached, absent means it did not. That single
             * property is the verdict, read off the running machine instead of inferred. */
            say_prop_str(&node, "name");
            say_prop_str(&node, "device_type");
            say_prop_str(&node, "compatible");
            say_prop_str(&node, "model");
            if (prop_u32(&node, "AAPL,address", &v)) { brAAPL = v; sayx("  bridge AAPL,address", v); }
            haveBrBdf = reg_bdf(&node, &brBus, &brDev);
            {
                UInt32 br[8]; RegPropertyValueSize bs = sizeof(br);
                if (RegistryPropertyGet(&node, "bus-range", br, &bs) == noErr && bs >= 8) {
                    secBus = br[0]; haveSecBus = 1;
                    sayx("  bus-range first", br[0]);
                    sayx("  bus-range last", br[1]);
                } else say("  bus-range = (ABSENT)");
            }
            driverBound = prop_present(&node, "driver,AAPL,MacOS,PowerPC");
            say(driverBound
                ? "  driver,AAPL,MacOS,PowerPC = PRESENT (the ROM matched this node and attached a driver)"
                : "  driver,AAPL,MacOS,PowerPC = ABSENT (the ROM did NOT match this node; no socket driver, no Card Services)");
            /* ★ 2.0: pure Name Registry, so it runs here rather than beside the config dumps --
             * it must still report on a machine where the oracle fails and config cycles are
             * unavailable, because on such a machine it is the only thing that can report at all. */
            dump_interrupt_props(&node);
        }
        (void)RegistryEntryIterateDispose(&it);
    }
    if (!haveBridge) {
        say("  NO CardBus bridge found in the Name Registry.");
        say("  This machine has no CardBus slot that Mac OS 9 can see, so the extension has nothing to do.");
    } else {
        say("  CardBus bridge FOUND.");
    }
    say("");

    /* ---------------- 2. Enumerate whatever card is inserted ---------------- */
    say("--- CARD: what is in the slot? ---");
    /* ⚠⚠ SCOPED TO THE BRIDGE, AND THE FIRST RUN IS WHY. Searching the whole Name Registry for OHCI
     * class found the TiBook's OWN BUILT-IN USB controllers (vendor 0x106b, Apple) and reported them as
     * "the card". It reached the right verdict only because those are not NEC; on a machine whose
     * built-in USB happened to be NEC it would have claimed a compatible card was inserted when the slot
     * was empty. A scan that answers "what is in the slot" must look IN THE SLOT. */
    /* ⚠⚠ EVERYTHING PUBLISHED, NOT JUST USB, ADDED 1.6. The scan below this one looks for OHCI class
     * because that is the extension's own gate, and up to 1.5 it was ALSO how "did Mac OS 9 publish
     * anything" was answered. Those are different questions, and conflating them mislabels every
     * non-USB card: a FireWire CardBus card is published perfectly well as class 0c0010, the OHCI
     * search would not see it, and the verdict would announce "PRESENT but UNPUBLISHED" about a card
     * the system had in fact published and bound. Anyone testing a FireWire, Ethernet or SCSI card
     * would have been told something false about their machine. */
    if (haveBridge && RegistryEntryIterateCreate(&it) == noErr && RegistryEntryIDInit(&node) == noErr) {
        done = false;
        (void)RegistryEntryIterateSet(&it, &bridge);
        if (RegistryEntryIterate(&it, kRegIterDescendants, &node, &done) == noErr) {
            while (!done) {
                UInt32 cc = 0, vid = 0, did = 0;
                nPublished++;
                say_prop_str(&node, "name");
                if (prop_u32(&node, "vendor-id", &vid))  sayx("      vendor-id", vid);
                if (prop_u32(&node, "device-id", &did))  sayx("      device-id", did);
                if (prop_u32(&node, "class-code", &cc))  say_class("      class-code", cc);
                if (RegistryEntryIDInit(&node) != noErr) break;
                /* ⚠ kRegIterContinue, not kRegIterDescendants again, or this returns zero nodes */
                if (RegistryEntryIterate(&it, kRegIterContinue, &node, &done) != noErr) break;
            }
        }
        (void)RegistryEntryIterateDispose(&it);
    }
    if (!nPublished) say("  Mac OS 9 published NOTHING under the bridge.");
    else sayx("  nodes Mac OS 9 published under the bridge", (UInt32)nPublished);

    if (haveBridge && RegistryEntryIterateCreate(&it) == noErr && RegistryEntryIDInit(&node) == noErr) {
        want = OHCI_CLASS;
        done = false;
        (void)RegistryEntryIterateSet(&it, &bridge);
        if (RegistryEntrySearch(&it, kRegIterDescendants, &node, &done,
                                "class-code", &want, sizeof(want)) == noErr) {
            while (!done) {
                UInt32 vid = 0, did = 0, rb[16];
                RegPropertyValueSize rs = sizeof(rb);
                nFuncs++;
                (void)prop_u32(&node, "vendor-id", &vid);
                (void)prop_u32(&node, "device-id", &did);
                sayx("  USB 1.1 function found; vendor-id", vid);
                sayx("    device-id", did);
                if (vid == NEC_VENDOR) nNec++;
                {
                    /* ⚠ bus/device come from "reg" phys.hi. The FUNCTION field there reads 0 for
                     * BOTH OHCI functions on this part, so it is never used to derive a function
                     * number; the sweep below finds functions instead. */
                    if (RegistryPropertyGet(&node, "reg", rb, &rs) == noErr && rs >= 4) {
                        cardBus = (rb[0] >> 16) & 0xFFUL;
                        cardDev = (rb[0] >> 11) & 0x1FUL;
                    }
                }
                if (RegistryEntryIDInit(&node) != noErr) break;
                want = OHCI_CLASS;
                if (RegistryEntrySearch(&it, kRegIterContinue, &node, &done,
                                        "class-code", &want, sizeof(want)) != noErr) break;
            }
        }
        (void)RegistryEntryIterateDispose(&it);
    }
    if (!nFuncs && !nPublished) {
        say("  No USB 1.1 function published UNDER THE BRIDGE. Either no card is inserted, or");
        say("  Mac OS 9 does not recognise it (some cards are invisible to Mac OS 9 entirely).");
    } else if (!nFuncs) {
        say("  Mac OS 9 published something here, but none of it is a USB 1.1 function, so this is");
        say("  not a card this extension has any business touching. That is not a fault.");
    }
    sayx("  USB 1.1 functions published in total", (UInt32)nFuncs);
    sayx("  of those, NEC (vendor 0x1033)", (UInt32)nNec);
    cardOK = (nNec >= 2);
    say("");

    /* ---------------- 3. The oracle: does the raw path work on THIS machine? ---------------- */
    say("--- MACHINE: can we reach config space the way the extension does? ---");
    /* ⚠ ANY published function on the card validates the raw path, not just an NEC one: the oracle is
     * testing THIS MACHINE'S config addressing, and that question has nothing to do with the chipset.
     * Requiring NEC here would have made the machine verdict unobtainable for exactly the users whose
     * machines we most need to hear about. */
    /* ⚠⚠ CORRECTED 2026-09-06, AND THE 17" ALUMINIUM POWERBOOK IS WHY. Version 1.0 could only run
     * this test against a card function that Mac OS 9 had published. On a machine the ROM refuses to
     * bind, Card Services never loads, so NO card is ever published, so the oracle could never run
     * and the verdict was UNKNOWN no matter what the tester did. The advice it printed, "insert a
     * card Mac OS 9 recognises", was impossible to satisfy on exactly the machines we most need to
     * hear from. A diagnostic whose only failure mode is "try harder" is not a diagnostic.
     * The fix: the BRIDGE ITSELF is a published PCI device with a trusted ExpMgr path and a "reg"
     * property, so it is a known-good answer that exists whether or not the slot is empty and
     * whether or not a driver was ever bound. A card function is used when there is one, because
     * it exercises the path one level deeper; the bridge is the fallback, not a downgrade. */
    if (!haveBridge) {
        say("  Cannot test: no CardBus bridge on this machine.");
    } else if (RegistryEntryIterateCreate(&it) == noErr && RegistryEntryIDInit(&node) == noErr) {
        int haveSubject = 0;
        want = OHCI_CLASS; done = false;
        (void)RegistryEntryIterateSet(&it, &bridge);
        if (nFuncs && RegistryEntrySearch(&it, kRegIterDescendants, &node, &done,
                                          "class-code", &want, sizeof(want)) == noErr && !done) {
            haveSubject = 1;
            say("  Subject: a published card function (the deeper test).");
        } else {
            node = bridge;
            haveSubject = reg_bdf(&node, &cardBus, &cardDev);
            oracleOnBridge = 1;
            if (haveSubject) say("  Subject: the CardBus BRIDGE itself, because no card function is published.");
            else say("  The bridge has no usable 'reg' property, so its address cannot be derived.");
        }
        if (haveSubject) {
            /* ⚠⚠ ADDED 1.2 AFTER THE TIBOOK CONTROL RUN, WHICH SHOWED THE RULE BELOW IS NOT WHAT ITS
             * NAME SUGGESTS. "The first parent carrying AAPL,address" stops at the CARDBUS BRIDGE on
             * the TiBook, not at the host bus: the bridge's own AAPL,address is 0xf2009010 and that
             * is the value the extension adds 0x800000 to. It works, verified by the oracle with
             * zero selector retries, because UniNorth aliases its config-address pair across the
             * window rather than decoding the low bits. That is a real dependency and nobody wrote
             * it down.
             * ⇒ It is NOT corrected here. The probe exists to test what the EXTENSION does, and
             *   silently using a better base would make the probe pass where the extension fails.
             * ⇒ But on a machine where that aliasing does not hold, a failure below would be
             *   indistinguishable from a different config-cycle convention, and those two have
             *   completely different remedies. Printing the chain makes them distinguishable, which
             *   is the whole job of a run we only get one of. */
            UInt32 extBase = 0, pciBase = 0;
            int haveExt = 0, havePci = 0;
            {
                RegEntryID w = node, wp;
                UInt32 lvl = 0;
                /* ⚠⚠ FIXED IN 1.4, AND A RUN ON OUR OWN KNOWN-GOOD MACHINE IS WHY. With a card in
                 * the slot that Mac OS 9 publishes nothing for, the subject is the BRIDGE, and 1.2
                 * and 1.3 began the walk at the bridge's PARENT. That skipped the bridge's own
                 * AAPL,address, which is the only address in the whole chain and the exact value
                 * that works. The TiBook, a machine we know is fully supported, therefore reported
                 *     MACHINE: NO - the config-address pair could not be located
                 *     "expected on machines whose host bridge differs from the PowerBook G4's"
                 * A false negative, in confident language, blaming the host bridge. LarsG5's slot
                 * has no published card either, so that is precisely the answer he would have sent
                 * back, and we would have "learned" the AlBook's north bridge was incompatible.
                 * ⇒ When the subject IS the bridge, the chain must include the subject itself.
                 *   It is not included for a card subject, because there the extension really does
                 *   start at the parent and the probe must not be more capable than the code it
                 *   is testing. */
                int selfFirst = oracleOnBridge;
                say("  chain (the extension takes the FIRST AAPL,address it meets):");
                for (;;) {
                    if (selfFirst) selfFirst = 0;
                    else { if (!entry_parent(&w, &wp)) break; w = wp; }
                    if (lvl > 6) break;
                    sayx("   level", lvl);
                    lvl++;
                    say_prop_str(&w, "name");
                    say_prop_str(&w, "device_type");
                    if (prop_u32(&w, "AAPL,address", &v)) {
                        sayx("    AAPL,address", v);
                        if (!haveExt) { extBase = v; haveExt = 1; }
                    } else say("    AAPL,address = (ABSENT)");
                    /* the host bus node's own register base: the canonical UniNorth derivation */
                    if (!havePci && prop_str_has(&w, "device_type", "pci")) {
                        UInt32 r0;
                        if (prop_reg0(&w, &r0) && r0 >= 0x80000000UL) {
                            pciBase = r0; havePci = 1;
                            sayx("    host-bus reg[0] (second candidate base)", r0);
                        } else say("    host bus has no usable 'reg' base");
                    }
                }
            }
            sayx("  subject bus", cardBus);
            sayx("  subject device", cardDev);
            /* ⚠⚠ TWO CANDIDATES, AND THE TIBOOK 1.2 RUN IS WHY. The chain there reads
             *   level 1  cardbus / cardbus   AAPL,address 0xf2009010   <- the extension stops here
             *   level 2  pci     / pci       AAPL,address ABSENT
             * so the extension's "first parent with AAPL,address" lands on the BRIDGE's own
             * mapping, not a host bus base, and the arithmetic works only because UniNorth aliases
             * its config-address pair across the window. Note the host bus carries NO AAPL,address
             * at all, so this is not a sloppy rule that should have used a better property: on this
             * machine it is the ONLY address in the chain. That is worth knowing before blaming it.
             * ⇒ Candidate 1 is always the extension's own rule, so a pass here means the SHIPPING
             *   CODE works on this machine, which is the question actually being asked.
             * ⇒ Candidate 2 is the canonical derivation from the host bus register base. It runs
             *   only if candidate 1 fails. If candidate 2 then passes, the machine supports raw
             *   config cycles and only the extension's base derivation needs changing, which is a
             *   small port. Without it, that outcome would be reported as a flat "NO" and a
             *   perfectly supportable machine would be written off on a run we cannot easily
             *   repeat, because the hardware belongs to someone else. */
            if (haveExt)
                oracleOK = oracle_try(&node, cardBus, cardDev, extBase,
                                      "  CANDIDATE 1: the extension's own rule (first parent AAPL,address).",
                                      &oracleTried);
            else
                say("  CANDIDATE 1 unavailable: no parent in the chain carries AAPL,address.");
            /* ⚠ CANDIDATE 2 RUNS EVEN WHEN CANDIDATE 1 ALREADY PASSED, from 1.4. In 1.3 it was
             * skipped on success, which meant the fallback path had never once executed anywhere:
             * its first run in the world would have been on a stranger's machine, on the one
             * result we cannot repeat. Running it always costs two config reads, exercises the
             * path on the control, and tests the aliasing claim directly - if both a bridge BAR
             * and the host bus base reach the same registers, that IS the aliasing, measured. */
            if (havePci && !(haveExt && pciBase == extBase)) {
                int c2 = oracle_try(&node, cardBus, cardDev, pciBase,
                                    "  CANDIDATE 2: the canonical rule (host bus reg base).",
                                    &oracleTried);
                if (c2 && !oracleOK) { oracleOK = 1; usedCanonical = 1; }
                if (c2 && oracleOK && !usedCanonical)
                    say("  Both bases reach the same registers, which is the UniNorth aliasing, measured.");
            }
            if (oracleOK && usedCanonical) {
                say("  ORACLE PASSED, BUT ONLY ON THE CANONICAL BASE.");
                say("  Raw config cycles work on this machine, but the extension's own base");
                say("  derivation does NOT find them here. That is a port, not a dead end.");
            } else if (oracleOK) {
                say("  ORACLE PASSED: the raw path reproduced a known-good answer.");
            } else if (oracleTried) {
                say("  ORACLE FAILED: no candidate base reproduced a known-good answer.");
            } else if (!haveExt && !havePci) {
                say("  ORACLE NOT RUN: no candidate base could be derived from the parent chain.");
            } else {
                say("  ORACLE NOT RUN: no trusted reading was available to compare against.");
            }
            /* ★★ RAW SWEEP OF THE BRIDGE'S SECONDARY BUS, added 1.4.
             * The Stor run showed the probe saying "CARD: NONE - no card detected in the slot"
             * with a card physically in the slot: Mac OS 9 had published nothing for it, and
             * publication was the only thing being looked at. On the 17" aluminium PowerBook that
             * is not an edge case, it is the ONLY case, because with no Card Services nothing is
             * ever published for any card. Without this sweep his log could not distinguish an
             * empty slot from a card the system cannot see, and that distinction is most of what
             * we are asking him for.
             * Devices 0..7 only: a CardBus card is device 0 on its secondary bus, and a few spare
             * device numbers cost nothing while a full 0..31 sweep is noise. */
            /* ★ 1.7: the bridge's own state, and a secondary bus number when the registry has none */
            if (oracleOK && haveBrBdf) {
                UInt32 cmd = 0, bar0 = 0;
                UInt32 secCfg = dump_bridge_config(brBus, brDev, &cmd, &bar0);
                dump_ti_regs(brBus, brDev);          /* ★ 2.0 */
                dump_socket_state(brAAPL, bar0, cmd);
                if (!haveSecBus && secCfg) {
                    secBus = secCfg; haveSecBus = 1;
                    say("");
                    say("  The registry had no bus-range, so the sweep below uses the secondary bus");
                    say("  number read from the bridge's own config space instead.");
                }
            }
            if (oracleOK && haveSecBus) {
                UInt32 d, f;
                say("");
                say("--- SLOT: raw sweep of the bridge's secondary bus ---");
                say("  This sees the card itself, whether or not Mac OS 9 published anything for it.");
                sayx("  sweeping bus", secBus);
                for (d = 0; d < 8; d++) {
                    for (f = 0; f < 8; f++) {
                        UInt32 id = cfg_read(secBus, d, f, 0x00);
                        if (id == 0xFFFFFFFFUL || id == 0) continue;
                        nRaw++;
                        sayx("  device", d);
                        sayx("    function", f);
                        sayx("    vendor/device", id);
                        say_class("    class-code", cfg_read(secBus, d, f, 0x08) >> 8);
                        if ((id & 0xFFFFUL) == NEC_VENDOR) nRawNec++;
                    }
                }
                if (!nRaw) say("  Nothing answered. The slot is genuinely empty or the card is unpowered.");
                else sayx("  functions that answered in total", nRaw);
            }
            (void)i;
        }
        (void)RegistryEntryIterateDispose(&it);
    }
    machineOK = haveBridge && oracleOK;
    say("");

    /* ---------------- 4. Does the card carry the USB 2.0 function we drive? ---------------- */
    if (machineOK && cardOK) {
        UInt32 fn;
        say("--- CARD: is the USB 2.0 function present? ---");
        say("  Mac OS 9 never publishes it, so this is a direct config-space sweep.");
        for (fn = 0; fn < 8; fn++) {
            UInt32 id = cfg_read(cardBus, cardDev, fn, 0x00);
            if (id == 0xFFFFFFFFUL || id == 0) continue;
            sayx("  function answered; config dword 0", id);
            if (id == NEC_EHCI_ID) necEhciFn = fn;
        }
        if (necEhciFn != 0xFFFFFFFFUL) sayx("  NEC USB 2.0 function found at function number", necEhciFn);
        else say("  No NEC USB 2.0 function answered. This card cannot be driven at high speed.");
        say("");
    }

    /* ---------------- 5. The two verdicts ---------------- */
    say("========================= VERDICT =========================");
    /* ★ GATE 1, reported separately because it is a different question from the config-cycle one and
     * has a different remedy. A machine can pass the config-space test and still have a permanently
     * dead slot, because the ROM decides on its own whether to attach a socket driver at all. */
    if (haveBridge) {
        if (driverBound)
            say("SOCKET:   BOUND - the ROM attached a socket driver to this bridge, so Card Services is running.");
        else {
            say("SOCKET:   NOT BOUND - the ROM did NOT attach a socket driver to this bridge.");
            say("          Mac OS 9 carries socket support for two CardBus controllers only,");
            say("          TI PCI1210 (pci104c,ac1a) and TI PCI1410 (pci104c,ac50). Card Services");
            say("          itself is loaded by the same rule, so on this machine the whole PC Card");
            say("          stack is absent, not merely idle. Every PC Card will appear dead.");
            say("          Please send this log: the 'compatible' line above is the exact data needed.");
        }
    }
    if (!haveBridge) {
        say("MACHINE:  NO - no CardBus slot is visible to Mac OS 9.");
    } else if (machineOK && usedCanonical) {
        say("MACHINE:  YES, WITH A PORT - raw config cycles work here, but only from the host bus");
        say("          base. The extension's own rule finds nothing on this machine, so it needs");
        say("          its base derivation changed. The hardware is not the obstacle.");
    } else if (machineOK && oracleOnBridge && nRaw) {
        say("MACHINE:  YES - the config-address pair is verified (type 0, on the bridge) AND a card");
        say("          answered a type-1 sweep of the slot's bus, so both cycle types work here.");
    } else if (machineOK && oracleOnBridge) {
        say("MACHINE:  YES, AS FAR AS AN EMPTY SLOT CAN SHOW - the config-address pair is verified");
        say("          by a type-0 read of the bridge. Nothing was in the slot, so the type-1 path");
        say("          the extension uses for a card was not exercised. Re-run with a card inserted");
        say("          to confirm the rest; any CardBus card will do, it need not be supported.");
    } else if (machineOK) {
        say("MACHINE:  YES - this Mac can reach CardBus config space the way the extension needs.");
    } else {
        say("MACHINE:  NO - the config-address pair could not be located or verified here.");
        say("          Both candidate bases were tried, with the cycle type matched to the subject's");
        say("          bus. A host bridge that is not UniNorth-compatible would give this result,");
        say("          but so would several less exotic things, so it is a finding to investigate");
        say("          and not a conclusion. Please send this log; it is exactly the data we lack.");
    }
    if (cardOK && necEhciFn != 0xFFFFFFFFUL)      say("CARD:     YES - NEC chipset with a USB 2.0 function. Supported.");
    else if (cardOK && machineOK)                 say("CARD:     NO - NEC chipset, but no USB 2.0 function answered.");
    else if (cardOK)                              say("CARD:     LIKELY - NEC chipset found; the USB 2.0 check needs a usable machine result.");
    else if (nFuncs)                              say("CARD:     NO - not an NEC chipset. The extension will ignore it, by design.");
    /* ⚠ "NONE" used to be printed whenever Mac OS 9 published nothing, which called a populated
     * slot empty on our own machine. The raw sweep separates the two, and they are different
     * findings: one is an empty slot, the other is a card the system cannot see. */
    else if (nRawNec >= 2)                        say("CARD:     NEC chipset present, but Mac OS 9 published nothing for it (raw sweep only).");
    /* ⚠ published-but-not-USB must be reported as WORKING, not as unpublished. A FireWire card is
     * the ordinary case and there is nothing wrong with it; this tool simply is not about it. */
    else if (nPublished) {
        say("CARD:     NOT A USB CARD - Mac OS 9 published it and this extension is not for it.");
        say("          The class codes listed above say what it is. If Mac OS 9 published it, the");
        say("          slot and the machine are working; whether the card itself works is a");
        say("          question for whichever driver owns that class, not for this tool.");
    }
    else if (nRaw)                                say("CARD:     PRESENT but UNPUBLISHED - a card answered the raw sweep and Mac OS 9 published nothing for it.");
    else if (haveSecBus && machineOK)             say("CARD:     NONE - nothing answered a raw sweep of the slot's bus, so it is genuinely empty.");
    else                                          say("CARD:     NONE PUBLISHED - Mac OS 9 published no card. The slot could not be swept to confirm.");
    say("===========================================================");
    say("");
    say("A log named 'CardBus Compatibility Log' has been written to your startup disk.");
    printf("\nPress any key to quit.\n");
    (void)getchar();
    if (gLog) (void)FSClose(gLog);
    return 0;
}
