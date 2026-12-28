#include "UI/PartySidePanel/CharacterPortraitView.h"

#include "AbilitySystemGlobals.h"
#include "Character/FOLDCharacterInstance.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Engine/Texture2D.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "GameFramework/Actor.h"

void UCharacterPortraitView::BindCharacter(UFOLDCharacterInstance& Character)
{
	Unbind();
	const auto* Type = Cast<UFOLDCharacterDefinition>(Character.GetDefinition());
	if (Portrait)
	{
		Portrait->SetBrushFromSoftTexture(Type ? Type->Portrait : TSoftObjectPtr<UTexture2D>());
		Portrait->SetVisibility(Type && !Type->Portrait.IsNull() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}

	auto* Actor = Character.GetRepresentation();
	auto* ASC = IsValid(Actor) ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor) : nullptr;
	if (!ASC)
	{
		UpdateHealth(Character.Snapshot.Health, Character.Snapshot.MaxHealth);
		return;
	}
	AbilitySystem = ASC;
	CurrentListener = ASC->GetGameplayAttributeValueChangeDelegate(UFOLDHealthSet::GetCurrentHealthAttribute())
		.AddUObject(this, &ThisClass::OnHealthChanged);
	MaximumListener = ASC->GetGameplayAttributeValueChangeDelegate(UFOLDHealthSet::GetMaxHealthAttribute())
		.AddUObject(this, &ThisClass::OnHealthChanged);
	UpdateHealth(ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute()),
		ASC->GetNumericAttribute(UFOLDHealthSet::GetMaxHealthAttribute()));
}

void UCharacterPortraitView::OnHealthChanged(const FOnAttributeChangeData& Change)
{
	if (auto* ASC = AbilitySystem.Get())
		UpdateHealth(ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute()),
			ASC->GetNumericAttribute(UFOLDHealthSet::GetMaxHealthAttribute()));
}

void UCharacterPortraitView::UpdateHealth(float Current, float Maximum)
{
	if (HealthBar) HealthBar->SetPercent(Maximum > 0.f ? FMath::Clamp(Current / Maximum, 0.f, 1.f) : 0.f);
}

void UCharacterPortraitView::Unbind()
{
	if (auto* ASC = AbilitySystem.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UFOLDHealthSet::GetCurrentHealthAttribute()).Remove(CurrentListener);
		ASC->GetGameplayAttributeValueChangeDelegate(UFOLDHealthSet::GetMaxHealthAttribute()).Remove(MaximumListener);
	}
	AbilitySystem.Reset();
}

void UCharacterPortraitView::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}
