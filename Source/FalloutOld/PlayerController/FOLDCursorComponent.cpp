#include "PlayerController/FOLDCursorComponent.h"

#include "Character/FOLDHeroComponent.h"
#include "UI/FOLDPresentation.h"
#include "PlayerController/CursorController.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "GameFramework/PlayerController.h"

UFOLDCursorComponent::UFOLDCursorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.08f;
}

void UFOLDCursorComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	Refresh();
}

void UFOLDCursorComponent::Refresh()
{
	auto* PC = Cast<APlayerController>(GetOwner());
	Focus = {};
	Options.Reset();
	if (!PC) return;

	auto* Selection = PC->FindComponentByClass<UFOLDSelectionComponent>();
	auto* Hero = Selection ? Selection->ResolveHero() : nullptr;
	auto* View = PC->FindComponentByClass<UFOLDPresentation>();
	if (!Hero || (View && View->BlocksGameplay()))
	{
		if (View) View->Highlight(nullptr);
		if (auto* Cursor = PC->FindComponentByClass<UCursorController>())
		{
			Cursor->SetCursorContextGameplayTag(FGameplayTag());
		}
		return;
	}
	Focus.Interactor = Hero->GetOwner();
	PC->GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), true, Focus.Hit);
	Options = FOLDInteraction::Gather(Focus);
	if (View) View->Highlight(Options.IsEmpty() ? nullptr : Focus.Hit.GetComponent());
	if (auto* Cursor = PC->FindComponentByClass<UCursorController>())
	{
		FGameplayTag Icon;
		if (!Options.IsEmpty()) Icon = Options[0].Cursor.IsValid() ? Options[0].Cursor : Options[0].Action;
		Cursor->SetCursorContextGameplayTag(Icon);
	}
}
