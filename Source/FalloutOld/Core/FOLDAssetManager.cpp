#include "Core/FOLDAssetManager.h"

#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/FOLDGameData.h"
#include "Kismet/GameplayStatics.h"

bool UFOLDAssetManager::SelectExperience(const UFOLDGameData& Data, FName MapPackage, const FString& Options,
	TSoftObjectPtr<UFOLDExperienceDefinition>& OutExperience, FString& OutError,
	const TSoftObjectPtr<UFOLDExperienceDefinition>& WorldOverride) const
{
	OutError.Reset();
	OutExperience.Reset();
	if (UGameplayStatics::HasOption(Options, TEXT("Experience")))
	{
		// URL overrides may only name registered experience assets, never arbitrary object paths.
		const FString Name = UGameplayStatics::ParseOption(Options, TEXT("Experience"));
		if (!Name.IsEmpty() && Name.Len() < NAME_SIZE)
		{
			const FPrimaryAssetType Type(UFOLDExperienceDefinition::StaticClass()->GetFName());
			OutExperience = TSoftObjectPtr<UFOLDExperienceDefinition>(GetPrimaryAssetPath(FPrimaryAssetId(Type, FName(*Name))));
		}
		if (OutExperience.IsNull())
		{
			OutError = FString::Printf(TEXT("Unknown experience '%s'"), *Name);
			return false;
		}
	}
	else if (!WorldOverride.IsNull())
	{
		OutExperience = WorldOverride;
	}
	else if (const auto* Override = Data.MapExperiences.Find(MapPackage))
	{
		OutExperience = *Override;
		if (OutExperience.IsNull())
		{
			OutError = FString::Printf(TEXT("Empty experience override for %s"), *MapPackage.ToString());
			return false;
		}
	}
	else
	{
		OutExperience = Data.DefaultExperience;
	}

	return true;
}
