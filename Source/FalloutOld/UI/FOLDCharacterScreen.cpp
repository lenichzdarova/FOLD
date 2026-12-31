#include "UI/FOLDCharacterConsole.h"

#include "UI/FOLDRetroCharacter.h"
#include "UI/SFOLDGenesis.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "Core/FOLDGameplayTags.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "TimerManager.h"
#include "Widgets/SNullWidget.h"

using namespace FOLDRetro;

void UFOLDCharacterScreen::OpenDraft(APlayerController* Controller, UFOLDCharacterDefinition& Type)
{
	if (auto* Root = UPrimaryGameLayout::GetPrimaryGameLayout(Controller))
		Root->PushWidgetToLayerStack<UFOLDCharacterScreen>(FOLDTags::LayerMenu, StaticClass(),
			[&Type](UFOLDCharacterScreen& Screen)
			{
				Screen.Page = EPage::Creation;
				Screen.DraftType = &Type;
			});
}

void UFOLDCharacterScreen::Open(APlayerController* Controller,EPage Initial,EFOLDCombatAction Mode)
{
	auto* Root = UPrimaryGameLayout::GetPrimaryGameLayout(Controller);
	if (!Root) return;
	Root->PushWidgetToLayerStack<UFOLDCharacterScreen>(FOLDTags::LayerMenu,StaticClass(),
		[Initial,Mode](UFOLDCharacterScreen& Screen)
		{
			Screen.Page = Initial;
			Screen.Aim = {};
			Screen.Aim.Action = Mode;
			Screen.Customer = Selected(Screen);
		});
}

TSharedRef<SWidget> UFOLDCharacterScreen::RebuildWidget()
{
	Super::RebuildWidget();
	return SAssignNew(Host,SBox);
}

void UFOLDCharacterScreen::ReleaseSlateResources(bool bReleaseChildren)
{
	Genesis.Reset();
	Host.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UFOLDCharacterScreen::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (!IsActivated()) return;
	if (auto* PC = GetOwningPlayer())
	{
		Selection = PC->FindComponentByClass<UFOLDSelectionComponent>();
		if (Selection.IsValid()) Selection->OnSelectionChanged.AddUObject(this,&ThisClass::ScheduleObservation);
	}
	GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->OnModeChanged.AddUniqueDynamic(this,&ThisClass::ModeChanged);
	Refresh();
}

void UFOLDCharacterScreen::NativeOnDeactivated()
{
	if (Selection.IsValid()) Selection->OnSelectionChanged.RemoveAll(this);
	Selection.Reset();
	if (auto* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(Watch);
		World->GetTimerManager().ClearTimer(QueuedObservation);
		if (auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>())
			Modes->OnModeChanged.RemoveDynamic(this,&ThisClass::ModeChanged);
	}
	if (Customer.IsValid()) Customer->Actions->OnFinished.RemoveDynamic(this,&ThisClass::Complete);
	if (Host) Host->SetContent(SNullWidget::NullWidget);
	Previous.Reset();
	Positions.Reset();
	Tiles.Reset();
	AcceptAmount = {};
	ExchangeSelection = {};
	StoredType.Reset();
	GoodsIndex = INDEX_NONE;
	Customer.Reset();
	Partner.Reset();
	Enemy.Reset();
	AttackSource.Reset();
	bPicked = false;
	bBarter = false;
	Inspected.Reset();
	Member.Invalidate();
	Skill = {};
	Perk = {};
	AttributeIndex = Detail = 0;
	Message.Reset();
	Pending.Invalidate();
	DraftType = nullptr;
	Genesis.Reset();
	Super::NativeOnDeactivated();
}

FReply UFOLDCharacterScreen::NativeOnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
	if (Event.GetKey()==EKeys::Escape || Event.GetKey()==EKeys::Gamepad_FaceButton_Right)
	{
		if (!Event.IsRepeat()) Back();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry,Event);
}

void UFOLDCharacterScreen::Navigate(EPage Next)
{
	if (Pending.IsValid() || Page==Next) return;
	const int32 Existing = Previous.Find(Next);
	if (Existing!=INDEX_NONE) Previous.SetNum(Existing);
	else Previous.Add(Page);
	Page = Next;
	Message.Reset();
	Refresh();
}

void UFOLDCharacterScreen::Back()
{
	if (Page == EPage::Amount) AcceptAmount = {};
	if (Genesis.IsValid() && Genesis->Back()) return;
	Genesis.Reset();
	if (Previous.IsEmpty()) return DeactivateWidget();
	Page = Previous.Pop();
	Message.Reset();
	Refresh();
}

