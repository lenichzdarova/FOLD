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
	Unlock, UseOn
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

	static const FFOLDTargetRule* Find(FGameplayTag Tag);
};
