#include "UI/FOLDCharacterConsole.h"
#include "Actions/FOLDActionComponent.h"
#include "Core/FOLDPlayModeSubsystem.h"

#include "Blueprint/WidgetTree.h"
#include "Character/FOLDCharacterInstance.h"
#include "Combat/FOLDCombatRules.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "TimerManager.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "UI/FOLDInventoryTile.h"
#include "World/FOLDCommunity.h"
#include "World/FOLDWorldObjects.h"
#include "World/FOLDWorldState.h"
#include "Story/FOLDJournal.h"
#include "Items/FOLDEconomy.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/Misc/FOLDParty.h"
#include "Travel/LevelTransitionSubsystem.h"

namespace
{
	AFOLDCharacter* Selected(const UUserWidget& Widget)
	{
		auto* PC = Widget.GetOwningPlayer();
		const auto* Selection = PC ? PC->FindComponentByClass<UFOLDSelectionComponent>() : nullptr;
		return Selection ? Cast<AFOLDCharacter>(Selection->GetSelected()) : nullptr;
	}

	UTextBlock* Label(UWidgetTree& Tree, UPanelWidget& Panel, const FString& Value)
	{
		auto* Text = Tree.ConstructWidget<UTextBlock>();
		Text->SetText(FText::FromString(Value));
		Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.64f, 0.88f, 0.42f)));
		auto Font = Text->GetFont();
		Font.Size = 12;
		Text->SetFont(Font);
		Panel.AddChild(Text);
		return Text;
	}

	UBorder* Frame(UWidgetTree& Tree)
	{
		auto* Border = Tree.ConstructWidget<UBorder>();
		Border->SetBrushColor(FLinearColor(0.028f, 0.042f, 0.033f, 0.97f));
		Border->SetPadding(FMargin(14.f));
		Tree.RootWidget = Border;
		return Border;
	}

	void AddCommand(UWidgetTree& Tree, UPanelWidget& Panel, TArray<TObjectPtr<UFOLDConsoleBinding>>& CommandBindings,
		const FString& Value, TFunction<void()> Callback)
	{
		auto* Button = Tree.ConstructWidget<UButton>();
		Button->SetBackgroundColor(FLinearColor(0.15f, 0.16f, 0.10f));
		Label(Tree, *Button, Value);
		auto* Handler = NewObject<UFOLDConsoleBinding>(&Tree);
		Handler->Callback = MoveTemp(Callback);
		CommandBindings.Add(Handler);
		Button->OnClicked.AddDynamic(Handler, &UFOLDConsoleBinding::Invoke);
		Panel.AddChild(Button);
	}

	void Submit(AFOLDCharacter* Actor, const FFOLDCombatChoice& Choice, AFOLDCharacter* Target = nullptr)
	{
		if (!IsValid(Actor)) return;
		FFOLDActionRequest Request;
		Request.ActionTag = FOLDTags::Attack;
		Request.Combat = Choice;
		if (IsValid(Target)) Request.Hit = FHitResult(Target, nullptr, Target->GetActorLocation(), FVector::UpVector);
		Actor->Hero->Submit(Request);
	}

	FString NameOf(const UFOLDItemInstance* Item)
	{
		const auto* Type = IsValid(Item) ? Cast<UFOLDItemDefinition>(Item->GetDefinition()) : nullptr;
		return Type ? Type->DisplayName.ToString() : TEXT("Без оружия");
	}
}

void UFOLDCharacterConsole::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Frame(*WidgetTree)->SetContent(Column);
	Readout = Label(*WidgetTree, *Column, TEXT(""));
	auto* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
	Column->AddChild(Tabs);
	auto Tab = [&](const TCHAR* Caption, EFOLDConsolePage Page)
	{
		AddCommand(*WidgetTree, *Tabs, CommandBindings, Caption, [this, Page] { Open(Page); });
	};
	Tab(TEXT("Вещи"), EFOLDConsolePage::Inventory);
	Tab(TEXT("Персонаж"), EFOLDConsolePage::Sheet);
	Tab(TEXT("Прицел"), EFOLDConsolePage::Targeting);
	Tab(TEXT("Журнал"), EFOLDConsolePage::Journal);
	auto* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
	Column->AddChild(Actions);
	auto Action = [&](const TCHAR* Caption, EFOLDCombatAction Kind)
	{
		AddCommand(*WidgetTree, *Actions, CommandBindings, Caption, [this, Kind]
		{
			FFOLDCombatChoice Choice;
			Choice.Action = Kind;
			Submit(Selected(*this), Choice);
		});
	};
	Action(TEXT("Сменить руку"), EFOLDCombatAction::SwitchHand);
	Action(TEXT("Зарядить"), EFOLDCombatAction::Reload);
	AddCommand(*WidgetTree, *Actions, CommandBindings, TEXT("Конец хода"), [this]
	{
		if (auto* Combat = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>()) Combat->EndTurn(Selected(*this));
	});
}

