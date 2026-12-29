#pragma once

#include "CoreMinimal.h"
#include "Character/FOLDFeatureComponent.h"
#include "Engine/DeveloperSettings.h"
#include "Entities/FOLDEntity.h"
#include "Mechanics/Interaction/FOLDInteraction.h"
#include "FOLDCharacterFeatures.generated.h"

class AFOLDCharacter;
class UFOLDAbilitySystemComponent;
class UFOLDInventory;
class UFOLDWeaponFragment;
class UFOLDCharacterFeatureComponent;

using FFOLDFeatureDependencies = TArray<TSubclassOf<UFOLDCharacterFeatureComponent>, TInlineAllocator<4>>;

// Recreated from the definition on every avatar. Persistent state belongs to the instance.
UCLASS(Abstract, Blueprintable, ClassGroup=(FOLD))
class FALLOUTOLD_API UFOLDCharacterFeatureComponent : public UFOLDFeatureComponent
{
	GENERATED_BODY()

public:
	virtual FName GetFeatureName() const override { return GetClass()->GetFName(); }
	virtual bool CanChangeInitState(UGameFrameworkComponentManager* Manager, FGameplayTag CurrentState,
		FGameplayTag DesiredState) const override;

	// Read from class defaults. Native requirements still apply to Blueprint specializations.
	virtual void GatherDependencies(FFOLDFeatureDependencies& Out) const { Out.Append(RequiredFeatures); }

	UPROPERTY(EditDefaultsOnly, Category="Features", meta=(AllowAbstract="false"))
	TArray<TSubclassOf<UFOLDCharacterFeatureComponent>> RequiredFeatures;

protected:
	virtual void OnRegister() override;
	virtual void OnUnregister() override;
};

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="FOLD Character Features"))
class FALLOUTOLD_API UFOLDCharacterFeatureSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Used only when the character has no explicit features fragment.
	UPROPERTY(Config, EditAnywhere, Category="Features", meta=(AllowAbstract="false"))
	TArray<TSubclassOf<UFOLDCharacterFeatureComponent>> DefaultComponents;
};

UCLASS(meta=(DisplayName="Character features"))
class FALLOUTOLD_API UFOLDCharacterFeaturesFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	// An explicit empty list opts out of all optional components.
	UPROPERTY(EditDefaultsOnly, Category="Features", meta=(AllowAbstract="false"))
	TArray<TSubclassOf<UFOLDCharacterFeatureComponent>> Components;

	static bool Validate(const UFOLDEntityDefinition* Definition, FString& Error);
	static bool Install(AFOLDCharacter& Actor);
	static bool HasFeature(const AActor& Actor, TSubclassOf<UFOLDCharacterFeatureComponent> Feature);
	static bool Includes(const UFOLDEntityDefinition& Definition, TSubclassOf<UFOLDCharacterFeatureComponent> Feature);
	static bool Supports(const UFOLDCharacterInstance& Character, TSubclassOf<UFOLDCharacterFeatureComponent> Feature);
};

UCLASS(meta=(DisplayName="Dialogue participant"))
class FALLOUTOLD_API UFOLDDialogueParticipantComponent : public UFOLDCharacterFeatureComponent, public IFOLDInteractionTarget
{
	GENERATED_BODY()

public:
	virtual TArray<FFOLDInteractionOption> GatherInteractionOptions_Implementation(
		const FFOLDInteractionQuery& Query) const override;
};

UCLASS(meta=(DisplayName="Barter"))
class FALLOUTOLD_API UFOLDBarterComponent : public UFOLDCharacterFeatureComponent, public IFOLDInteractionTarget
{
	GENERATED_BODY()

public:
	virtual TArray<FFOLDInteractionOption> GatherInteractionOptions_Implementation(
		const FFOLDInteractionQuery& Query) const override;
};

UCLASS(meta=(DisplayName="Equipment user"))
class FALLOUTOLD_API UFOLDEquipmentUserComponent : public UFOLDCharacterFeatureComponent
{
	GENERATED_BODY()

public:
	void Bind(UFOLDInventory& Inventory, UFOLDAbilitySystemComponent& Abilities);
	void Unbind();

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	TWeakObjectPtr<UFOLDInventory> BoundInventory;
};

UCLASS(meta=(DisplayName="Weapon user"))
class FALLOUTOLD_API UFOLDWeaponUserComponent : public UFOLDCharacterFeatureComponent
{
	GENERATED_BODY()

public:
	virtual void GatherDependencies(FFOLDFeatureDependencies& Out) const override;
	static const UFOLDWeaponFragment* ActiveWeapon(const AFOLDCharacter& Actor);
};
