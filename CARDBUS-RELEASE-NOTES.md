# USB 2.0 on a CardBus card, for the PowerBook G4

This adds USB 2.0 (EHCI) support to a Titanium PowerBook G4 running Mac OS 9, using a NEC-chipset
CardBus USB 2.0 card. It is the same driver as the desktop releases, hosted differently.

**It is one file, and it does not touch your ROM.** Install `CardBus_EHCI_Ext.bin` in the Extensions
folder and restart. Nothing is written to the PowerBook's firmware, because the card is configured at
runtime instead.

## Why this needed doing at all

Mac OS 9's Card Services publishes the two USB 1.1 functions of a NEC CardBus card and never publishes
its USB 2.0 function, so Mac OS 9 cannot see the high speed controller no matter what driver you install.
A synthesised Name Registry node does not help either: the Expansion Manager rejects it. So the extension
configures that function itself, by raw PCI configuration cycles, and hands the finished controller to the
driver through a Gestalt selector.

## What works

* USB 2.0 mass storage, about **6.6 MB/s** sequential read on the test stick, against roughly 1 MB/s for
  the same drive on USB 1.1.
* **Both ports** on the card.
* A **low speed device**, such as a mouse, working on one port while a drive runs at high speed on the
  other.
* **Hot plug** of drives, and of the card itself, in both directions.
* **Sleep and wake**, including with a volume mounted.
* **Rude removal.** Pulling the card without ejecting puts the volume away and reports "the device for
  disk was unexpectedly disconnected", the same as an on board port.
* Booting with the card and a drive already inserted.

## What you need

A **NEC-chipset** CardBus USB 2.0 card. The card's chipset matters, and only NEC is supported: the work
this extension does is specific to that controller. Cards built on other chipsets are checked and left
alone, and they do not work under Mac OS 9 with or without this extension, which is a limitation of
Mac OS 9 rather than of the driver.

## Known limits

* Cards other than NEC are ignored, by design. **Two of the three cards we tested are not NEC, and
  both upset Mac OS 9 on their own**: one froze the desktop on insertion and again at the startup
  screen, the other crashed the File Sharing Extension. Both did this **with this extension removed
  entirely**, so it is Mac OS 9's Card Services rather than the driver. Do not leave an unsupported
  card in the slot. `CardBusCompat` will tell you what a card is, but it cannot protect you from
  inserting one: the card above crashed the machine three different ways and never stayed up long
  enough to be examined. Insert an unknown card with nothing important open.
* The driver runs in polled mode. Real interrupts are available on this hardware and were tried, but the
  transfer engine stalls under them, so that work is unfinished and polled is what ships.
* The driver writes one line to `EHCIUIM_init.log` at startup, naming its version. That single line is the
  whole of its output. If the file is missing, the driver did not come up.
