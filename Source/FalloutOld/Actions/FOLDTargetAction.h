#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "Contracts/FOLDActionResult.h"
#include "FOLDTargetAction.generated.h"

class AFOLDCharacter;
struct FFOLDActionPreview;
struct FFOLDActionRequest;

UENUM()
enum class EFOLDTargetOperation : uint8
{
	Unlock, UseOn, FirstAid, Surgery, Transfer, Drop, Pickup
};

USTRUCT()
struct FALLOUTOLD_API FFOLDTargetRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	FGameplayTag Action;

	UPROPERTY(EditAnywhere)
	EFOLDTargetOperation Operation = EFOLDTargetOperation::Unlock;

	UPROPERTY(EditAnywhere)
	FString Title;

	UPROPERTY(EditAnywhere)
	FName Icon;

	UPROPERTY(EditAnywhere, meta=(ClampMin="1"))
	float Range = 160.f;

	UPROPERTY(EditAnywhere)
	bool bInCombat = false;

	UPROPERTY(EditAnywhere, meta=(ClampMin="0"))
	int32 AP = 0;

	UPROPERTY(EditAnywhere)
	int32 Minutes = 0;

	UPROPERTY(EditAnywhere)
	int32 Bonus = 0;

	UPROPERTY(EditAnywhere)
	int32 RestoreHP = 0;

	UPROPERTY(EditAnywhere)
	int32 Limit = 0;

	UPROPERTY(EditAnywhere)
	int32 Interval = 0;

	bool IsMedical() const { return Operation == EFOLDTargetOperation::FirstAid || Operation == EFOLDTargetOperation::Surgery; }
	bool Supports(AActor* Target) const;
	EFOLDActionResult Check(AFOLDCharacter& Actor, const FFOLDActionRequest& Request, FFOLDActionPreview& View) const;
	EFOLDActionResult Apply(AFOLDCharacter& Actor, const FFOLDActionRequest& Request, const FFOLDActionPreview& View) const;
};

UCLASS(Config=Game, DefaultConfig)
class FALLOUTOLD_API UFOLDTargetSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, Category="Actions")
	TArray<FFOLDTargetRule> Skills;

	UPROPERTY(Config, EditAnywhere, Category="Actions")
	FFOLDTargetRule UseOn;

	UPROPERTY(Config, EditAnywhere, Category="Actions")
	FFOLDTargetRule Give;

	UPROPERTY(Config, EditAnywhere, Category="Actions")
	FFOLDTargetRule Drop;

	UPROPERTY(Config, EditAnywhere, Category="Actions")
	FFOLDTargetRule Pickup;

	static const FFOLDTargetRule* Find(FGameplayTag Tag);
};