void UFOLDCharacterConsole::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
	GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &ThisClass::Refresh, 0.25f, true);
}

void UFOLDCharacterConsole::NativeDestruct()
{
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(RefreshTimer);
	Super::NativeDestruct();
}

void UFOLDCharacterConsole::Refresh()
{
	auto* Actor = Selected(*this);
	const auto* Instance = Actor ? Actor->CharacterExtension->GetCharacterInstance() : nullptr;
	SetVisibility(Instance ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (!Instance) return;
	const auto& Gear = Instance->Inventory->Gear();
	auto* Item = Gear.Weapon();
	const auto* Weapon = Item ? Item->Fragment<UFOLDWeaponFragment>() : nullptr;
	const auto* ASC = Actor->GetAbilitySystemComponent();
	const auto* Fight = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	FString Line = FString::Printf(TEXT("%s   ОЗ %.0f / %.0f"), *Actor->CharacterName(),
		ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute()),
		ASC->GetNumericAttribute(UFOLDHealthSet::GetMaxHealthAttribute()));
	if (GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat())
	{
		if (Fight->HasEncounter()) Line += FString::Printf(TEXT("   РАУНД %d"), Fight->GetRound());
		Line += Fight->CanAct(Actor) ? FString::Printf(TEXT("   ОД %d"), FFOLDCostPlan::AvailableActionPoints(*ASC))
			: FString(TEXT("   ОЖИДАНИЕ"));
	}
	Line += Gear.ActiveHand() == FOLDTags::MainHand ? TEXT("\nI   ") : TEXT("\nII  ");
	Line += NameOf(Item);
	if (Weapon && Weapon->Capacity > 0) Line += FString::Printf(TEXT("   %d/%d"), Item->GetRounds(), Weapon->Capacity);
	if (Weapon && !Weapon->Modes.IsEmpty()) Line += TEXT("   ") + StaticEnum<EFOLDCombatAction>()->GetDisplayNameTextByValue(
		int64(Weapon->Modes[0].Action)).ToString();
	if (Readout->GetText().ToString() != Line) Readout->SetText(FText::FromString(Line));
}

void UFOLDCharacterConsole::Open(EFOLDConsolePage Page)
{
	auto* Root = UPrimaryGameLayout::GetPrimaryGameLayout(GetOwningPlayer());
	if (!Root || UFOLDPrimaryGameLayout::BlocksGameplay(GetOwningPlayer())) return;
	auto* Screen = Root->PushWidgetToLayerStack<UFOLDCharacterScreen>(FOLDTags::LayerGameMenu,
		UFOLDCharacterScreen::StaticClass());
	if (Screen) Screen->ShowPage(Page);
}

void UFOLDCharacterScreen::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	auto* Backdrop = Frame(*WidgetTree);
	Backdrop->SetHorizontalAlignment(HAlign_Center);
	Backdrop->SetVerticalAlignment(VAlign_Center);
	auto* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(560.f);
	Size->SetMaxDesiredHeight(480.f);
	Backdrop->SetContent(Size);
	auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	Size->SetContent(Scroll);
	Rows = WidgetTree->ConstructWidget<UVerticalBox>();
	Scroll->AddChild(Rows);
}

void UFOLDCharacterScreen::Button(const FString& Caption, TFunction<void()> Action)
{
	AddCommand(*WidgetTree, *Rows, CommandBindings, Caption, MoveTemp(Action));
}

void UFOLDCharacterScreen::ShowPage(EFOLDConsolePage Page)
{
	Rows->ClearChildren();
	CommandBindings.Reset();
	Button(TEXT("Вернуться"), [this] { DeactivateWidget(); });
	auto* Actor = Selected(*this);
	if (!Actor || !Actor->CharacterExtension->GetCharacterInstance()) return;
	switch (Page)
	{
	case EFOLDConsolePage::Inventory: Inventory(*Actor); break;
	case EFOLDConsolePage::Sheet: Sheet(*Actor); break;
	case EFOLDConsolePage::Creation:
		Customer = Actor;
		Draft = Actor->CharacterExtension->GetCharacterInstance()->Progression.Attributes;
		DraftSkills = Actor->CharacterExtension->GetCharacterInstance()->Progression.TaggedSkills;
		Creation();
		break;
	case EFOLDConsolePage::Targeting: Targeting(*Actor); break;
	case EFOLDConsolePage::Journal: Journal(); break;
	}
}

