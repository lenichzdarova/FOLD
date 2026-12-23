#pragma once

#include "CoreMinimal.h"
#include "Rules/FOLDCondition.h"

class UFOLDCharacterInstance;
class UGameInstance;
struct FFOLDWorldState;

// Stack-only, for one synchronous evaluation. Never reuse across movement, callbacks or commits.
class FALLOUTOLD_API FFOLDRuleScope
{
public:
	explicit FFOLDRuleScope(const UFOLDCharacterInstance* Subject, const UFOLDCharacterInstance* Other = nullptr);
	static FFOLDRuleScope ForTarget(const UFOLDCharacterInstance* Subject, AActor* Target);
	static FFOLDRuleScope ForActors(AActor* Instigator, AActor* Target);
	static FFOLDRuleScope ForWorld(const FFOLDWorldState& State, const UFOLDCharacterInstance* Subject,
		UGameInstance* Game = nullptr);

	const FFOLDRuleContext& Snapshot();
	bool Meets(const FFOLDCondition& Condition);

private:
	void Capture(FFOLDRuleContext& Out) const;

	const UFOLDCharacterInstance* Hero = nullptr;
	const UFOLDCharacterInstance* NPC = nullptr;
	AActor* SourceActor = nullptr;
	AActor* TargetActor = nullptr;
	UGameInstance* Instance = nullptr;
	const FFOLDWorldState* WorldState = nullptr;
	TOptional<FFOLDRuleContext> Cached;
};
