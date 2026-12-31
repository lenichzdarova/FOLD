#pragma once

#include "CoreMinimal.h"
#include "Dialogue/FOLDDialogueSession.h"
#include "Engine/EngineTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "FOLDDialogueSubsystem.generated.h"

class AFOLDCharacter;
class UFOLDDialogueScreen;
struct FFOLDDialogueBridge;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFOLDTradeRequested, AFOLDCharacter*, Customer, AFOLDCharacter*, Vendor);

UCLASS()
class FALLOUTOLD_API UFOLDDialogueSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
#if WITH_EDITORONLY_DATA
	// Scoped to this play world. Never alter the NPC definition shared with the editor.
	UPROPERTY(Transient)
	TMap<TObjectPtr<UFOLDDialogueDefinition>, TObjectPtr<UFOLDDialogueDefinition>> PreviewOverrides;
#endif

	static bool IsTalking(const UWorld* World);
	bool CanTalk(AFOLDCharacter* Player, AFOLDCharacter* Target) const;
	bool Start(AFOLDCharacter* Player, AFOLDCharacter* Target);
	void Choose(FFOLDChoiceToken Token);
	void Close();
	AFOLDCharacter* Speaker() const;
	bool IsPair(const AFOLDCharacter* Player, const AFOLDCharacter* Provider) const;
	void OnScreenDeactivated(const UFOLDDialogueScreen* Deactivated);

	UPROPERTY(BlueprintAssignable, Category="Dialogue")
	FFOLDTradeRequested OnTradeRequested;

	virtual void Deinitialize() override;

private:
	const UFOLDDialogueFragment* FindOfferSource(AFOLDCharacter* Player, AFOLDCharacter* Target) const;
	UFOLDDialogueDefinition* Select(const UFOLDDialogueFragment& Fragment, const FFOLDRuleContext& Context) const;
	bool ApplyTransition(FFOLDDialogueSession&& Candidate, FFOLDDialogueBridge& Bridge,
		const FFOLDRuleContext& Before, const FFOLDRulePlan& Plan);
	bool StartCombat(const FFOLDDialogueNode& ExitNode, FFOLDDialogueBridge& Bridge,
		const FFOLDRuleContext& Before, const FFOLDRulePlan& Plan);
	void Show(const FFOLDRuleContext& Context, const FText& Notice = FText::GetEmpty());

	UFUNCTION()
	void OnDeath(bool bDead);

	UFUNCTION()
	void OnParticipantEnd(AActor* Actor, EEndPlayReason::Type Reason);

	UPROPERTY(Transient)
	TObjectPtr<UFOLDDialogueDefinition> Definition;

	UPROPERTY(Transient)
	TObjectPtr<UFOLDDialogueScreen> Screen;

	TWeakObjectPtr<AFOLDCharacter> Hero;
	TWeakObjectPtr<AFOLDCharacter> NPC;
	FFOLDDialogueSession Session;
	FGameplayTagContainer Local;
	bool bBusy = false;
};