void UFOLDCharacterScreen::Inventory(AFOLDCharacter& Actor)
{
	const auto& Items = *Actor.CharacterExtension->GetCharacterInstance()->Inventory;
	const auto* Combat = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	Label(*WidgetTree, *Rows, TEXT("СНАРЯЖЕНИЕ • Перетащите предмет в свободный слот"));
	auto Destination = [this](const TCHAR* Caption, FGameplayTag SlotTag)
	{
		auto* Tile = CreateWidget<UFOLDInventoryTile>(GetOwningPlayer());
		Tile->Configure(FText::FromString(Caption), nullptr, SlotTag);
		Tile->Accept = [this](UFOLDItemInstance* Item, FGameplayTag Where)
		{
			auto* Hero = Selected(*this);
			const auto* Instance = Hero ? Hero->CharacterExtension->GetCharacterInstance() : nullptr;
			if (!Instance || !Instance->Inventory->Items().Contains(Item)) return false;
			FFOLDCombatChoice Choice;
			Choice.Action = Where.IsValid() ? EFOLDCombatAction::Equip : EFOLDCombatAction::Unequip;
			Choice.Slot = Where.IsValid() ? Where : Instance->Inventory->Gear().SlotOf(Item);
			Choice.Item = Item;
			const auto View = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>()->Preview(Hero, nullptr, Choice);
			if (View.Result != EFOLDActionResult::Success) return false;
			Submit(Hero, Choice);
			DeactivateWidget();
			return true;
		};
		Rows->AddChild(Tile);
	};
	Destination(TEXT("[ I ]   Основная рука"), FOLDTags::MainHand);
	Destination(TEXT("[ II ]  Вторая рука"), FOLDTags::OffHand);
	Destination(TEXT("[ + ]   Броня"), FOLDTags::BodyArmor);
	Destination(TEXT("[ ↓ ]   Рюкзак"), {});
	for (const auto& Item : Items.Items())
	{
		const auto GearSlot = Items.Gear().SlotOf(Item);
		FString Description = FString::Printf(TEXT("%s   × %d"), *NameOf(Item), Item->GetQuantity());
		if (GearSlot == FOLDTags::MainHand) Description += TEXT("   [I]");
		else if (GearSlot == FOLDTags::OffHand) Description += TEXT("   [II]");
		else if (GearSlot == FOLDTags::BodyArmor) Description += TEXT("   [Броня]");
		else if (GearSlot.IsValid()) Description += TEXT("   ") + GearSlot.ToString();
		auto* Tile = CreateWidget<UFOLDInventoryTile>(GetOwningPlayer());
		Tile->Configure(FText::FromString(Description), Item);
		Rows->AddChild(Tile);
		auto Option = [&](EFOLDCombatAction Kind, const TCHAR* Caption)
		{
			FFOLDCombatChoice Choice;
			Choice.Action = Kind;
			Choice.Item = Item;
			Choice.Slot = GearSlot;
			const auto View = Combat->Preview(&Actor, nullptr, Choice);
			if (View.Result != EFOLDActionResult::Success) return;
			const FString Title = View.Cost > 0 ? FString::Printf(TEXT("%s   %d ОД"), Caption, View.Cost) : FString(Caption);
			const TWeakObjectPtr<UFOLDItemInstance> WeakItem(Item.Get());
			Choice.Item = nullptr;
			Button(Title, [this, Choice, WeakItem]
			{
				auto Command = Choice;
				Command.Item = WeakItem.Get();
				if (Command.Item) Submit(Selected(*this), Command);
				DeactivateWidget();
			});
		};
		if (GearSlot.IsValid()) Option(EFOLDCombatAction::Unequip, TEXT("Снять"));
		else
		{
			Option(EFOLDCombatAction::Equip, TEXT("Экипировать"));
			Option(EFOLDCombatAction::Use, TEXT("Использовать"));
		}
	}
}

