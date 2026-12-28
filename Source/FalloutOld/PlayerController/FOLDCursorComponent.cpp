#include "PlayerController/FOLDCursorComponent.h"

#include "Character/FOLDHeroComponent.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/World.h"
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
	Hint.Reset();
	bAttack = false;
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
	const auto* Combat = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	auto* Source = Cast<AFOLDCharacter>(Focus.Interactor.Get());
	auto* Target = Cast<AFOLDCharacter>(Focus.Hit.GetActor());
	bAttack = Options.IsEmpty() && Combat && Combat->IsHostile(Source, Target);
	if (bAttack)
	{
		const auto Preview = Combat->Preview(Source, Target, {});
		if (Preview.Result == EFOLDActionResult::Success)
			Hint = FString::Printf(TEXT("%s   %d%%   %d ОД"), *Target->CharacterName(), Preview.Chance, Preview.Cost);
		else if (Preview.Result == EFOLDActionResult::OutOfRange) Hint = TEXT("Цель вне досягаемости");
		else if (Preview.Result == EFOLDActionResult::NotEnoughActionPoints) Hint = TEXT("Недостаточно ОД");
		else Hint = TEXT("Атака недоступна");
	}
	else if (!Options.IsEmpty()) Hint = Options[0].Label.ToString();
	if (View) View->Highlight(Hint.IsEmpty() ? nullptr : Focus.Hit.GetComponent());
	if (auto* Cursor = PC->FindComponentByClass<UCursorController>())
	{
		FGameplayTag Icon = bAttack ? FOLDTags::Attack.GetTag() : FGameplayTag();
		if (!Options.IsEmpty()) Icon = Options[0].Cursor.IsValid() ? Options[0].Cursor : Options[0].Action;
		Cursor->SetCursorContextGameplayTag(Icon);
	}
}
