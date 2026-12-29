#pragma once

#include "CoreMinimal.h"
#include "FOLDCombatLog.generated.h"

UENUM(BlueprintType, meta=(ScriptName="FOLDCombatEventKind"))
enum class EFOLDCombatEvent : uint8 { Turn, Hit, Miss, Reload, Use, Switch, Join, End, Death, Skip, Equip };

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDCombatEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Combat")
	EFOLDCombatEvent Kind = EFOLDCombatEvent::Turn;

	UPROPERTY(BlueprintReadOnly, Category="Combat")
	int32 Round = 0;

	UPROPERTY(BlueprintReadOnly, Category="Combat")
	FString Source;

	UPROPERTY(BlueprintReadOnly, Category="Combat")
	FString Target;

	UPROPERTY(BlueprintReadOnly, Category="Combat")
	int32 Amount = 0;

	UPROPERTY(BlueprintReadOnly, Category="Combat")
	bool bCritical = false;
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDCombatLog : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category="Combat")
	TArray<FFOLDCombatEvent> History;

	void Record(const FFOLDCombatEvent& Event);
};
