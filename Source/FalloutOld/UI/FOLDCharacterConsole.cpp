#include "UI/FOLDCharacterConsole.h"
#include "Core/FOLDCampaignSettings.h"
#include "Actions/FOLDActionComponent.h"
#include "Core/FOLDPlayModeSubsystem.h"

#include "Blueprint/WidgetTree.h"
#include "Character/FOLDCharacterInstance.h"
#include "Combat/FOLDCombatRules.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScaleBox.h"
#include "PlayerController/FOLDInteractionPresenter.h"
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
#include "World/FOLDWorldState.h"
#include "Story/FOLDJournal.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/Misc/FOLDParty.h"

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

	UButton* AddCommand(UWidgetTree& Tree, UPanelWidget& Panel, TArray<TObjectPtr<UFOLDConsoleBinding>>& CommandBindings,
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
		return Button;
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
	auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	WidgetTree->RootWidget = Scale;
	auto* Shell = WidgetTree->ConstructWidget<UBorder>();
	Shell->SetBrushColor(FLinearColor(.16f, .16f, .115f));
	Shell->SetPadding(FMargin(7.f));
	Scale->SetContent(Shell);
	auto* Rail = WidgetTree->ConstructWidget<UHorizontalBox>();
	Shell->SetContent(Rail);

	const FLinearColor Phosphor(.36f, .86f, .32f);
	const FLinearColor Amber(1.f, .61f, .19f);
	const FLinearColor Ivory(.96f, .89f, .67f);
	auto Module = [&](float Width)
	{
		auto* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(Width);
		Size->SetHeightOverride(118.f);
		Rail->AddChildToHorizontalBox(Size)->SetPadding(FMargin(3.f, 0.f));
		auto* Well = WidgetTree->ConstructWidget<UBorder>();
		Well->SetPadding(FMargin(8.f, 5.f));
		Well->SetBrushColor(FLinearColor(.009f, .016f, .012f));
		Size->SetContent(Well);
		auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>();
		Well->SetContent(Stack);
		return Stack;
	};
	auto Display = [&](UVerticalBox* Stack, const TCHAR* Value, int32 Points, FLinearColor Ink)
	{
		auto* Text = Label(*WidgetTree, *Stack, Value);
		auto Font = Text->GetFont();
		Font.Size = Points;
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(Ink));
		Text->SetClipping(EWidgetClipping::ClipToBounds);
		return Text;
	};
	auto Key = [&](UPanelWidget* Panel, const TCHAR* Title, TFunction<void()> Fn, bool bRed = false)
	{
		auto* Control = AddCommand(*WidgetTree, *Panel, CommandBindings, Title, MoveTemp(Fn));
		Control->SetBackgroundColor(bRed ? FLinearColor(.62f,.07f,.035f) : FLinearColor(.23f,.235f,.18f));
		CastChecked<UTextBlock>(Control->GetContent())->SetColorAndOpacity(FSlateColor(Ivory));
		if (auto* Cell = Cast<UVerticalBoxSlot>(Control->Slot))
		{
			Cell->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			Cell->SetPadding(FMargin(1.f));
		}
		if (auto* Cell = Cast<UHorizontalBoxSlot>(Control->Slot))
		{
			Cell->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			Cell->SetPadding(FMargin(1.f));
		}
		return Control;
	};

	auto* Monitor = Module(302.f);
	Identity = Display(Monitor, TEXT(""), 13, Amber);
	History = Display(Monitor, TEXT(""), 11, Phosphor);
	History->SetAutoWrapText(true);
	Monitor->SetClipping(EWidgetClipping::ClipToBounds);
	auto* Vitals = Module(202.f);
	Health = Display(Vitals, TEXT(""), 20, Ivory);
	Phase = Display(Vitals, TEXT(""), 12, Amber);
	PointsLabel = Display(Vitals, TEXT(""), 13, Phosphor);
	Lamps = WidgetTree->ConstructWidget<UHorizontalBox>();
	Vitals->AddChild(Lamps);
	for (int32 Index = 0; Index < 10; ++Index)
	{
		auto* Light = WidgetTree->ConstructWidget<UBorder>();
		Light->SetPadding(FMargin(7.f, 5.f));
		Lamps->AddChildToHorizontalBox(Light)->SetPadding(FMargin(2.f, 4.f));
	}

	auto* GearPanel = Module(300.f);
	WeaponLabel = Display(GearPanel, TEXT(""), 15, Ivory);
	AmmoLabel = Display(GearPanel, TEXT(""), 12, Amber);
	auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	GearPanel->AddChildToVerticalBox(Row)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	auto Action = [&](const TCHAR* Caption, EFOLDCombatAction Kind)
	{
		return Key(Row, Caption, [this, Kind]
		{
			FFOLDCombatChoice Choice;
			Choice.Action = Kind;
			Submit(Selected(*this), Choice);
		});
	};
	Action(TEXT("Смена руки"), EFOLDCombatAction::SwitchHand);
	Reload = Action(TEXT("Зарядить"), EFOLDCombatAction::Reload);
	auto* Tabs = Module(136.f);
	auto Tab = [&](UVerticalBox* Stack, const TCHAR* Caption, EFOLDConsolePage Page)
	{
		Key(Stack, Caption, [this, Page] { Open(Page); });
	};
	Tab(Tabs, TEXT("ВЕЩИ"), EFOLDConsolePage::Inventory);
	Tab(Tabs, TEXT("ПЕРСОНАЖ"), EFOLDConsolePage::Sheet);
	Tab(Tabs, TEXT("ЖУРНАЛ"), EFOLDConsolePage::Journal);
	auto* Turn = Module(128.f);
	Tab(Turn, TEXT("ПРИЦЕЛ"), EFOLDConsolePage::Targeting);
	EndTurnButton = Key(Turn, TEXT("ХОД"), [this]
	{
		auto* Combat = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
		auto* Actor = Selected(*this);
		if (Actor && Combat && Combat->HasEncounter() && Combat->GetActive() == Actor && Combat->CanAct(Actor)) Combat->EndTurn(Actor);
	}, true);
}

