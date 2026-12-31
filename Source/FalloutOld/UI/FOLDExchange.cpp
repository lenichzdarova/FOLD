#include "UI/FOLDCharacterConsole.h"

#include "Character/FOLDCharacterInstance.h"
#include "UI/FOLDRetroCharacter.h"
#include "Widgets/SOverlay.h"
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
	auto* Screen = Root->PushWidgetToLayerStack<UFOLDCharacterScreen>(FOLDTags::LayerMenu,
		StaticClass(),[&](UFOLDCharacterScreen& View)
		{
			View.Customer = &Actor;
			View.Partner = &Target;
			View.bBarter = bTrade;
			View.Page = bTrade ? EPage::Barter : EPage::Loot;
		});
	return Screen && Screen->ExchangeAllowed();
}

bool UFOLDCharacterScreen::ExchangeAllowed() const
{
	auto* Actor = Customer.Get();
	auto* Target = Partner.Get();
	if (!Actor || !Target || Actor->Health->bDead || !Actor->GetEntityInstance() || Actor != FOLDRetro::Selected(*this)
		|| GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat()
		|| !FOLDInteraction::InReachFrom(Actor, Target, Actor->GetActorLocation(), FFOLDInteractionOption().Range)) return false;
	if (const auto* Other = Cast<AFOLDCharacter>(Target))
		return Other->GetEntityInstance() && (bBarter ? GetWorld()->GetSubsystem<UFOLDCommunity>()->CanTrade(*Actor, *Other)
			: Other->Health->bDead);
	return !bBarter && Target->IsA<AFOLDStation>();
}

