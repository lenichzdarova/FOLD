#include "GameplayActors/FOLDActor.h"

AFOLDActor::AFOLDActor()
{
	PrimaryActorTick.bCanEverTick = false;
	AbilitySystemComponent = CreateDefaultSubobject<UFOLDAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	IDComponent = CreateDefaultSubobject<UFOLDIdentityComponent>(TEXT("IDComponent"));
}

void AFOLDActor::BeginPlay()
{
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	Super::BeginPlay();
}

UAbilitySystemComponent* AFOLDActor::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AFOLDActor::PostLoadInit_Implementation()
{
	IStorableObject::PostLoadInit_Implementation();
	TArray<UActorComponent*> Components;
	GetComponents( Components);
	for (const auto Component : Components)
	{
		if (Component->Implements<UStorableObject>())
		{
			IStorableObject::Execute_PostLoadInit(Component);
		}
	}
}