void UFOLDCharacterScreen::ModeChanged(EFOLDPlayMode, EFOLDPlayMode)
{
	ScheduleObservation();
}

void UFOLDCharacterScreen::ScheduleObservation()
{
	// Party selection can navigate in the same call. Read the resulting page once it has settled.
	if (!IsActivated()) return;
	if (auto* World = GetWorld(); World && !World->GetTimerManager().TimerExists(QueuedObservation))
		QueuedObservation = World->GetTimerManager().SetTimerForNextTick(this,&ThisClass::Observe);
}

void UFOLDCharacterScreen::Observe()
{
	if (!IsActivated() || DraftType) return;
	auto* Actor = Selected(*this);
	if (Page==EPage::Transfer || (Page==EPage::Amount && Previous.Contains(EPage::Transfer)))
	{
		auto* To = Cast<AFOLDCharacter>(Partner.Get());
		const auto* Party = UFOLDStatics::GetPlayerParty(this);
		if (!Party || !Actor || Actor!=Customer.Get() || !Actor->GetEntityInstance() || !To || !To->GetEntityInstance()
			|| !Party->CanHandOver(Actor->GetEntityInstance()->GetInstanceID(),To->GetEntityInstance()->GetInstanceID()))
			return DeactivateWidget();
	}
	if (Page==EPage::Barter || Page==EPage::Loot
		|| (Page==EPage::Amount && (Previous.Contains(EPage::Loot) || Previous.Contains(EPage::Barter))))
	{
		if (!ExchangeAllowed()) DeactivateWidget();
		return;
	}
	if (Customer.IsStale() || Actor!=Customer.Get() || (Actor && !Actor->GetEntityInstance()))
	{
		if (!Actor || !Actor->GetEntityInstance() || Pending.IsValid()) return DeactivateWidget();
		Customer = Actor;
		Positions.Reset();
		Inspected.Reset();
		Enemy.Reset();
		bPicked = false;
		Member.Invalidate();
		Skill = {};
		Perk = {};
		Previous.Reset();
		Page = EPage::Sheet;
		Refresh();
		return;
	}
	if (Page==EPage::Target && Actor && !Pending.IsValid())
	{
		const auto Targets = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>()->EnemiesOf(Actor);
		const auto View = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>()->Preview(Actor,Targets.Contains(Enemy.Get()) ? Enemy.Get() : nullptr,Aim);
		if (View.Result!=LastAim.Result || View.Cost!=LastAim.Cost || View.Chance!=LastAim.Chance
			|| View.DamageOnHit!=LastAim.DamageOnHit || TargetCount!=Targets.Num() || bLiveTarget!=Targets.Contains(Enemy.Get())
			|| AttackSource.Get()!=FFOLDAttackOptions(*Actor).Source()) return Refresh();
	}
	if (Page==EPage::Inventory && Inspected.IsStale())
	{
		Inspected.Reset();
		return Refresh();
	}
	if (bInCombat!=GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat()) Refresh();
}

TSharedRef<SScrollBox> UFOLDCharacterScreen::PageList(FName Column)
{
	auto& Position = Positions.FindOrAdd(TPair<EPage, FName>(Page, Column));
	auto Rows = FOLDRetro::List();
	Rows->SetScrollOffset(Position.Offset);
	Position.Visible = Rows;
	return Rows;
}

void UFOLDCharacterScreen::RememberScroll()
{
	// Capture both mouse-wheel and arrow-button movement before replacing the content.
	for (auto& Pair : Positions)
	{
		auto& Position = Pair.Value;
		if (const auto Rows = Position.Visible.Pin()) Position.Offset = Rows->GetScrollOffset();
		Position.Visible.Reset();
	}
}

