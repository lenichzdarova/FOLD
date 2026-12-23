#pragma once

#include "GameplayAbilities/Abilities/FOLDGameplayAbility.h"
#include "FOLDInteractionAbilities.generated.h"

class ADoorBase;
class AFOLDCharacter;

UCLASS()
class FALLOUTOLD_API UFOLDTalkInteraction : public UFOLDGameplayAbility
{
	GENERATED_BODY()

protected:
	virtual bool PrepareExecution(const FGameplayEventData* Event) override;
	virtual void ExecuteAbility() override;

private:
	TWeakObjectPtr<AFOLDCharacter> Target;
};

UCLASS()
class FALLOUTOLD_API UFOLDUseInteraction : public UFOLDGameplayAbility
{
	GENERATED_BODY()

public:
	UFOLDUseInteraction();

protected:
	virtual bool PrepareExecution(const FGameplayEventData* Event) override;
	virtual void ExecuteAbility() override;

private:
	TWeakObjectPtr<AActor> Target;
};

UCLASS()
class FALLOUTOLD_API UFOLDInspectInteraction : public UFOLDGameplayAbility
{
	GENERATED_BODY()

public:
	UFOLDInspectInteraction();

protected:
	virtual bool PrepareExecution(const FGameplayEventData* Event) override;
	virtual void ExecuteAbility() override;

private:
	FText Message;
};

UCLASS()
class FALLOUTOLD_API UFOLDDoorInteraction : public UFOLDGameplayAbility
{
	GENERATED_BODY()

protected:
	virtual bool PrepareExecution(const FGameplayEventData* Event) override;
	virtual void ExecuteAbility() override;

private:
	bool bOpen = false;
};
