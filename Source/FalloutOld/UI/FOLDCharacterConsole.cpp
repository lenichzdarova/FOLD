#include "UI/FOLDCharacterConsole.h"

#include "UI/FOLDRetroCharacter.h"
#include "Core/FOLDGameplayTags.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "TimerManager.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

using namespace FOLDRetro;

TSharedRef<SWidget> UFOLDCharacterConsole::RebuildWidget()
{
	Super::RebuildWidget();
	FFOLDRetroCanvas C(TEXT("HUD"));
	Values.Reset();
	Lamps.Reset();
	Digits.Reset();
	Ammo.Reset();
	auto Cell = [&](float X,float Y,float W,float H)
	{
		auto Box = SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center);
		C.Put(X,Y,W,H,Box);
		return Box;
	};
	Identity = Cell(15,13,185,15);
	History = List();
	C.Put(15,30,187,51,History.ToSharedRef());
	RenderHistory();

	C.Art(TEXT("HandButton"),219,2,30,30,false);
	Hand = C.Button(219,2,30,30,{},[this]{ Command(EFOLDCombatAction::SwitchHand); });
	using P = EFOLDConsolePage;
	C.Key(218,33,32,26,TEXT("ИНВ"),[this]{ Open(P::Inventory); });
	C.Art(TEXT("GearButton"),221,62,26,30,false);
	C.Button(220,61,28,32,{},[this]{ Open(P::Options); },true,TEXT("Настройки и сохранение"));
	for (int32 I=0; I<10; ++I) Lamps.Add(Cell(277+I*15,1,13,15));
	Item = Cell(286,22,101,70);
	PointsLabel = Cell(260,76,45,15);
	ModeLabel = Cell(387,20,45,17);
	Activate = Action(SNew(SBox),[this]
	{
		if (Mode == EFOLDCombatAction::Reload) Command(Mode);
		else Open(P::Target);
	});
	C.Put(255,17,178,81,SNew(SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
		.OnMouseButtonDown_Lambda([this](const FGeometry&,const FPointerEvent& E)
		{
			if (E.GetEffectingButton()!=EKeys::RightMouseButton) return FReply::Unhandled();
			Cycle();
			return FReply::Handled();
		})[Activate.ToSharedRef()]);
	for (int32 I=0; I<8; ++I) Ammo.Add(Cell(437,28+7*I,6,6));
	Reload = C.Button(433,23,14,64,{},[this]{ Command(EFOLDCombatAction::Reload); });
	C.Text(459,7,48,14,TEXT("HP"),11,Gold,true);
	C.Text(459,49,48,14,TEXT("AC"),11,Gold,true);
	for (int32 I=0; I<6; ++I) Digits.Add(Cell(465+I%3*15,20+I/3*42,16,24));
	C.Art(TEXT("SkillButton"),522,2,27,26,false);
	C.Button(521,2,30,26,{},[this]{ Open(P::Skilldex); },true,TEXT("Навыки"));
	C.Key(520,29,33,21,TEXT("КАР"),[this]{ Open(P::Automap); },true,TEXT("Карта"),9);
	C.Key(520,51,33,21,TEXT("ПЕР"),[this]{ Open(P::Sheet); },true,TEXT("Персонаж"),9);
	C.Key(520,73,33,21,TEXT("ПИП"),[this]{ Open(P::Journal); },true,TEXT("Терминал"),9);
	TurnLamp = Cell(589,7,17,17);
	C.Box(TEXT("Keycap"),572,25,49,26);
	EndTurn = C.Button(572,25,49,26,TEXT("ХОД"),[this]
	{
		auto* Fight = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
		auto* Actor = Selected(*this);
		if (Actor && Fight->HasEncounter() && Fight->GetActive()==Actor && Fight->CanAct(Actor))
			Fight->EndTurn(Actor);
		Refresh();
	},false,TEXT("Передать ход активного персонажа"));
	C.Box(TEXT("Keycap"),572,52,49,26);
	Combat = C.Button(572,52,49,26,TEXT("БОЙ"),[this]
	{
		if (!GetWorld()->GetSubsystem<UFOLDCombatSubsystem>()->HasEncounter())
			GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->ToggleCombatMode();
		Refresh();
	});
	return C.Finish(this);
}