void UFOLDCharacterScreen::Refresh()
{
	if (!Host || !IsActivated()) return;
	RememberScroll();
	// These pages also depend on moving targets, reach, or an inspected item disappearing.
	auto& Timers = GetWorld()->GetTimerManager();
	const bool bObserveTarget = Page==EPage::Transfer || (Page==EPage::Amount && Partner.IsValid())
		|| Page==EPage::Target || Page==EPage::Loot || Page==EPage::Barter
		|| (Page==EPage::Inventory && Inspected.IsValid());
	if (bObserveTarget && !Timers.TimerExists(Watch)) Timers.SetTimer(Watch,this,&ThisClass::Observe,.25f,true);
	if (!bObserveTarget && Timers.TimerExists(Watch)) Timers.ClearTimer(Watch);
	bInCombat = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat();
	Tiles.Reset();
	auto* Actor = Customer.Get();
	switch (Page)
	{
	case EPage::Options: case EPage::Preferences: return Options();
	case EPage::Quick: return Quick();
	case EPage::Save: case EPage::Load: return PreviewSlots();
	case EPage::Loot: case EPage::Barter: return Exchange();
	case EPage::Transfer: return Transfer();
	default: break;
	}
	if (Page == EPage::Creation)
	{
		auto* Instance = Actor ? Actor->CharacterExtension->GetCharacterInstance() : nullptr;
		auto* Type = DraftType ? DraftType.Get() : Instance ? Cast<UFOLDCharacterDefinition>(Instance->GetDefinition()) : nullptr;
		if (!Type || !Type->Creation || !Type->Looks || (!DraftType && (bInCombat || !Instance->CreationBudget()
			|| Actor != UFOLDStatics::GetPlayerCharacter(this))))
		{
			Genesis.Reset();
			return Back();
		}
		if (Genesis) return;
		Host->SetContent(SAssignNew(Genesis, SFOLDGenesis, this, Type, DraftType != nullptr));
		RequestRefreshFocus();
		return;
	}
	Genesis.Reset();
	if (!Actor || !Actor->CharacterExtension->GetCharacterInstance()) return DeactivateWidget();
	switch (Page)
	{
	case EPage::Inventory: case EPage::UseOn: return Inventory(*Actor);
	case EPage::Sheet: return Sheet(Actor);
	case EPage::Target: return Targeting(*Actor);
	case EPage::Skilldex: return Skilldex(*Actor);
	case EPage::Perks: return Perks(*Actor);
	case EPage::Select: case EPage::Party: case EPage::Tactics: return Party(*Actor);
	case EPage::Status: case EPage::Journal: case EPage::CombatLog: case EPage::Archive: case EPage::Rest: return Journal();
	case EPage::World: case EPage::Town: case EPage::Automap: return Map();
	default: return Auxiliary();
	}
}

void UFOLDCharacterScreen::Display(FCanvasView& Canvas)
{
	Host->SetContent(Canvas.Finish(this));
	RequestRefreshFocus();
}

void UFOLDCharacterScreen::Submit(FFOLDCombatChoice Choice,AFOLDCharacter* Target)
{
	auto* Actor = Customer.Get();
	if (!Actor || Actor!=Selected(*this) || !Actor->GetEntityInstance() || Pending.IsValid()) return;
	if (Choice.IsAttack())
	{
		const FFOLDAttackOptions Modes(*Actor);
		if (Modes.Source()!=AttackSource.Get() || !Modes.Find(Choice.Action) || !Target || Enemy.Get()!=Target
			|| !GetWorld()->GetSubsystem<UFOLDCombatSubsystem>()->EnemiesOf(Actor).Contains(Target))
		{
			Message = TEXT("Цель или оружие изменились. Выберите заново.");
			return Refresh();
		}
	}
	FFOLDActionRequest Request;
	Request.ActionTag = FOLDTags::Attack;
	Request.Combat = Choice;
	if (Target) Request.Hit = FHitResult(Target,nullptr,Target->GetActorLocation(),FVector::UpVector);
	Dispatch(MoveTemp(Request),Choice.IsAttack());
}

void UFOLDCharacterScreen::Dispatch(FFOLDActionRequest Request, bool bClose)
{
	auto* Actor = Customer.Get();
	if (!Actor || Actor != Selected(*this) || Pending.IsValid()) return;
	Request.RequestID = FGuid::NewGuid();
	const auto Estimate = Actor->Actions->Preview(Request);
	if (Estimate.Result!=EFOLDActionResult::Success)
	{
		Message = Estimate.Reason;
		return Refresh();
	}
	Pending = Request.RequestID;
	bCloseOnSuccess = bClose;
	Actor->Actions->OnFinished.AddUniqueDynamic(this,&ThisClass::Complete);
	if (!Actor->Hero->Submit(Request).IsValid()) Complete(Request.RequestID,EFOLDActionResult::NotReady);
}

void UFOLDCharacterScreen::Complete(FGuid RequestID,EFOLDActionResult Result)
{
	if (!IsActivated() || !Pending.IsValid() || Pending != RequestID) return;
	Pending.Invalidate();
	if (Customer.IsValid()) Customer->Actions->OnFinished.RemoveDynamic(this,&ThisClass::Complete);
	const bool bSuccess = Result==EFOLDActionResult::Success;
	if (bSuccess && bCloseOnSuccess) return DeactivateWidget();
	Message = bSuccess ? FString() : Title(Result);
	if (bSuccess && Page==EPage::UseOn) return Back();
	Refresh();
}
