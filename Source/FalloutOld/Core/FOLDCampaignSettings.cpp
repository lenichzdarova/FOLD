#include "Core/FOLDCampaignSettings.h"

#include "Misc/ConfigCacheIni.h"

void UFOLDCampaignSettings::PostInitProperties()
{
	Super::PostInitProperties();
	if (!HasAnyFlags(RF_ClassDefaultObject) || !GConfig) return;

	// Existing projects can keep their previous INI overrides until they edit the new settings.
	const TCHAR* Legacy = TEXT("/Script/FalloutOld.FOLDCommunity");
	const FString Section = GetClass()->GetPathName();
	FString Value;
	if (!GConfig->GetString(*Section, TEXT("SecondsPerMinute"), Value, GGameIni))
		GConfig->GetFloat(Legacy, TEXT("SecondsPerMinute"), SecondsPerMinute, GGameIni);
	if (!GConfig->GetString(*Section, TEXT("TheftPenalty"), Value, GGameIni))
		GConfig->GetInt(Legacy, TEXT("TheftPenalty"), TheftPenalty, GGameIni);
}
