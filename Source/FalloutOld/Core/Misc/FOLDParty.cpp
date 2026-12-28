#include "Core/Misc/FOLDParty.h"

void UFOLDParty::BindPlayer(FGuid ID)
{
	if (!ID.IsValid() || PlayerID == ID) return;
	Members.Remove(PlayerID);
	Members.Remove(ID);
	PlayerID = ID;
	Members.Insert(ID, 0);
	Changed.Broadcast();
}

bool UFOLDParty::CanChangeCompanion(FGuid ID, bool bRecruit, int32 Limit) const
{
	if (!PlayerID.IsValid() || !ID.IsValid() || ID == PlayerID) return false;
	if (bRecruit) return !Members.Contains(ID) && Members.Num() - 1 < Limit;
	return Members.Contains(ID);
}

void UFOLDParty::AddMember(FGuid ID)
{
	if (!ID.IsValid() || Members.Contains(ID)) return;
	Members.Add(ID);
	Changed.Broadcast();
}

void UFOLDParty::RemoveMember(FGuid ID)
{
	if (ID != PlayerID && Members.Remove(ID)) Changed.Broadcast();
}
