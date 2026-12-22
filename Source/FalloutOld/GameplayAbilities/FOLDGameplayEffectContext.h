#pragma once

#include "CoreMinimal.h"
#include "Engine/HitResult.h"
#include "GameplayEffectTypes.h"
#include "FOLDGameplayEffectContext.generated.h"

// Local campaign metadata survives destruction of the source actor.
USTRUCT()
struct FALLOUTOLD_API FFOLDGameplayEffectContext : public FGameplayEffectContext
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid SourceID;

	UPROPERTY()
	FGuid ActionID;

	virtual UScriptStruct* GetScriptStruct() const override { return StaticStruct(); }
	virtual FFOLDGameplayEffectContext* Duplicate() const override
	{
		auto* Copy = new FFOLDGameplayEffectContext(*this);
		if (const auto* Hit = GetHitResult()) Copy->AddHitResult(*Hit, true);
		return Copy;
	}
};