void UFOLDCharacterConsole::ReleaseSlateResources(bool bReleaseChildren)
{
	History.Reset();
	Identity.Reset();
	Item.Reset();
	ModeLabel.Reset();
	PointsLabel.Reset();
	TurnLamp.Reset();
	EndTurn.Reset();
	Combat.Reset();
	Hand.Reset();
	Activate.Reset();
	Reload.Reset();
	Lamps.Reset();
	Ammo.Reset();
	Digits.Reset();
	Values.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UFOLDCharacterConsole::NativeConstruct()
{
	Super::NativeConstruct();
	if (auto* PC = GetOwningPlayer())
	{
		Selection = PC->FindComponentByClass<UFOLDSelectionComponent>();
		if (Selection.IsValid())
		{
			Selection->OnSelectionChanged.RemoveAll(this);
			Selection->OnSelectionChanged.AddUObject(this,&ThisClass::BindSubject);
		}
		Presenter = PC->FindComponentByClass<UFOLDInteractionPresenter>();
		if (Presenter.IsValid())
		{
			Presenter->OnNotice.RemoveAll(this);
			Presenter->OnNotice.AddUObject(this,&ThisClass::RecordNotice);
		}
	}
	GetWorld()->GetSubsystem<UFOLDCombatSubsystem>()->OnTurnChanged.AddUniqueDynamic(this,&ThisClass::TurnChanged);
	GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->OnModeChanged.AddUniqueDynamic(this,&ThisClass::ModeChanged);
	BindSubject();
}

void UFOLDCharacterConsole::UnbindSubject()
{
	if (auto* Actor = Subject.Get()) Actor->Actions->OnFinished.RemoveDynamic(this,&ThisClass::ActionFinished);
	if (auto* Bag = Inventory.Get()) Bag->OnActiveHandChanged().RemoveAll(this);
	if (auto* ASC = Attributes.Get())
	{
		for (const auto& Attribute : {UFOLDHealthSet::GetCurrentHealthAttribute(),
			UFOLDHealthSet::GetMaxHealthAttribute(), UFOLDActionPointSet::GetCurrentPointsAttribute()})
			ASC->GetGameplayAttributeValueChangeDelegate(Attribute).RemoveAll(this);
	}
	Inventory.Reset();
	Attributes.Reset();
	Subject.Reset();
	Source.Reset();
	Pending.Invalidate();
	Mode = EFOLDCombatAction::Default;
}

void UFOLDCharacterConsole::BindSubject()
{
	UnbindSubject();
	if (auto* Actor = Selected(*this))
	{
		Subject = Actor;
		Actor->Actions->OnFinished.AddUniqueDynamic(this,&ThisClass::ActionFinished);
		if (auto* Instance = Actor->CharacterExtension->GetCharacterInstance())
		{
			Inventory = Instance->Inventory;
			if (Inventory.IsValid()) Inventory->OnActiveHandChanged().AddUObject(this,&ThisClass::ScheduleRefresh);
		}
		Attributes = Actor->GetAbilitySystemComponent();
		if (auto* ASC = Attributes.Get())
		{
			for (const auto& Attribute : {UFOLDHealthSet::GetCurrentHealthAttribute(),
				UFOLDHealthSet::GetMaxHealthAttribute(), UFOLDActionPointSet::GetCurrentPointsAttribute()})
				ASC->GetGameplayAttributeValueChangeDelegate(Attribute).AddWeakLambda(this,
					[this](const FOnAttributeChangeData&) { ScheduleRefresh(); });
		}
	}
	Refresh();
}

void UFOLDCharacterConsole::ScheduleRefresh()
{
	// Wait for equipment and turn transactions to leave their mutation guards.
	if (auto* World = GetWorld(); World && !World->GetTimerManager().TimerExists(RefreshTimer))
		RefreshTimer = World->GetTimerManager().SetTimerForNextTick(this,&ThisClass::Refresh);
}

void UFOLDCharacterConsole::TurnChanged(AFOLDCharacter*) { ScheduleRefresh(); }
void UFOLDCharacterConsole::ModeChanged(EFOLDPlayMode, EFOLDPlayMode) { ScheduleRefresh(); }

void UFOLDCharacterConsole::ActionFinished(FGuid ID, EFOLDActionResult Result)
{
	if (ID.IsValid() && ID == Pending)
	{
		Pending.Invalidate();
		if (Result == EFOLDActionResult::Success) Mode = EFOLDCombatAction::Default;
		else RecordNotice(FText::FromString(Title(Result)));
	}
	ScheduleRefresh();
}

void UFOLDCharacterConsole::NativeDestruct()
{
	Recent.Reset();
	UnbindSubject();
	if (Selection.IsValid()) Selection->OnSelectionChanged.RemoveAll(this);
	Selection.Reset();
	if (Presenter.IsValid()) Presenter->OnNotice.RemoveAll(this);
	Presenter.Reset();
	if (auto* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimer);
		if (auto* Fight = World->GetSubsystem<UFOLDCombatSubsystem>())
			Fight->OnTurnChanged.RemoveDynamic(this,&ThisClass::TurnChanged);
		if (auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>())
			Modes->OnModeChanged.RemoveDynamic(this,&ThisClass::ModeChanged);
	}
	Super::NativeDestruct();
}