void UFOLDCharacterScreen::Sheet(AFOLDCharacter& Actor)
{
	const auto* Instance = Actor.CharacterExtension->GetCharacterInstance();
	const auto Stats = Instance->ReadStats();
	const auto& A = Stats.Attributes;
	const auto& P = Instance->Progression;
	if (Instance->CreationBudget() && !GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat()
		&& UFOLDStatics::GetPlayerCharacter(GetWorld()) == &Actor)
		Button(TEXT("Создать персонажа"), [this] { ShowPage(EFOLDConsolePage::Creation); });
	Label(*WidgetTree, *Rows, FString::Printf(TEXT("УРОВЕНЬ %d    ОПЫТ %d    ОЧКИ НАВЫКОВ %d\n"
		"СЛ %d   ВС %d   ВН %d   ХР %d   ИН %d   ЛВ %d   УД %d\nБроня %d     Инициатива %d"),
		P.Level(), P.Experience, P.SkillPoints, A.Strength, A.Perception, A.Endurance, A.Charisma,
		A.Intelligence, A.Agility, A.Luck, Stats.ArmorClass, Stats.Sequence));
	for (const auto& Effect : Instance->Snapshot.Conditions)
		Label(*WidgetTree, *Rows, StaticEnum<EFOLDConditionType>()->GetDisplayNameTextByValue(int64(Effect.Type)).ToString()
			+ TEXT("   ") + StaticEnum<EFOLDBodyPart>()->GetDisplayNameTextByValue(int64(Effect.Part)).ToString());
	for (const auto& Pair : Stats.Skills)
		Label(*WidgetTree, *Rows, FString::Printf(TEXT("%s   %d%%"), *Pair.Key.ToString(), Pair.Value));
}

void UFOLDCharacterScreen::Targeting(AFOLDCharacter& Actor)
{
	const auto* Fight = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	const auto* Held = Actor.CharacterExtension->GetCharacterInstance()->Inventory->Gear().Weapon();
	const auto* Weapon = Held ? Held->Fragment<UFOLDWeaponFragment>() : nullptr;
	const auto Targets = Fight->EnemiesOf(&Actor);
	if (Targets.IsEmpty()) Label(*WidgetTree, *Rows, TEXT("Нет противников"));
	for (auto* Target : Targets)
	{
		Label(*WidgetTree, *Rows, Target->CharacterName());
		auto Offer = [&](EFOLDCombatAction Kind, EFOLDBodyPart Part)
		{
			FFOLDCombatChoice Choice;
			Choice.Action = Kind;
			Choice.Part = Part;
			const auto View = Fight->Preview(&Actor, Target, Choice);
			FString Caption = StaticEnum<EFOLDCombatAction>()->GetDisplayNameTextByValue(int64(Kind)).ToString();
			if (Kind == EFOLDCombatAction::Aimed)
				Caption += TEXT(" / ") + StaticEnum<EFOLDBodyPart>()->GetDisplayNameTextByValue(int64(Part)).ToString();
			if (View.Result != EFOLDActionResult::Success)
			{
				Label(*WidgetTree, *Rows, Caption + TEXT("   —   ")
					+ StaticEnum<EFOLDActionResult>()->GetDisplayNameTextByValue(int64(View.Result)).ToString());
				return;
			}
			Caption += FString::Printf(TEXT("   %d ОД    %d%%    ~%d урона"), View.Cost, View.Chance, View.DamageOnHit);
			Button(Caption, [this, Choice, Weak = TWeakObjectPtr<AFOLDCharacter>(Target)]
			{
				if (Weak.IsValid()) Submit(Selected(*this), Choice, Weak.Get());
				DeactivateWidget();
			});
		};
		Offer(EFOLDCombatAction::Unarmed, EFOLDBodyPart::Torso);
		if (!Weapon) continue;
		for (const auto& Mode : Weapon->Modes)
		{
			if (Mode.Action == EFOLDCombatAction::Aimed)
			{
				for (const auto& Zone : GetDefault<UFOLDCombatRules>()->Zones) Offer(Mode.Action, Zone.Key);
			}
			else Offer(Mode.Action, EFOLDBodyPart::Torso);
		}
	}
}

