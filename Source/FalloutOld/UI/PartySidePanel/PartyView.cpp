#include "UI/PartySidePanel/PartyView.h"
#include "Engine/World.h"

#include "Character/FOLDCharacterInstance.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "UI/PartySidePanel/CharacterPortraitView.h"

void UPartyView::NativeConstruct()
{
	Super::NativeConstruct();
	UnbindParty();
	Party = UFOLDStatics::GetPlayerParty(this);
	if (Party.IsValid())
	{
		PartyListener = Party->Changed.AddUObject(this, &ThisClass::OnPartyUpdate);
		OnPartyUpdate();
	}
}

void UPartyView::OnPartyUpdate()
{
	if (!VerticalBox) return;
	VerticalBox->ClearChildren();
	const auto* Registry = UGameInstance::GetSubsystem<UFOLDEntitySubsystem>(GetWorld()->GetGameInstance());
	if (!Registry || !Party.IsValid() || !PortraitViewClass) return;
	for (FGuid ID : Party->GetMembers())
	{
		auto* Character = Registry->FindCharacter(ID);
		if (!Character) continue;
		auto* Widget = CreateWidget<UCharacterPortraitView>(this, PortraitViewClass);
		if (!Widget) continue;
		if (auto* Row = VerticalBox->AddChildToVerticalBox(Widget))
		{
			Row->SetHorizontalAlignment(HAlign_Center);
			Row->SetVerticalAlignment(VAlign_Center);
			Widget->BindCharacter(*Character);
		}
	}
}

void UPartyView::UnbindParty()
{
	if (Party.IsValid()) Party->Changed.Remove(PartyListener);
	Party.Reset();
	if (VerticalBox) VerticalBox->ClearChildren();
}

void UPartyView::NativeDestruct()
{
	UnbindParty();
	Super::NativeDestruct();
}
