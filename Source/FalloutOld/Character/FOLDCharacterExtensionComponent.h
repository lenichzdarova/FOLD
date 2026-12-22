#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FOLDAbilitySet.h"
#include "FOLDCharacterExtensionComponent.generated.h"

class UFOLDCharacterInstance;
class UFOLDAbilitySystemComponent;
class UCharacterTemplate;

UENUM(BlueprintType)
enum class EFOLDCharacterInitState : uint8
{
	Spawned,
	DataAvailable,
	InstanceInitialized,
	AbilitySystemInitialized,
	ComponentsInitialized,
	GameplayReady,
	Failed
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFOLDCharacterStateChanged, EFOLDCharacterInitState, NewState);

UCLASS()
class FALLOUTOLD_API UFOLDCharacterExtensionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category="Character")
	EFOLDCharacterInitState State = EFOLDCharacterInitState::Spawned;

	UPROPERTY(BlueprintReadOnly, Transient, Category="Character")
	TObjectPtr<UFOLDCharacterInstance> Instance;

	UPROPERTY(BlueprintAssignable, Category="Character")
	FFOLDCharacterStateChanged OnStateChanged;

	void Initialize(FGuid ID, TSoftObjectPtr<UCharacterTemplate> TemplateAsset, UFOLDAbilitySystemComponent& ASC);
	void GrantStartupAbilities();
	void CaptureState();
	void Shutdown();

private:
	void Transition(EFOLDCharacterInitState Next);
	TWeakObjectPtr<UFOLDAbilitySystemComponent> AbilitySystem;
	FFOLDGrantedAbilities Grants;
};