void UFOLDCharacterConsole::RecordNotice(const FText& Message)
{
	if (Message.IsEmpty()) return;
	Recent.Add(Message.ToString().Replace(TEXT("\n"), TEXT(" ")).Left(90));
	if (Recent.Num() > 3) Recent.RemoveAt(0);
	History->SetText(FText::FromString(FString::Join(Recent, TEXT("\n"))));
}

void UFOLDCharacterConsole::NativeConstruct()
{
	Super::NativeConstruct();
	if (auto* PC = GetOwningPlayer())
	{
		Presenter = PC->FindComponentByClass<UFOLDInteractionPresenter>();
		if (Presenter.IsValid()) Presenter->OnNotice.AddUObject(this, &ThisClass::RecordNotice);
	}
	Refresh();
	GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &ThisClass::Refresh, 0.25f, true);
}

void UFOLDCharacterConsole::NativeDestruct()
{
	if (Presenter.IsValid()) Presenter->OnNotice.RemoveAll(this);
	Presenter.Reset();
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
	auto Set = [](UTextBlock* Block, const FString& Value)
	{
		if (Block->GetText().ToString() != Value) Block->SetText(FText::FromString(Value));
	};
	Set(Identity, Actor->CharacterName());
	Set(Health, FString::Printf(TEXT("ОЗ %03.0f / %.0f"),
		ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute()),
		ASC->GetNumericAttribute(UFOLDHealthSet::GetMaxHealthAttribute())));
	const bool bCombat = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat();
	const bool bAct = bCombat && Fight && Fight->CanAct(Actor);
	const bool bTurns = bCombat && Fight && Fight->HasEncounter();
	EndTurnButton->SetIsEnabled(bTurns && bAct && Fight->GetActive() == Actor);
	Set(Phase, bTurns ? FString::Printf(TEXT("РАУНД %d"), Fight->GetRound())
		: FString(bCombat ? TEXT("БОЙ") : TEXT("ИССЛЕДОВАНИЕ")));
	const int32 Points = bAct ? FFOLDCostPlan::AvailableActionPoints(*ASC) : 0;
	Set(PointsLabel, bAct ? FString::Printf(TEXT("ОД  %d"), Points)
		: FString(bCombat ? TEXT("ОЖИДАНИЕ") : TEXT("ОД  —")));
	for (int32 Index = 0; Index < Lamps->GetChildrenCount(); ++Index)
	{
		CastChecked<UBorder>(Lamps->GetChildAt(Index))->SetBrushColor(
			Index < Points ? FLinearColor(.35f,.92f,.12f) : FLinearColor(.05f,.08f,.04f));
	}
	Set(WeaponLabel, FString(Gear.ActiveHand() == FOLDTags::MainHand ? TEXT("I    ") : TEXT("II   ")) + NameOf(Item));
	FString Info;
	if (Weapon && Weapon->Capacity > 0) Info = FString::Printf(TEXT("%02d / %02d   "), Item->GetRounds(), Weapon->Capacity);
	if (Weapon && !Weapon->Modes.IsEmpty()) Info += StaticEnum<EFOLDCombatAction>()->GetDisplayNameTextByValue(
		int64(Weapon->Modes[0].Action)).ToString();
	Set(AmmoLabel, Info);
	Reload->SetIsEnabled(Weapon && Weapon->Capacity > Item->GetRounds() && (!bCombat || bAct));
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
	const FString SlotName = GetDefault<UFOLDCampaignSettings>()->QuickSlotName;
	auto QuickSlot = [this, SlotName](bool bSave)
	{
		auto* Saves = GetWorld()->GetGameInstance()->GetSubsystem<UPersistentDataSubsystem>();
		if (!Saves) return;
		const auto Result = bSave ? Saves->SaveGame(SlotName) : Saves->LoadGame(SlotName);
		Label(*WidgetTree, *Rows, StaticEnum<EFOLDSlotResult>()->GetDisplayNameTextByValue(int64(Result)).ToString());
	};
	Button(FString::Printf(TEXT("Сохранить в %s"), *SlotName), [QuickSlot] { QuickSlot(true); });
	Button(FString::Printf(TEXT("Загрузить %s"), *SlotName), [QuickSlot] { QuickSlot(false); });
}

AFOLDCharacter* UFOLDCharacterScreen::SelectedActor() const
{
	return Selected(*this);
}

void UFOLDCharacterScreen::AddLine(const FString& Value)
{
	Label(*WidgetTree, *Rows, Value);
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
