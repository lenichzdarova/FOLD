#include "Core/FOLDAssetManager.h"

#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/FOLDGameData.h"
#include "Kismet/GameplayStatics.h"

const UFOLDGameData* UFOLDAssetManager::LoadGameData(FString& OutError) const
{
	OutError.Reset();
	if (GameDataAsset.IsNull()) return GetDefault<UFOLDGameData>();
	const auto* Data = GameDataAsset.LoadSynchronous();
	if (!Data) OutError = FString::Printf(TEXT("Cannot load game data %s"), *GameDataAsset.ToString());
	return Data;
}

const UFOLDExperienceDefinition* UFOLDAssetManager::LoadExperience(const UFOLDGameData& Data, FName MapPackage,
	const FString& Options, FString& OutError) const
{
	OutError.Reset();
	TSoftObjectPtr<UFOLDExperienceDefinition> Selected;
	if (UGameplayStatics::HasOption(Options, TEXT("Experience")))
	{
		// URL overrides may only name registered experience assets, never arbitrary object paths.
		const FString Name = UGameplayStatics::ParseOption(Options, TEXT("Experience"));
		if (!Name.IsEmpty() && Name.Len() < NAME_SIZE)
		{
			const FPrimaryAssetType Type(UFOLDExperienceDefinition::StaticClass()->GetFName());
			Selected = TSoftObjectPtr<UFOLDExperienceDefinition>(GetPrimaryAssetPath(FPrimaryAssetId(Type, FName(*Name))));
		}
		if (Selected.IsNull())
		{
			OutError = FString::Printf(TEXT("Unknown experience '%s'"), *Name);
			return nullptr;
		}
	}
	else if (const auto* Override = Data.MapExperiences.Find(MapPackage))
	{
		Selected = *Override;
		if (Selected.IsNull())
		{
			OutError = FString::Printf(TEXT("Empty experience override for %s"), *MapPackage.ToString());
			return nullptr;
		}
	}
	else
	{
		Selected = Data.DefaultExperience;
		if (Selected.IsNull()) return GetDefault<UFOLDExperienceDefinition>();
	}

	const auto* Experience = Selected.LoadSynchronous();
	if (!Experience) OutError = FString::Printf(TEXT("Cannot load experience %s"), *Selected.ToString());
	return Experience;
}