void UFOLDCharacterScreen::Exchange()
{
	using namespace FOLDRetro;
	if (!ExchangeAllowed()) return DeactivateWidget();
	FCanvasView C(bBarter ? TEXT("Barter") : TEXT("Loot"));
	auto* Cache = Cast<AFOLDStation>(Partner.Get());
	auto* Vendor = Cast<AFOLDCharacter>(Partner.Get());
	auto& Buyer = *Customer->CharacterExtension->GetCharacterInstance()->Inventory;
	const FString Name = Vendor ? Vendor->CharacterName() : TEXT("Тайник");
	auto Left = PageList(TEXT("Left"));
	auto Right = PageList(TEXT("Right"));
	auto Payment = PageList(TEXT("Payment"));
	auto Goods = PageList(TEXT("Goods"));
	bool bHasStock = false;
	auto Stack = [&](TSharedRef<SScrollBox> Column,const UFOLDItemDefinition* Type,int32 Quantity,
		FClick Click,bool bChosen,bool bCan)
	{
		if (Column==Right) bHasStock = true;
		auto Key = C.Theme ? C.Theme->Art(Type) : FName(TEXT("Unknown"));
		auto Face = SNew(SOverlay)
			+ SOverlay::Slot().Padding(4)[Image(Key)]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom)
				[Line(FString::Printf(TEXT("%s×%d"),bChosen ? TEXT("✓ ") : TEXT(""),Quantity),10,bChosen ? Gold : Ivory,true)];
		Column->AddSlot()[SNew(SBox).HeightOverride(96)[Action(Face,MoveTemp(Click),
			Type->DisplayName.ToString(),bCan)]];
	};
	auto Populate = [&](const UFOLDInventory& Bag,bool bPay)
	{
		const auto& Side = bPay ? ExchangeSelection.Payment : ExchangeSelection.Goods;
		TArray<UFOLDItemInstance*> Picked;
		for (const auto& Item : Bag.Items())
		{
			if (!Item || !Bag.CanUse(Item)) continue;
			auto* Type = Cast<UFOLDItemDefinition>(Item->GetDefinition());
			if (!Type) continue;
			const FGuid ID = Item->GetInstanceID();
			const int32 Quantity = Item->GetQuantity();
			const bool bChosen = Side.Contains(ID);
			if (bChosen) Picked.Add(Item);
			const auto Column = bPay ? (bChosen ? Payment : Left) : (bChosen && bBarter ? Goods : Right);
			Stack(Column,Type,bChosen ? Side.FindChecked(ID).Count : Quantity,[this,ID,bPay,Quantity,Icon=C.Theme->Art(Type)]
			{
				auto& Set = bPay ? ExchangeSelection.Payment : ExchangeSelection.Goods;
				if (Set.Remove(ID))
				{
					Message.Reset();
					return Refresh();
				}
				ChooseAmount(Icon,Quantity,[this,ID,bPay,Quantity](int32 Count)
				{
					auto& Lines = bPay ? ExchangeSelection.Payment : ExchangeSelection.Goods;
					Lines.Add(ID, FFOLDStackAmount{Count, Quantity});
					Message.Reset();
					Refresh();
				});
			},bChosen,!bPay || bBarter);
		}
		return Picked;
	};
	Populate(Buyer,true);
	TArray<UFOLDItemInstance*> Wanted;
	if (Vendor) Wanted = Populate(*Vendor->CharacterExtension->GetCharacterInstance()->Inventory,false);
	if (Cache)
	{
		for (int32 I=0; I<Cache->Goods.Num(); ++I)
		{
			const auto& Entry = Cache->Goods[I];
			if (!Entry.Item) continue;
			Stack(Right,Entry.Item,Entry.Amount,[this,I,Type=TWeakObjectPtr<UFOLDItemDefinition>(Entry.Item),N=Entry.Amount]
			{
				if (GoodsIndex==I)
				{
					GoodsIndex = INDEX_NONE;
					return Refresh();
				}
				ChooseAmount(UFOLDRetroTheme::Get()->Art(Type.Get()),N,[this,I,Type,N](int32 Count)
				{
					GoodsIndex = I;
					StoredType = Type;
					StoredAmount = N;
					StoredCount = Count;
					Message = FString::Printf(TEXT("Взять %d из %d"), Count,N);
					Refresh();
				});
			},GoodsIndex==I,true);
		}
	}
	auto* SourceBag = Vendor ? Vendor->CharacterExtension->GetCharacterInstance()->Inventory.Get() : nullptr;
	const auto CustomerLoad = Cache && GoodsIndex != INDEX_NONE ? Buyer.Adding(StoredType.Get(),StoredCount)
		: Buyer.Load(SourceBag,ExchangeSelection.Payment,ExchangeSelection.Goods);
	const auto VendorLoad = SourceBag ? SourceBag->Load(&Buyer,ExchangeSelection.Goods,ExchangeSelection.Payment) : FFOLDLoad();
	auto Commit = [this]
	{
		if (!ExchangeAllowed()) return DeactivateWidget();
		auto& To = *Customer->CharacterExtension->GetCharacterInstance()->Inventory;
		bool bCurrent = false;
		bool bSuccess = false;
		if (auto* Station = Cast<AFOLDStation>(Partner.Get()))
		{
			if (Station->Goods.IsValidIndex(GoodsIndex))
			{
				const auto& GoodsEntry = Station->Goods[GoodsIndex];
				bCurrent = GoodsEntry.Item && GoodsEntry.Item == StoredType.Get() && GoodsEntry.Amount == StoredAmount;
				bSuccess = bCurrent && Station->Take(*Customer.Get(),GoodsIndex,StoredCount);
			}
		}
		else
		{
			auto& From = *CastChecked<AFOLDCharacter>(Partner.Get())->CharacterExtension->GetCharacterInstance()->Inventory;
			auto Unchanged = [this](const UFOLDInventory& Bag,const FFOLDStackSelection& Side)
			{
				int32 Found = 0;
				for (const auto& Item : Bag.Items())
					if (Item && Side.Contains(Item->GetInstanceID()) && Bag.CanUse(Item)
						&& Side.FindChecked(Item->GetInstanceID()).Matches(Item->GetQuantity())) ++Found;
				return Found==Side.Num();
			};
			bCurrent = Unchanged(From,ExchangeSelection.Goods) && Unchanged(To,ExchangeSelection.Payment);
			if (bCurrent)
				bSuccess = bBarter ? ExchangeSelection.CommitTrade(To,From) : ExchangeSelection.CollectLoot(To,From);
		}
		if (!bCurrent || bSuccess)
		{
			Message = bSuccess ? TEXT("Готово") : TEXT("Состав изменился. Выберите вещи заново.");
			ExchangeSelection = {};
			GoodsIndex = INDEX_NONE;
			StoredType.Reset();
		}
		else
		{
			// A refused offer is still editable. Never retry a changed stack implicitly.
			Message = bBarter ? TEXT("Отказ. Измените предложение.") : TEXT("Не удалось взять выбранные вещи.");
		}
		Refresh();
	};
	if (bBarter)
	{
		if (C.Theme) C.Art(C.Theme->Portrait(Vendor->CharacterExtension->GetCharacterInstance()),126,9,388,205);
		C.Scanlines();
		C.Box(TEXT("Well"),132,145,376,65);
		C.Text(143,152,352,22,Customer->CharacterName()+TEXT("  ")+CustomerLoad.Summary(),10,CustomerLoad.Allowed() ? Green : Red);
		C.Text(143,177,352,22,Name+TEXT("  ")+VendorLoad.Summary(),10,VendorLoad.Allowed() ? Green : Red);
		C.Text(133,231,369,18,Name,12,Gold,true);
		C.Text(133,250,369,22,Message.IsEmpty() ? TEXT("Выберите стопки для обмена") : Message,11);
		C.Put(85,302,64,144,Left);
		C.Put(199,302,64,144,Payment);
		C.Put(376,302,64,144,Goods);
		C.Put(492,302,64,144,Right);
		C.Text(198,450,67,22,LexToString(UFOLDEconomy::PriceOf(Buyer,ExchangeSelection.Payment)),11,Gold,true,HAlign_Center);
		C.Text(375,450,67,22,LexToString(UFOLDEconomy::PriceOf(*Vendor->CharacterExtension->GetCharacterInstance()->Inventory,ExchangeSelection.Goods)),11,Gold,true,HAlign_Center);
		C.Arrows(158,307,Left);
		C.Arrows(463,307,Right);
		C.Key(281,336,80,26,TEXT("ОБМЕН"),Commit,!Wanted.IsEmpty());
		C.Key(281,374,80,26,TEXT("НАЗАД"),[this]{ Back(); });
	}
	else
	{
		C.Put(28,40,64,288,Left);
		C.Put(444,40,64,288,Right);
		C.Arrows(103,38,Left);
		C.Arrows(412,38,Right);
		C.Art(Body(C.Theme,*Customer),154,45,92,130);
		C.Art(Vendor ? Body(C.Theme,*Vendor) : FName(TEXT("Pack")),286,45,92,130);
		C.Text(143,194,114,21,Customer->CharacterName(),11,Gold,true,HAlign_Center);
		C.Text(275,194,114,21,Name,11,Gold,true,HAlign_Center);
		C.Text(126,275,287,21,Message.IsEmpty() ? (bHasStock ? TEXT("Выберите вещи") : TEXT("Пусто")) : Message);
		C.Text(125,220,288,21,TEXT("Вес  ")+CustomerLoad.Summary(),10,CustomerLoad.Allowed() ? Green : Red);
		if (SourceBag) C.Text(125,244,288,21,Name+TEXT("  ")+VendorLoad.Summary(),10,VendorLoad.Allowed() ? Green : Red);
		const bool bSteal = Cache && Cache->OwnerFaction.IsValid();
		C.RedKey(164,307,130,bSteal ? TEXT("УКРАСТЬ") : TEXT("ЗАБРАТЬ"),Commit,Cache ? GoodsIndex!=INDEX_NONE : !Wanted.IsEmpty());
		C.RedKey(306,307,115,TEXT("ГОТОВО"),[this]{ Back(); });
		if (Vendor) C.Button(439,332,76,20,TEXT("Все"),[this]
		{
			if (!ExchangeAllowed()) return DeactivateWidget();
			const auto& Bag = *CastChecked<AFOLDCharacter>(Partner.Get())->CharacterExtension->GetCharacterInstance()->Inventory;
			for (const auto& Item : Bag.Items())
				if (Item && Bag.CanUse(Item))
				{
					ExchangeSelection.Goods.Add(Item->GetInstanceID(),FFOLDStackAmount{Item->GetQuantity(),Item->GetQuantity()});
				}
			Refresh();
		});
	}
	Display(C);
}
