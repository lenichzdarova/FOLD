#include "PlayerParty.h"

void UPlayerParty::BindPlayer(FGuid ID)
{
	if (!ID.IsValid() || PlayerID == ID) return;
	Members.Remove(PlayerID);
	Members.Remove(ID);
	PlayerID = ID;
	Members.Insert(ID, 0);
	Changed.Broadcast();
}

void UPlayerParty::AddMember(FGuid ID)
{
	if (!ID.IsValid() || Members.Contains(ID)) return;
	Members.Add(ID);
	Changed.Broadcast();
}

void UPlayerParty::RemoveMember(FGuid ID)
{
	if (ID != PlayerID && Members.Remove(ID)) Changed.Broadcast();
}
