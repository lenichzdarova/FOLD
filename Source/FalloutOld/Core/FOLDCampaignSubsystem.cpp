#include "Core/FOLDCampaignSubsystem.h"

#include "Core/Misc/FOLDParty.h"

void UFOLDCampaignSubsystem::EnsureStarted()
{
	if (CampaignID.IsValid()) return;
	CampaignID = FGuid::NewGuid();
	PlayerParty = NewObject<UFOLDParty>(this);
}
