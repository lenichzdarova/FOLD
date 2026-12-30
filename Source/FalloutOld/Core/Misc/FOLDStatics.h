#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/Misc/FOLDParty.h"
#include "FOLDStatics.generated.h"

class AFOLDCharacter;

UCLASS()
class FALLOUTOLD_API UFOLDStatics : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static FName GetMapPackage(const UWorld& World);
	static FName GetMapPackage(const TSoftObjectPtr<UWorld>& Map);

	UFUNCTION(BlueprintCallable)
	static AActor* GetPlayerCharacter(UObject* WorldContext);
	static UFOLDParty* GetPlayerParty(UObject* WorldContext);
	static AFOLDCharacter* PartyActor(UObject* Context, FGuid ID);
	static bool CanLead(const AFOLDCharacter* Actor);
	static void RefreshAvailability(UWorld& World);
};
