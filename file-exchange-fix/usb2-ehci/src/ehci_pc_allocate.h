/*
 * ehci_pc_allocate.h -- what the extension tells the driver about PC disks (rom33b, 2026-12-30).
 *
 * One definition for both sides, like ehci_cardbus_handover.h. The extension answers the File Manager's Allocate call in File
 * Exchange's place, because File Exchange's own answer damages disks: resident/pc_allocate.h says how. When that is in place
 * the extension publishes this selector, and only then does the driver hand a PC disk to Mac OS. So an old extension next to a new Mac OS
 * ROM means a notice instead of a damaged disk.
 * ⚠ Asked when a disk is plugged in. A Mac OS disk that is erased as a PC disk on such a Mac is there already, and stays: empty, and as
 * well off as in one of Apple's own ports. The notice comes when it is plugged in the next time.
 */
#ifndef EHCI_PC_ALLOCATE_H
#define EHCI_PC_ALLOCATE_H

#define EHCI_PC_GESTALT   'Epca'         /* Gestalt selector the extension publishes */
#define EHCI_PC_VERSION   1              /* its answer, or more */

/* The driver's word for "a PC disk, and no such extension": fsmBadFSDVersionErr, which nothing else in this project uses. */
#define kPCOldExtensionErr  (-436)

#endif
