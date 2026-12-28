#include "GameplayActors/Doors/DoorBase.h"

#include "Core/FOLDGameplayTags.h"
#include "GameplayAbilities/Abilities/FOLDInteractionAbilities.h"

ADoorBase::ADoorBase()
{
	InteractableComponent = CreateDefaultSubobject<UInteractableActorComponent>(TEXT("Interactable component"));
}

void ADoorBase::BeginPlay()
{
	Super::BeginPlay();
	SetDoorState(bIsOpened);
	if (!AbilitySystemComponent->FindAbilitySpecFromClass(UFOLDDoorInteraction::StaticClass()))
	{
		AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(UFOLDDoorInteraction::StaticClass(), 1));
	}
}

TArray<FFOLDInteractionOption> ADoorBase::GatherInteractionOptions_Implementation(
	const FFOLDInteractionQuery& Query) const
{
	TArray<FFOLDInteractionOption> Options;
	if (!IsMoving() && (bIsOpened || CanOpen(Query.Interactor)))
	{
		auto& Toggle = Options.AddDefaulted_GetRef();
		Toggle.Action = bIsOpened ? FOLDTags::CloseDoor.GetTag() : FOLDTags::OpenDoor.GetTag();
		Toggle.Cursor = InteractableComponent->InteractionContextTag.IsValid()
			? InteractableComponent->InteractionContextTag : FOLDTags::OpenDoor.GetTag();
		Toggle.Label = bIsOpened ? NSLOCTEXT("FOLD", "Close", "Закрыть") : NSLOCTEXT("FOLD", "Open", "Открыть");
		Toggle.Priority = 100;
		Toggle.Executor = EFOLDInteractionExecutor::Target;
		Toggle.Ability = UFOLDDoorInteraction::StaticClass();
	}
	auto& Inspect = Options.AddDefaulted_GetRef();
	Inspect.Action = FOLDTags::Inspect;
	Inspect.Cursor = FOLDTags::Inspect;
	Inspect.Label = NSLOCTEXT("FOLD", "Inspect", "Осмотреть");
	Inspect.Range = 1200.f;
	Inspect.Ability = UFOLDInspectInteraction::StaticClass();
	return Options;
}

void ADoorBase::Open()
{
	Animate(true);
}

void ADoorBase::Close()
{
	Animate(false);
}

void ADoorBase::Animate(bool bOpened)
{
	if (IsMoving() || bIsOpened == bOpened) return;
	TInlineComponentArray<UDoorBehaviourComponentBase*> Behaviours(this);
	for (auto* Behaviour : Behaviours)
	{
		if (Behaviour->GetEvaluationTime() > 0.f &&
			(!Longest || Longest->GetEvaluationTime() < Behaviour->GetEvaluationTime())) Longest = Behaviour;
	}
	bIsOpened = bOpened;
	if (Longest) Longest->OnEvaluationComplete.AddUniqueDynamic(this, &ADoorBase::OnEvaluationCompleted);
	for (auto* Behaviour : Behaviours)
	{
		if (bOpened) Behaviour->StartOpen();
		else Behaviour->StartClose();
	}
}

void ADoorBase::SetDoorState(bool bOpened)
{
	OnEvaluationCompleted();
	bIsOpened = bOpened;
	TInlineComponentArray<UDoorBehaviourComponentBase*> Behaviours(this);
	for (auto* Behaviour : Behaviours) Behaviour->SetCurrentState(bOpened);
}

void ADoorBase::OnEvaluationCompleted()
{
	if (IsValid(Longest)) Longest->OnEvaluationComplete.RemoveAll(this);
	Longest = nullptr;
}

void ADoorBase::PostLoadInit_Implementation()
{
	if (HasActorBegunPlay()) SetDoorState(bIsOpened);
	Super::PostLoadInit_Implementation();
}

void ADoorBase::Interact_Implementation(const AActor* InInstigator)
{
	if (bIsOpened || CanOpen(InInstigator)) Animate(!bIsOpened);
}
