#pragma once

#include "CoreMinimal.h"
#include "Character/FOLDFeatureComponent.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "FOLDCharacterExtensionComponent.generated.h"

class UFOLDCharacterInstance;
class UFOLDAbilitySystemComponent;
class UFOLDCharacterDefinition;

UCLASS()
class FALLOUTOLD_API UFOLDCharacterExtensionComponent : public UFOLDFeatureComponent
{
	GENERATED_BODY()

public:
	static const FName FeatureName;
	virtual FName GetFeatureName() const override { return FeatureName; }
	virtual bool CanChangeInitState(UGameFrameworkComponentManager* Manager, FGameplayTag CurrentState,
		FGameplayTag DesiredState) const override;
	virtual void HandleChangeInitState(UGameFrameworkComponentManager* Manager, FGameplayTag CurrentState,
		FGameplayTag DesiredState) override;

	UPROPERTY(BlueprintReadOnly, Transient, Category="Character")
	TObjectPtr<UFOLDCharacterInstance> Instance;

	void Initialize(FGuid ID, TSoftObjectPtr<UFOLDCharacterDefinition> TemplateAsset, UFOLDAbilitySystemComponent& ASC);
	void FinalizeStartup();
	void CaptureState();
	void Shutdown();

private:
	void UpdateModeTag(FGameplayTag NewTag);
	FGameplayTag AppliedModeTag;

	TWeakObjectPtr<UFOLDAbilitySystemComponent> AbilitySystem;
	FFOLDGrantedAbilities Grants;
	bool bActorStarted = false;
};