void UFOLDCharacterScreen::Journal()
{
	auto* Fight = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	const auto* Log = Fight->Journal.Get();
	auto* GI = GetWorld()->GetGameInstance();
	const auto* State = GI->GetSubsystem<UFOLDWorldStateSubsystem>();
	const auto Time = State->GetMinutes();
	Label(*WidgetTree, *Rows, FString::Printf(TEXT("День %lld   %02d:%02d    Карма %d"),
		static_cast<long long>(Time / 1440 + 1), int32(Time / 60 % 24), int32(Time % 60), State->Karma()));
	Label(*WidgetTree, *Rows, TEXT("ЗАДАНИЯ"));
	for (const auto& Pair : GI->GetSubsystem<UFOLDJournal>()->Entries)
	{
		const auto& Entry = Pair.Value;
		if (!Entry.Definition) continue;
		const auto* Node = Entry.Definition->Nodes.Find(Entry.Current);
		Label(*WidgetTree, *Rows, Entry.Definition->Title.ToString() + TEXT("   ")
			+ (Node ? Node->Text.ToString() : FString(TEXT("Завершено"))));
	}
	Label(*WidgetTree, *Rows, TEXT("БОЕВОЙ ЖУРНАЛ"));
	if (Log)
	{
		for (int32 Index = Log->History.Num() - 1; Index >= 0; --Index)
		{
			const auto& Entry = Log->History[Index];
			const auto Kind = StaticEnum<EFOLDCombatEvent>()->GetDisplayNameTextByValue(int64(Entry.Kind));
			Label(*WidgetTree, *Rows, FString::Printf(TEXT("%02d   %s   %s   %s   %d %s"), Entry.Round,
				*Entry.Source, *Kind.ToString(), *Entry.Target, Entry.Amount, Entry.bCritical ? TEXT("!") : TEXT("")));
		}
	}
	if (GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat()) return;
	auto QuickSlot = [this](bool bSave)
	{
		auto* Saves = GetWorld()->GetGameInstance()->GetSubsystem<UPersistentDataSubsystem>();
		if (!Saves) return;
		const auto Result = bSave ? Saves->SaveGame(TEXT("Quick")) : Saves->LoadGame(TEXT("Quick"));
		Label(*WidgetTree, *Rows, StaticEnum<EFOLDSlotResult>()->GetDisplayNameTextByValue(int64(Result)).ToString());
	};
	Button(TEXT("Сохранить в Quick"), [QuickSlot] { QuickSlot(true); });
	Button(TEXT("Загрузить Quick"), [QuickSlot] { QuickSlot(false); });
}

