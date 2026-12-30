#pragma once

#include "Misc/Guid.h"

namespace FOLDNightShift
{
	// Existing save history is keyed by reply GUID, never by display order or localized text.
	inline const FGuid AcceptID(0x611793ea, 0x4a0e6a3b, 0x3950ff9d, 0xa3020238);
	inline const FGuid DeliveryID(0xeb636434, 0x4d53d0db, 0x5563fb80, 0x34c64716);
	inline const FGuid NewsID(0x290a52ce, 0x4ed88f3b, 0xd858d3a6, 0x36fd8442);
	inline const FGuid GoodbyeID(0x29349047, 0x414a84ae, 0x8992c29c, 0x5157f085);
	inline const FGuid ReliefID(0x4dbd64a1, 0x4a0e11bd, 0x3c5ab3af, 0xf0e9ffa0);
}
