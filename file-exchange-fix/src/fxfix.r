/* fxfix.r -- File Exchange Fix, packed: both halves of the code, the version, the description and the icon. build.sh puts the pieces beside it. */
#include "Retro68.r"
#include "Types.r"          /* 'vers' */
#include "Balloons.r"       /* 'hfdr' */
#include "fxfix_ver.h"
#include "fxfix_icon.r"     /* at -16455. The Finder flag that belongs to it is build.sh's (set-custom-icon.py) */

type 'INIT' {
	RETRO68_CODE_TYPE
};

/* the 68K half, which Mac OS runs at start-up, and the PowerPC half, which that one loads */
resource 'INIT' (128, locked) {
	dontBreakAtEntry, $$read("fxfix_init.flt");
};
data 'PPC ' (128) {
	$$read("fxfix_resident.pef")
};

/* the number alone, in all three forms (scripts/check-vers.py) */
resource 'vers' (1) {
	FX_VERS_MAJOR, FX_VERS_MINOR, FX_VERS_STAGE, FX_VERS_REV, verUS, FX_VERSION, FX_VERSION
};

/* what Extensions Manager says under "Show Item Information" (scripts/check-desc.py): 255 characters at most, lines end with \r */
resource 'hfdr' (-5696, purgeable) {
	HelpMgrVersion, hmDefaultOptions, 0, 0,
	{
		HMStringItem {
			FX_NAME "\r\rRepairs a fault in Apple's File Exchange that can damage files on a PC-format (FAT32) disk "
			"as soon as the disk is plugged in. It works for disks in every port of this Mac."
		}
	}
};
