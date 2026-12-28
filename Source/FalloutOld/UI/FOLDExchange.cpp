#include "UI/FOLDCharacterConsole.h"

#include "Character/FOLDCharacterInstance.h"
#include "Components/VerticalBox.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDEconomy.h"
#include "Items/FOLDItem.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "World/FOLDCommunity.h"
#include "World/FOLDWorldObjects.h"

bool UFOLDCharacterScreen::OpenExchange(APlayerController& Controller, AFOLDCharacter& Actor, AActor& Target, bool bTrade)
{
	auto* Root = UPrimaryGameLayout::GetPrimaryGameLayout(&Controller);
	if (!Root) return false;
	auto* Screen = Root->PushWidgetToLayerStack<UFOLDCharacterScreen>(FOLDTags::LayerGameMenu,
		UFOLDCharacterScreen::StaticClass());
	if (!Screen) return false;
	Screen->Customer = &Actor;
	Screen->Partner = &Target;
	Screen->bBarter = bTrade;
	Screen->ExchangeSelection = {};
	if (!Screen->ExchangeAllowed())
	{
		Screen->DeactivateWidget();
		return false;
	}
	Screen->Exchange();
	return true;
}

bool UFOLDCharacterScreen::ExchangeAllowed() const
{
	auto* Actor = Customer.Get();
	auto* Target = Partner.Get();
	if (!Actor || !Target || Actor->Health->bDead || !Actor->GetEntityInstance() || Actor != SelectedActor()
		|| GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat()
		|| !FOLDInteraction::InReachFrom(Actor, Target, Actor->GetActorLocation(), FFOLDInteractionOption().Range)) return false;
	if (const auto* Other = Cast<AFOLDCharacter>(Target))
		return Other->GetEntityInstance() && (bBarter ? GetWorld()->GetSubsystem<UFOLDCommunity>()->CanTrade(*Other)
			: Other->Health->bDead);
	return !bBarter && Target->IsA<AFOLDStation>();
}

void UFOLDCharacterScreen::Exchange()
{
	if (!ExchangeAllowed()) return DeactivateWidget();
	Rows->ClearChildren();
	CommandBindings.Reset();
	Button(TEXT("Закрыть"), [this] { DeactivateWidget(); });
	if (auto* Cache = Cast<AFOLDStation>(Partner.Get()))
	{
		if (Cache->Goods.IsEmpty()) AddLine(TEXT("Пусто"));
		for (int32 Index = 0; Index < Cache->Goods.Num(); ++Index)
		{
			const auto& Entry = Cache->Goods[Index];
			if (!Entry.Item) continue;
			Button(FString::Printf(TEXT("%s   %s × %d"), Cache->OwnerFaction.IsValid() ? TEXT("Украсть") : TEXT("Взять"),
				*Entry.Item->DisplayName.ToString(), Entry.Amount), [this, Index]
			{
				if (ExchangeAllowed()) CastChecked<AFOLDStation>(Partner.Get())->Take(*Customer.Get(), Index);
				Exchange();
			});
		}
		return;
	}
	auto* Vendor = CastChecked<AFOLDCharacter>(Partner.Get());
	auto& BuyerItems = *Customer->CharacterExtension->GetCharacterInstance()->Inventory;
	auto& Stock = *Vendor->CharacterExtension->GetCharacterInstance()->Inventory;
	auto List = [this](const UFOLDInventory& Inventory, bool bPayment)
	{
		const auto& Selection = bPayment ? ExchangeSelection.Payment : ExchangeSelection.Goods;
		TArray<UFOLDItemInstance*> Picked;
		for (const auto& Item : Inventory.Items())
		{
			if (!Inventory.CanUse(Item)) continue;
			const auto* Type = Cast<UFOLDItemDefinition>(Item->GetDefinition());
			if (!Type) continue;
			const auto ID = Item->GetInstanceID();
			if (Selection.Contains(ID)) Picked.Add(Item);
			Button(FString::Printf(TEXT("%s %s × %d   [%lld]"), Selection.Contains(ID) ? TEXT("[+]") : TEXT("[ ]"),
				*Type->DisplayName.ToString(), Item->GetQuantity(), static_cast<long long>(UFOLDEconomy::Price({Item.Get()}))),
				[this, ID, bPayment]
			{
				auto& Side = bPayment ? ExchangeSelection.Payment : ExchangeSelection.Goods;
				if (!Side.Remove(ID)) Side.Add(ID);
				Exchange();
			});
		}
		return Picked;
	};
	AddLine(Vendor->CharacterName());
	const auto Goods = List(Stock, false);
	TArray<UFOLDItemInstance*> Offer;
	if (bBarter)
	{
		AddLine(TEXT("ВАШЕ ПРЕДЛОЖЕНИЕ"));
		Offer = List(BuyerItems, true);
		AddLine(FString::Printf(TEXT("Предложено %lld   Цена %lld"),
			static_cast<long long>(UFOLDEconomy::Price(Offer)), static_cast<long long>(UFOLDEconomy::Price(Goods))));
	}
	if (Goods.IsEmpty()) return;
	Button(bBarter ? TEXT("Обменять") : TEXT("Забрать"), [this]
	{
		if (!ExchangeAllowed()) return DeactivateWidget();
		auto* Other = CastChecked<AFOLDCharacter>(Partner.Get());
		auto* From = Other->CharacterExtension->GetCharacterInstance()->Inventory.Get();
		auto* To = Customer->CharacterExtension->GetCharacterInstance()->Inventory.Get();
		if (bBarter ? ExchangeSelection.CommitTrade(*To, *From) : ExchangeSelection.CollectLoot(*To, *From))
		{
			ExchangeSelection = {};
			Exchange();
		}
		else AddLine(TEXT("Проверьте цену и доступность вещей"));
	});
}