void UFOLDCharacterConsole::RecordNotice(const FText& Message)
{
	if (Message.IsEmpty()) return;
	Recent.Add(Message.ToString().Replace(TEXT("\r"),TEXT("")).Replace(TEXT("\n"),TEXT(" ")));
	if (Recent.Num()>100) Recent.RemoveAt(0);
	RenderHistory();
}

void UFOLDCharacterConsole::RenderHistory()
{
	if (!History) return;
	History->ClearChildren();
	// Measure wrapped entries before ScrollToEnd, including on the first frame of combat.
	for (const auto& Entry : Recent)
	{
		History->AddSlot()[SNew(SBox).MinDesiredHeight(30).ToolTipText(FText::FromString(Entry))
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("• ") + Entry))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular",15)).ColorAndOpacity(Green)
				.WrapTextAt(350.f).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
				.Visibility(EVisibility::HitTestInvisible)
			]];
	}
	History->ScrollToEnd();
}

void UFOLDCharacterConsole::Cycle()
{
	if (auto* Actor = Selected(*this)) Mode = NextMode(*Actor,Mode,true);
	Refresh();
}

void UFOLDCharacterConsole::Command(EFOLDCombatAction Kind)
{
	auto* Actor = Selected(*this);
	if (!Actor || Actor!=Subject.Get() || Pending.IsValid()) return;
	if (Kind==EFOLDCombatAction::Reload && Source.Get()!=FFOLDAttackOptions(*Actor).Source()) return Refresh();
	FFOLDActionRequest Request;
	Request.ActionTag = FOLDTags::Attack;
	Request.Combat.Action = Kind;
	const auto Check = Actor->Actions->Evaluate(Request);
	if (Check==EFOLDActionResult::Success)
	{
		Pending = Request.RequestID = FGuid::NewGuid();
		if (!Actor->Hero->Submit(Request).IsValid()) ActionFinished(Request.RequestID, EFOLDActionResult::NotReady);
	}
	else RecordNotice(FText::FromString(Title(Check)));
	Refresh();
}

