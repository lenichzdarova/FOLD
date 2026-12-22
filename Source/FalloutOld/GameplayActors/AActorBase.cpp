// Fill out your copyright notice in the Description page of Project Settings.


#include "AActorBase.h"


// Sets default values
AActorBase::AActorBase()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	AbilitySystemComponent = CreateDefaultSubobject<UFOLDAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	IDComponent = CreateDefaultSubobject<UIDComponent>(TEXT("IDComponent"));
}

// Called when the game starts or when spawned
void AActorBase::BeginPlay()
{
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	Super::BeginPlay();
}

// Called every frame
void AActorBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

UAbilitySystemComponent* AActorBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AActorBase::PostLoadInit_Implementation()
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