bool UFOLDCharacterScreen::OpenExchange(AFOLDCharacter& Actor, AActor& Target, bool bTrade)
{
	auto* PC = Actor.GetWorld()->GetFirstPlayerController();
	auto* Root = PC ? UPrimaryGameLayout::GetPrimaryGameLayout(PC) : nullptr;
	if (!Root || UFOLDPrimaryGameLayout::BlocksGameplay(PC)) return false;
	auto* Screen = Root->PushWidgetToLayerStack<UFOLDCharacterScreen>(FOLDTags::LayerGameMenu,
		UFOLDCharacterScreen::StaticClass());
	if (!Screen) return false;
	Screen->Customer = &Actor;
	Screen->Partner = &Target;
	Screen->bBarter = bTrade;
	Screen->Selection.Reset();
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
	if (!Actor || !Target || Actor->Health->bDead || !Actor->GetEntityInstance() || Actor != Selected(*this)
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
		if (Cache->Goods.IsEmpty()) Label(*WidgetTree, *Rows, TEXT("Пусто"));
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
	auto List = [this](const UFOLDInventory& Inventory)
	{
		TArray<UFOLDItemInstance*> Picked;
		for (const auto& Item : Inventory.Items())
		{
			if (!Inventory.CanUse(Item)) continue;
			const auto ID = Item->GetInstanceID();
			if (Selection.Contains(ID)) Picked.Add(Item);
			Button(FString::Printf(TEXT("%s %s × %d   [%lld]"), Selection.Contains(ID) ? TEXT("[+]") : TEXT("[ ]"),
				*NameOf(Item), Item->GetQuantity(), static_cast<long long>(UFOLDEconomy::Price({Item.Get()}))), [this, ID]
			{
				if (!Selection.Remove(ID)) Selection.Add(ID);
				Exchange();
			});
		}
		return Picked;
	};
	Label(*WidgetTree, *Rows, Vendor->CharacterName());
	const auto Goods = List(Stock);
	TArray<UFOLDItemInstance*> Offer;
	if (bBarter)
	{
		Label(*WidgetTree, *Rows, TEXT("ВАШЕ ПРЕДЛОЖЕНИЕ"));
		Offer = List(BuyerItems);
		Label(*WidgetTree, *Rows, FString::Printf(TEXT("Предложено %lld   Цена %lld"),
			static_cast<long long>(UFOLDEconomy::Price(Offer)), static_cast<long long>(UFOLDEconomy::Price(Goods))));
	}
	if (Goods.IsEmpty()) return;
	Button(bBarter ? TEXT("Обменять") : TEXT("Забрать"), [this]
	{
		if (!ExchangeAllowed()) return DeactivateWidget();
		auto* Other = CastChecked<AFOLDCharacter>(Partner.Get());
		auto* From = Other->CharacterExtension->GetCharacterInstance()->Inventory.Get();
		auto* To = Customer->CharacterExtension->GetCharacterInstance()->Inventory.Get();
		auto Chosen = [this](const UFOLDInventory& Items)
		{
			TArray<UFOLDItemInstance*> Result;
			for (const auto& Item : Items.Items())
				if (Selection.Contains(Item->GetInstanceID())) Result.Add(Item);
			return Result;
		};
		auto Payment = Chosen(*To);
		auto Requested = Chosen(*From);
		const bool bValid = Payment.Num() + Requested.Num() == Selection.Num() && !Requested.IsEmpty();
		if (bValid && (bBarter ? UFOLDEconomy::Trade(To, From, Payment, Requested)
			: To->Exchange(From, {}, Requested)))
		{
			Selection.Reset();
			Exchange();
		}
		else Label(*WidgetTree, *Rows, TEXT("Проверьте цену и доступность вещей"));
	});
}

void UFOLDCharacterScreen::Creation()
{
	auto* Actor = Customer.Get();
	const auto* Instance = Actor ? Actor->CharacterExtension->GetCharacterInstance() : nullptr;
	if (!Instance || !Instance->CreationBudget() || GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat())
		return DeactivateWidget();
	Rows->ClearChildren();
	CommandBindings.Reset();
	const int32 Remaining = Instance->CreationBudget() - Draft.Total();
	Button(TEXT("Отмена"), [this] { DeactivateWidget(); });
	Label(*WidgetTree, *Rows, FString::Printf(TEXT("SPECIAL   Свободно очков %d"), Remaining));
	auto Attribute = [this, Remaining](const TCHAR* Caption, int32 FFOLDAttributes::* Field)
	{
		auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		Rows->AddChild(Line);
		auto Change = [&](int32 Step)
		{
			AddCommand(*WidgetTree, *Line, CommandBindings, Step > 0 ? TEXT(" + ") : TEXT(" − "), [this, Field, Step, Remaining]
			{
				if ((Step > 0 && Step > Remaining) || !FMath::IsWithinInclusive(Draft.*Field + Step, 1, 10)) return;
				Draft.*Field += Step;
				Creation();
			});
		};
		Change(-1);
		Label(*WidgetTree, *Line, FString::Printf(TEXT("   %s   %d   "), Caption, Draft.*Field));
		Change(1);
	};
	Attribute(TEXT("Сила"), &FFOLDAttributes::Strength);
	Attribute(TEXT("Восприятие"), &FFOLDAttributes::Perception);
	Attribute(TEXT("Выносливость"), &FFOLDAttributes::Endurance);
	Attribute(TEXT("Харизма"), &FFOLDAttributes::Charisma);
	Attribute(TEXT("Интеллект"), &FFOLDAttributes::Intelligence);
	Attribute(TEXT("Ловкость"), &FFOLDAttributes::Agility);
	Attribute(TEXT("Удача"), &FFOLDAttributes::Luck);
	const auto* Rules = GetDefault<UFOLDProgressionSettings>();
	const int32 Limit = Rules->Advancement.MaxTaggedSkills;
	Label(*WidgetTree, *Rows, FString::Printf(TEXT("Ключевые навыки   %d / %d"), DraftSkills.Num(), Limit));
	for (const auto& Formula : Rules->Skills)
	{
		const auto Tag = Formula.Skill;
		Button((DraftSkills.HasTagExact(Tag) ? TEXT("[+] ") : TEXT("[ ] ")) + Tag.ToString(), [this, Tag, Limit]
		{
			if (DraftSkills.HasTagExact(Tag)) DraftSkills.RemoveTag(Tag);
			else if (DraftSkills.Num() < Limit) DraftSkills.AddTag(Tag);
			Creation();
		});
	}
	if (!Remaining) Button(TEXT("Завершить создание"), [this]
	{
		auto* Player = Customer.Get();
		auto* Hero = Player ? Player->CharacterExtension->GetCharacterInstance() : nullptr;
		if (Hero && Player == Selected(*this) && !GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat()
			&& Hero->FinalizeCreation(Draft, DraftSkills)) DeactivateWidget();
	});
}