void UFOLDCharacterConsole::Refresh()
{
	if (!Identity) return;
	auto* Actor = Selected(*this);
	const auto* Instance = Actor ? Actor->CharacterExtension->GetCharacterInstance() : nullptr;
	if (Actor!=Subject.Get() || (Instance && Instance->Inventory.Get()!=Inventory.Get())) return BindSubject();
	SetVisibility(Instance ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (!Instance) return;
	const auto& Gear = Instance->Inventory->Gear();
	auto* Held = Gear.Weapon();
	const auto* Gun = UFOLDWeaponUserComponent::ActiveWeapon(*Actor);
	const bool bMagazine = Held && Gun && Gun->Ammunition && Gun->Capacity>0;
	const FFOLDAttackOptions Options(*Actor);
	if (Actor!=Subject.Get() || Source.Get()!=Options.Source()
		|| (Mode==EFOLDCombatAction::Reload ? !bMagazine : !Options.Find(Mode))) Mode = EFOLDCombatAction::Default;
	Subject = Actor;
	Source = Options.Source();
	if (Mode==EFOLDCombatAction::Default)
		if (auto* Default = Options.Find(Mode)) Mode = Default->Action;
	auto TextCell = [&](const TSharedPtr<SBox>& Cell, const FString& Value,float Size,FLinearColor Ink)
	{
		auto& Old = Values.FindOrAdd(Cell.Get());
		if (Old!=Value)
		{
			Cell->SetContent(Line(Value,Size,Ink,true));
			Old = Value;
		}
	};
	auto Light = [&](const TSharedPtr<SBox>& Cell,FName Art)
	{
		auto& Old = Values.FindOrAdd(Cell.Get());
		if (Old!=Art.ToString())
		{
			Cell->SetContent(Image(Art,Cell==Item));
			Old = Art.ToString();
		}
	};
	const auto* Fight = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	const bool bCombat = Modes->IsInCombat();
	const bool bTurns = Fight->HasEncounter();
	const bool bAct = bCombat && Fight->CanAct(Actor);
	const bool bEnd = bTurns && bAct && Fight->GetActive()==Actor;
	const auto* ASC = Actor->GetAbilitySystemComponent();
	const int32 Points = bAct ? FFOLDCostPlan::AvailableActionPoints(*ASC) : 0;
	const int32 HP = FMath::RoundToInt(ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute()));
	const int32 AC = FFOLDCombatPlan::ArmorClass(*Instance);
	const FString Readout = FString::Printf(TEXT("%03d%03d"),FMath::Clamp(HP,0,999),FMath::Clamp(AC,0,999));
	for (int32 I=0; I<Digits.Num(); ++I)
	{
		TextCell(Digits[I],Readout.Mid(I,1),16,Ivory);
		Digits[I]->SetToolTipText(FText::FromString(I<3 ? HealthText(*Actor) : FString::FromInt(AC)));
	}
	const FString AP = bAct ? FString::Printf(TEXT("ОД %d"),Points) : FString(bCombat ? TEXT("ЖДЁМ") : TEXT("ОД —"));
	const FString Phase = bTurns ? FString::Printf(TEXT("   РАУНД %d"),Fight->GetRound()) : FString();
	TextCell(Identity,Actor->CharacterName()+Phase,10,Gold);
	TextCell(PointsLabel,AP,10,Gold);
	for (int32 I=0; I<Lamps.Num(); ++I)
	{
		Light(Lamps[I],I<Points ? TEXT("Glow") : TEXT("Dark"));
		Lamps[I]->SetToolTipText(FText::FromString(AP));
	}
	Light(TurnLamp,bEnd ? TEXT("TurnLamp") : TEXT("OffLight"));
	EndTurn->SetEnabled(bEnd);
	Combat->SetEnabled(!bTurns && !Modes->IsChangingMode());
	Combat->SetToolTipText(FText::FromString(bTurns ? TEXT("Бой закончится после столкновения")
		: bCombat ? TEXT("Выйти из боя") : TEXT("Войти в бой")));
	auto Available = [&](EFOLDCombatAction Kind)
	{
		FFOLDCombatChoice Choice;
		Choice.Action = Kind;
		return Fight->Preview(Actor,nullptr,Choice).Result==EFOLDActionResult::Success;
	};
	const FString Grip = Gear.ActiveHand()==FOLDTags::MainHand ? TEXT("I") : TEXT("II");
	Hand->SetEnabled(!Pending.IsValid() && Instance->Inventory->CanSwitchHand() && Available(EFOLDCombatAction::SwitchHand));
	Hand->SetToolTipText(FText::FromString(TEXT("Сменить руку · ")+Grip));
	const auto* Theme = UFOLDRetroTheme::Get();
	Light(Item,Held && Theme ? Theme->Art(Held->GetDefinition()) : FName(TEXT("Fist")));
	const FString Caption = Mode==EFOLDCombatAction::Default ? TEXT("—") : Title(Mode).ToUpper();
	TextCell(ModeLabel,Caption,10,Gold);
	Activate->SetToolTipText(FText::FromString(Grip+TEXT(" · ")+ItemName(Held)+TEXT(" · ")+Caption+
		TEXT("\nЛКМ — действие, ПКМ — смена режима\n")+AP));
	Activate->SetEnabled(!Pending.IsValid());
	const int32 Rounds = bMagazine ? Held->GetRounds() : 0;
	const int32 Filled = bMagazine ? FMath::CeilToInt(8.f*Rounds/Gun->Capacity) : 0;
	for (int32 I=0; I<Ammo.Num(); ++I) Light(Ammo[I],I>=8-Filled ? TEXT("AmmoFull") : TEXT("AmmoEmpty"));
	Reload->SetEnabled(!Pending.IsValid() && bMagazine && Available(EFOLDCombatAction::Reload));
	Reload->SetToolTipText(FText::FromString(bMagazine ? FString::Printf(TEXT("Перезарядить · %d / %d"),Rounds,Gun->Capacity)
		: FString(TEXT("Нет магазина"))));
}

void UFOLDCharacterConsole::Open(EFOLDConsolePage Page)
{
	if (Page==EFOLDConsolePage::Target && Subject.Get()!=Selected(*this)) return Refresh();
	if (!UFOLDPrimaryGameLayout::BlocksGameplay(GetOwningPlayer()))
		UFOLDCharacterScreen::Open(GetOwningPlayer(),Page,Mode);
}
