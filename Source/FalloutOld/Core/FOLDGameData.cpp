#include "Core/FOLDGameData.h"

#include "Misc/PackageName.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

bool UFOLDGameData::ValidateConfiguration(FString& OutError) const
{
	OutError.Reset();
	if (!DefaultExperience.ToSoftObjectPath().IsValid() || !NewGameMap.ToSoftObjectPath().IsValid())
	{
		OutError = TEXT("GameData requires a default experience and a new game map");
		return false;
	}
	for (const auto& Pair : MapExperiences)
	{
		if (!FPackageName::IsValidLongPackageName(Pair.Key.ToString()) || !Pair.Value.ToSoftObjectPath().IsValid())
		{
			OutError = FString::Printf(TEXT("Invalid map binding for %s"), *Pair.Key.ToString());
			return false;
		}
	}
	return true;
}

#if WITH_EDITOR
EDataValidationResult UFOLDGameData::IsDataValid(FDataValidationContext& Context) const
{
	const auto Result = Super::IsDataValid(Context);
	FString Error;
	if (!ValidateConfiguration(Error))
	{
		Context.AddError(FText::FromString(Error));
		return EDataValidationResult::Invalid;
	}
	return CombineDataValidationResults(Result, EDataValidationResult::Valid);
}
#endif
