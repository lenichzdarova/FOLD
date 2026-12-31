#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Character/FOLDCharacterInstance.h"
#include "Entities/FOLDEntitySpawnSubsystem.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Core/Misc/FOLDStatics.h"
#include "Dialogue/FOLDDialogueScreen.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "PlayerController/FOLDNavigationPreview.h"
#include "AIController.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "GameplayActors/FOLDCharacter.h"
#include "HAL/IConsoleManager.h"
#include "Items/FOLDItem.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "PlayerController/FOLDPlayerView.h"
#include "UObject/UObjectIterator.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "Engine/GameInstance.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "SaveGame/FOLDSaveGame.h"
#include "Story/FOLDJournal.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SScrollBox.h"
#include "World/FOLDWorldState.h"
#include "UI/FOLDCharacterConsole.h"
#include "UI/FOLDInteractionPopup.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "UI/FOLDStartMenu.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Widgets/SWindow.h"
#include "Widgets/SViewport.h"
#include "World/FOLDWorldObjects.h"
#include "World/FOLDCommunity.h"

namespace FOLDPlayProbe
{
	// Editor-only fixture. Keep campaign assets unchanged and recruit through the normal limit.
	bool MakeSquad(UWorld& World)
	{
		auto* Party = UFOLDStatics::GetPlayerParty(&World);
		auto* Registry = World.GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
		auto* State = World.GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>();
		auto* Spawner = World.GetSubsystem<UFOLDEntitySpawnSubsystem>();
		if (!Party || Party->GetMembers().Num() != 1 || !State || !Spawner || !Registry) return false;
		auto* Player = Registry->FindCharacter(Party->GetPlayerID());
		if (!Player || !Player->GetRepresentation()) return false;
		if (Player->ReadStats().CompanionLimit < 5)
		{
			const auto* Type = Cast<UFOLDCharacterDefinition>(Player->GetDefinition());
			if (!Type) return false;
			auto Draft = Type->NewDraft();
			Draft.Attributes.Charisma = 10;
			for (int32 I = 0; I < 3; ++I) Draft.TaggedSkills.AddTag(GetDefault<UFOLDProgressionSettings>()->Skills[I].Skill);
			if (!Player->FinalizeCreation(Draft) || Player->ReadStats().CompanionLimit < 5) return false;
		}
		const TCHAR* Types[] = { TEXT("DA_FieldMedic"), TEXT("DA_RangeHero"), TEXT("DA_Player"),
			TEXT("DA_Merchant"), TEXT("DA_CheckpointGuard") };
		const FVector Origin = Player->GetRepresentation()->GetActorLocation();
		for (int32 I = 0; I < UE_ARRAY_COUNT(Types); ++I)
		{
			const FString Path = FString::Printf(TEXT("/Game/Characters/Definitions/%s.%s"), Types[I], Types[I]);
			auto* Type = LoadObject<UFOLDCharacterDefinition>(nullptr, *Path);
			if (!Type) return false;
			auto* Instance = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
			const FVector Delta(140 * (I/3), (I%3 - 1) * 145, 0);
			if (!Instance || !Spawner->SpawnCharacter(Instance, nullptr, FTransform(Origin + Delta + FVector(135,0,0)))
				|| !State->SetCompanion(Instance, true)) return false;
		}
		return true;
	}

	void DescribeOrder(UWorld& World)
	{
		const auto* Party = UFOLDStatics::GetPlayerParty(&World);
		if (!Party) return;
		const auto Roster = Party->GetMembers();
		const auto* Area = World.GetSubsystem<UFOLDCommunity>();
		if (Area) UE_LOG(LogTemp, Display, TEXT("FOLD march checks=%d moves=%d column=%d"), Area->SlotChecks, Area->MarchCommands,
			Area->Adapted(Party->GetOrder().Active));
		const auto& Order = Party->GetOrder();
		auto Label = [&Roster](FGuid ID) { return TCHAR('A' + Roster.Find(ID)); };
		FString State;
		for (const auto& Group : Order.Groups)
		{
			if (!State.IsEmpty()) State += TEXT(" / ");
			for (FGuid ID : Group.Members) State.AppendChar(Label(ID));
			State += FString::Printf(TEXT(":%c:%d"), Label(Group.Leader), int32(Group.Formation));
		}
		UE_LOG(LogTemp, Display, TEXT("FOLD order %s active=%c rev=%llu valid=%d"), *State, Label(Order.Active),
			Party->GetRevision(), Order.Matches(Roster));
		auto* PC = World.GetFirstPlayerController();
		const auto* Selection = PC ? PC->FindComponentByClass<UFOLDSelectionComponent>() : nullptr;
		auto* ActorNow = Selection ? Cast<AFOLDCharacter>(Selection->GetSelected()) : nullptr;
		auto* Camera = PC ? PC->GetViewTarget() : nullptr;
		auto* Fight = World.GetSubsystem<UFOLDCombatSubsystem>();
		if (Fight && Fight->HasEncounter())
		{
			const auto* Current = Fight->GetActive();
			UE_LOG(LogTemp, Display, TEXT("FOLD initiative %s round=%d"), *GetNameSafe(Current), Fight->GetRound());
			for (FGuid ID : Roster)
			{
				auto* Member = UFOLDStatics::PartyActor(&World, ID);
				if (!Member) continue;
				auto* ASC = Member->GetAbilitySystemComponent();
				UE_LOG(LogTemp, Display, TEXT("FOLD turn %c act=%d active=%d AP=%.0f HP=%.0f"),
					Label(ID),Fight->CanAct(Member),Current==Member,
					ASC->GetNumericAttribute(UFOLDActionPointSet::GetCurrentPointsAttribute()),
					ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute()));
			}
		}
		if (ActorNow && ActorNow->GetEntityInstance() && Camera)
			UE_LOG(LogTemp, Display, TEXT("FOLD control %c camera=%s atHero=%d"),
				Label(ActorNow->GetEntityInstance()->GetInstanceID()), *GetNameSafe(Camera),
				FVector::Dist2D(Camera->GetActorLocation(),ActorNow->GetActorLocation()) < 2.);
		int32 Cameras = 0, Panels = 0, Subjects = 0, Stale = 0;
		for (TActorIterator<AFOLDPlayerView> It(&World); It; ++It) ++Cameras;
		for (TObjectIterator<UFOLDCharacterConsole> It; It; ++It)
		{
			if (It->GetWorld() != &World || !It->GetCachedWidget().IsValid()) continue;
			++Panels;
			for (FGuid ID : Roster)
			{
				auto* Actor = UFOLDStatics::PartyActor(&World, ID);
				auto* ASC = Actor ? Actor->GetAbilitySystemComponent() : nullptr;
				if (!ASC || !ASC->GetGameplayAttributeValueChangeDelegate(UFOLDHealthSet::GetCurrentHealthAttribute())
					.IsBoundToObject(*It)) continue;
				++Subjects;
				if (Actor != ActorNow) ++Stale;
			}
		}
		UE_LOG(LogTemp, Display, TEXT("FOLD watch cameras=%d consoles=%d observed=%d stale=%d"),
			Cameras,Panels,Subjects,Stale);
		for (FGuid ID : Roster)
		{
			const auto* Actor = UFOLDStatics::PartyActor(&World, ID);
			if (Actor) UE_LOG(LogTemp, Display, TEXT("FOLD member %c %s %s move=%d dead=%d stranded=%d"), Label(ID),
				*ID.ToString(), *Actor->GetActorLocation().ToCompactString(), Actor->Actions->GetActiveID().IsValid(),
				Actor->Health->bDead, Area && Area->IsStranded(*Actor));
		}
	}

	void Snapshot(UWorld* World)
	{
		auto* Game = World->GetGameInstance();
		auto* Save = NewObject<UFOLDSaveGame>();
		Game->GetSubsystem<UFOLDWorldStateSubsystem>()->CaptureSave(*Save);
		Game->GetSubsystem<UFOLDJournal>()->CaptureSave(*Save);
		const auto& Sim = Save->Simulation;
		const auto* Party = UFOLDStatics::GetPlayerParty(World);
		UE_LOG(LogTemp, Display, TEXT("FOLD snapshot map=%s minutes=%lld leader=%s karma=%d settlers=%d facts=%s quests=%d events=%d"),
			*World->GetName(), Sim.Minutes, Party ? *Party->GetPlayerID().ToString() : TEXT("-"), Sim.Karma,
			Sim.Reputation.FindRef(FOLDTags::Settlers), *Sim.Facts.ToStringSimple(), Save->Stories.Num(), Sim.Events.Num());
		if (Party)
			for (const FGuid ID : Party->GetMembers())
				UE_LOG(LogTemp, Display, TEXT("FOLD snapshot party=%s"), *ID.ToString());
		for (TActorIterator<AFOLDCharacter> It(World); It; ++It)
		{
			const auto* Instance = It->CharacterExtension->GetCharacterInstance();
			if (!Instance || !Instance->Inventory) continue;
			const FString ID = Instance->GetInstanceID().ToString();
			UE_LOG(LogTemp, Display, TEXT("FOLD snapshot id=%s name=%s xp=%d items=%d"),
				*ID, *It->CharacterName(), Instance->Progression.Experience, Instance->Inventory->Items().Num());
			for (const auto& Item : Instance->Inventory->Items())
				if (Item)
					UE_LOG(LogTemp, Display, TEXT("FOLD snapshot owner=%s item=%s amount=%d guid=%s rounds=%d drawn=%d"),
						*ID, *GetNameSafe(Item->GetDefinition()), Item->GetQuantity(), *Item->GetInstanceID().ToString(),
						Item->GetRounds(), Instance->Inventory->Gear().Weapon() == Item);
		}
		for (const auto& Entry : Save->Stories)
			UE_LOG(LogTemp, Display, TEXT("FOLD snapshot story=%s stage=%s"), *Entry.Key.ToString(), *Entry.Value.Current.ToString());
		for (const auto& Event : Sim.Events)
			UE_LOG(LogTemp, Display, TEXT("FOLD snapshot event=%s due=%lld"), *Event.ID.ToString(), Event.Due);
	}

	using EPage = EFOLDConsolePage;
	const TMap<FString,EPage>& Pages()
	{
		static const TMap<FString,EPage> All = {
			{TEXT("Inventory"), EPage::Inventory},
			{TEXT("UseOn"), EPage::UseOn},
			{TEXT("Sheet"), EPage::Sheet},
			{TEXT("Creation"), EPage::Creation},
			{TEXT("Perks"), EPage::Perks},
			{TEXT("Select"), EPage::Select},
			{TEXT("Target"), EPage::Target},
			{TEXT("Skilldex"), EPage::Skilldex},
			{TEXT("Status"), EPage::Status},
			{TEXT("Journal"), EPage::Journal},
			{TEXT("CombatLog"), EPage::CombatLog},
			{TEXT("Rest"), EPage::Rest},
			{TEXT("Archive"), EPage::Archive},
			{TEXT("World"), EPage::World},
			{TEXT("Town"), EPage::Town},
			{TEXT("Automap"), EPage::Automap},
			{TEXT("Options"), EPage::Options},
			{TEXT("Preferences"), EPage::Preferences},
			{TEXT("Amount"), EPage::Amount},
			{TEXT("Timer"), EPage::Timer},
			{TEXT("Party"), EPage::Party},
			{TEXT("Quick"), EPage::Quick},
			{TEXT("Name"), EPage::Name},
			{TEXT("Age"), EPage::Age},
			{TEXT("Gender"), EPage::Gender},
			{TEXT("Tactics"), EPage::Tactics},
			{TEXT("Save"), EPage::Save},
			{TEXT("Load"), EPage::Load},
		};
		return All;
	}

	void Run(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->WorldType != EWorldType::PIE || Args.IsEmpty()) return;
		// A transit map can have a navigation mesh before a party arrives.
		if (Args[0] == TEXT("Path") && Args.Num() == 7)
		{
			const auto Point = [&Args](int32 Index)
			{
				return FVector(FCString::Atod(*Args[Index]), FCString::Atod(*Args[Index + 1]), FCString::Atod(*Args[Index + 2]));
			};
			const auto* Route = UNavigationSystemV1::FindPathToLocationSynchronously(World, Point(1), Point(4));
			UE_LOG(LogTemp, Display, TEXT("FOLD probe path valid=%d partial=%d length=%.2f"),
				Route && Route->IsValid(), Route && Route->IsPartial(), Route ? Route->GetPathLength() : 0.);
			return;
		}
		auto* PC = World->GetFirstPlayerController();
		auto* Root = PC ? UPrimaryGameLayout::GetPrimaryGameLayout(PC) : nullptr;
		if (!Root) return;
		const auto& Op = Args[0];
		auto* View = World->GetGameViewport();
		if (Args.Num() == 2 && View && (Op == TEXT("Press") || Op == TEXT("Release") || Op == TEXT("Held")))
		{
			const FKey Key(*Args[1]);
			if (!Key.IsValid()) return;
			if (Op != TEXT("Held"))
			{
				const bool bPress = Op == TEXT("Press");
				PC->InputKey(FInputKeyEventArgs(View->Viewport, INPUTDEVICEID_NONE, Key,
					bPress ? IE_Pressed : IE_Released, bPress ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
			}
			UE_LOG(LogTemp, Display, TEXT("FOLD key %s %s held=%d"), *Op, *Args[1], PC->IsInputKeyDown(Key));
			return;
		}
		if (Op == TEXT("SpawnPeer") && Args.Num() == 2)
		{
			for (TActorIterator<AFOLDCharacter> It(World); It; ++It)
			{
				if (It->GetActorLabel() != Args[1] || !It->GetEntityInstance()) continue;
				auto* Definition = Cast<UFOLDCharacterDefinition>(It->GetEntityInstance()->GetDefinition());
				if (!Definition) return;
				auto* Registry = World->GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
				auto* Instance = Registry->ResolveCharacter(FGuid::NewGuid(), Definition);
				auto* Peer = World->GetSubsystem<UFOLDEntitySpawnSubsystem>()->SpawnCharacter(Instance, nullptr,
					FTransform(It->GetActorLocation() + FVector(180., 0., 0.)));
				if (Peer) Peer->SetActorLabel(TEXT("Peer"), false);
				return;
			}
			return;
		}
		if (Op == TEXT("Squad"))
		{
			const bool bReady = MakeSquad(*World);
			UE_LOG(LogTemp, Display, TEXT("FOLD squad ready=%d"), bReady);
			DescribeOrder(*World);
			return;
		}
		if (Op == TEXT("Order"))
		{
			auto* Party = UFOLDStatics::GetPlayerParty(World);
			const auto Members = Party ? Party->GetMembers() : TArray<FGuid>();
			auto ID = [&](int32 N)
			{
				int32 Index = Args.IsValidIndex(N) && Args[N].Len() == 1 ? Args[N][0] - 'A' : INDEX_NONE;
				return Members.IsValidIndex(Index) ? Members[Index] : FGuid();
			};
			if (Party && Args.Num() > 1)
			{
				if (Args[1] == TEXT("Finish"))
				{
					auto* Fight = World->GetSubsystem<UFOLDCombatSubsystem>();
					auto* Member = UFOLDStatics::PartyActor(World,ID(2));
					if (Fight && Member)
						for (auto* Other : Fight->EnemiesOf(Member))
							Other->GetAbilitySystemComponent()->SetNumericAttributeBase(UFOLDHealthSet::GetCurrentHealthAttribute(),0.f);
				}
				if (Args[1] == TEXT("Stun") || Args[1] == TEXT("Wound"))
				{
					FFOLDConditionState State;
					State.Type = Args[1] == TEXT("Stun") ? EFOLDConditionType::Unconscious : EFOLDConditionType::Crippled;
					State.Part = EFOLDBodyPart::LeftArm;
					State.RemainingTurns = 2;
					if (auto* Target = UFOLDStatics::PartyActor(World,ID(2))) Target->Combat->ApplyCondition(State);
				}
				if (Args[1] == TEXT("Health") && Args.Num() == 4)
				{
					auto* Target = UFOLDStatics::PartyActor(World,ID(2));
					if (auto* ASC = Target ? Target->GetAbilitySystemComponent() : nullptr)
						ASC->SetNumericAttributeBase(UFOLDHealthSet::GetCurrentHealthAttribute(),FCString::Atof(*Args[3]));
				}
				if (Args[1] == TEXT("Detach")) Party->Detach(ID(2));
				if (Args[1] == TEXT("After")) Party->Insert(ID(2), ID(3), true);
				if (Args[1] == TEXT("Toggle")) Party->ToggleLinks();
				if (Args[1] == TEXT("Lead"))
					if (auto* Local = PC->FindComponentByClass<UFOLDSelectionComponent>())
						Local->SelectMember(UFOLDStatics::PartyActor(World, ID(2)));
			}
			DescribeOrder(*World);
			return;
		}
		if (Op == TEXT("Snapshot"))
		{
			Snapshot(World);
			return;
		}
		if (Op == TEXT("Shot") && Args.Num()==2)
		{
			for (TCHAR Ch : Args[1]) if (!FChar::IsAlnum(Ch) && Ch!='_') return;
			const FString Out = FPaths::ProjectSavedDir()/TEXT("Automation/PIE");
			IFileManager::Get().MakeDirectory(*Out,true);
			FScreenshotRequest::RequestScreenshot(Out/(Args[1]+TEXT(".png")),true,false,false,FIntRect(),true);
			return;
		}
		if (Op == TEXT("Size") && Args.Num()==3 && View && View->GetWindow())
		{
			View->GetWindow()->Resize(FVector2D(FMath::Clamp(FCString::Atoi(*Args[1]),800,3840),
				FMath::Clamp(FCString::Atoi(*Args[2]),600,2160) - FMath::RoundToInt(View->Viewport->GetSizeXY().Y - View->GetWindow()->GetClientSizeInScreen().Y)));
			return;
		}
		// Exercise the real Slate focus path after releasing/cancelling a portrait.
		// Never dispatch a shortcut into the editor or another window.
		if (Op == TEXT("ViewportKey") && Args.Num() == 2 && View)
		{
			auto& Slate = FSlateApplication::Get();
			const FKey Key(*Args[1]);
			const auto Focused = Slate.GetKeyboardFocusedWidget();
			const bool bReady = Focused && Focused == View->GetGameViewportWidget();
			UE_LOG(LogTemp, Display, TEXT("FOLD viewport key=%s focused=%d"), *Args[1], bReady);
			if (bReady && (Key == EKeys::G || Key == EKeys::F1 || Key == EKeys::F2 || Key == EKeys::F3
				|| Key == EKeys::F4 || Key == EKeys::F5 || Key == EKeys::F6))
			{
				Slate.ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
				Slate.ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
			}
			return;
		}
		if (Op == TEXT("EscapeDrag"))
		{
			auto& Slate = FSlateApplication::Get();
			const auto Focused = Slate.GetKeyboardFocusedWidget();
			if (Focused && Focused->HasMouseCapture() && Focused->GetType() == FName(TEXT("SFOLDPartyColumn")))
			{
				Slate.ProcessKeyDownEvent(FKeyEvent(EKeys::Escape, FModifierKeysState(),0,false,0,0));
				Slate.ProcessKeyUpEvent(FKeyEvent(EKeys::Escape, FModifierKeysState(),0,false,0,0));
				UE_LOG(LogTemp, Display, TEXT("FOLD escape captured=%d"),Focused->HasMouseCapture());
			}
			return;
		}
		const bool bDrag = (Op == TEXT("Drag") || Op == TEXT("Pull")) && Args.Num() == 5;
		const bool bWheel = Op == TEXT("Wheel") && Args.Num() == 4;
		if ((bWheel || bDrag || ((Op == TEXT("Left") || Op == TEXT("Right") || Op == TEXT("Double") || Op == TEXT("Drop")) && Args.Num() == 3)) && View && View->GetWindow())
		{
			// Limit synthetic input to the current PIE window, even with several editors running.
			const auto Window = View->GetWindow().ToSharedRef();
			const FVector2D Local(FCString::Atof(*Args[1]),FCString::Atof(*Args[2]));
			const FVector2D Position = FVector2D(Window->GetClientRectInScreen().GetTopLeft()) + Local;
			auto& Slate = FSlateApplication::Get();
			const FWidgetPath Path = Slate.LocateWindowUnderMouse(Position,{Window});
			if (!Path.IsValid() || Path.GetWindow()!=Window) return;
			if (Slate.IsDragDropping()) return;
			const FKey Button = Op == TEXT("Right") ? EKeys::RightMouseButton : EKeys::LeftMouseButton;
			const TSet<FKey> Held{Button}, Released;
			const FPointerEvent Move(0,Position,Position,Released,EKeys::Invalid,0.f,FModifierKeysState());
			Slate.RoutePointerMoveEvent(Path,Move,false);
			if (bWheel)
			{
				const float Delta = FCString::Atof(*Args[3]);
				if (Delta != 0.f)
				{
					const FPointerEvent Wheel(0,Position,Position,Released,EKeys::MouseWheelAxis,Delta,FModifierKeysState());
					Slate.RouteMouseWheelOrGestureEvent(Path, Wheel);
				}
				for (int32 Index = 0; Index < Path.Widgets.Num(); ++Index)
				{
					const auto& Entry = Path.Widgets[Index];
					if (Entry.Widget->GetType() != FName(TEXT("SScrollBox"))) continue;
					const auto Rows = StaticCastSharedRef<SScrollBox>(Entry.Widget);
					UE_LOG(LogTemp, Display, TEXT("FOLD probe wheel delta=%.1f offset=%.1f end=%.1f"),
						Delta, Rows->GetScrollOffset(), Rows->GetScrollOffsetOfEnd());
				}
				return;
			}
			const FPointerEvent Down(0,Position,Position,Held,Button,0.f,FModifierKeysState());
			const FVector2D End = bDrag ? FVector2D(Window->GetClientRectInScreen().GetTopLeft())
				+ FVector2D(FCString::Atof(*Args[3]), FCString::Atof(*Args[4])) : Position;
			const FWidgetPath Destination = bDrag ? Slate.LocateWindowUnderMouse(End, {Window}) : Path;
			if (!Destination.IsValid() || Destination.GetWindow() != Window) return;
			const bool bDown = Op == TEXT("Drop") || (Op == TEXT("Double") ? Slate.RoutePointerDoubleClickEvent(Path,Down)
				: Slate.RoutePointerDownEvent(Path, Down)).IsEventHandled();
			FVector2D Previous = Position;
			if (bDrag)
			{
				// Exceed the drag threshold over the source, then cross to the drop target.
				const FVector2D Start = Position + (End - Position).GetSafeNormal() * 12.0;
				Slate.RoutePointerMoveEvent(Path, FPointerEvent(0, Start, Position, Held, EKeys::Invalid, 0.f, FModifierKeysState()), false);
				Slate.RoutePointerMoveEvent(Destination, FPointerEvent(0, End, Start, Held, EKeys::Invalid, 0.f, FModifierKeysState()), false);
				Previous = End;
				UE_LOG(LogTemp, Display, TEXT("FOLD probe drag active=%d target=%s"), Slate.IsDragDropping(),
					*Destination.GetLastWidget()->GetTypeAsString());
			}
			if (Op == TEXT("Pull")) return;
			const FPointerEvent Up(0, End, Previous, Released, Button, 0.f, FModifierKeysState());
			const bool bUp = Slate.RoutePointerUpEvent(Destination, Up).IsEventHandled();
			UE_LOG(LogTemp,Display,TEXT("FOLD probe click %s leaf=%s down=%d up=%d"),
				*Local.ToString(),*Path.GetLastWidget()->GetTypeAsString(),bDown,bUp);
			return;
		}
		// Invalidate an offer while its UI is active, without direct writes to the selected rows.
		if (Op == TEXT("MarketTest") && Args.Num()==2)
		{
			if (Args[1]==TEXT("Reputation"))
			{
				FFOLDConsequence Change;
				Change.Faction = FOLDTags::Settlers;
				Change.ReputationDelta = 10;
				const bool bChanged = World->GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>()->Apply(Change);
				UE_LOG(LogTemp, Display, TEXT("FOLD probe M2 reputation=%d"), bChanged);
				return;
			}
			for (TActorIterator<AFOLDCharacter> It(World); It; ++It)
			{
				if (It->GetActorLabel()!=Args[1]) continue;
				auto* Seller = It->CharacterExtension->GetCharacterInstance();
				auto* Stock = LoadObject<UFOLDItemDefinition>(nullptr,TEXT("/Game/Items/DA_Serum.DA_Serum"));
				const bool bSold = Seller && Stock && Seller->Inventory->Consume(Stock,1);
				UE_LOG(LogTemp, Display, TEXT("FOLD probe M2 stock changed=%d"), bSold);
				break;
			}
			return;
		}
		for (FGameplayTag Layer : {FOLDTags::LayerModal.GetTag(),FOLDTags::LayerMenu.GetTag(),
			FOLDTags::LayerDialogue.GetTag(),FOLDTags::LayerGameMenu.GetTag()})
		{
			auto* Stack = Root->GetLayerWidget(Layer);
			auto* Active = Stack ? Stack->GetActiveWidget() : nullptr;
			if (!Active) continue;
			if (Op == TEXT("Review"))
			{
				if (auto* Talk = Cast<UFOLDDialogueScreen>(Active)) Talk->Review();
			}
			else if (Op == TEXT("Type") && Args.Num() == 2 && Active->IsA<UFOLDCharacterScreen>())
			{
				auto& App = FSlateApplication::Get();
				auto Focused = App.GetKeyboardFocusedWidget();
				if (!Focused || Focused->GetType() != TEXT("SEditableText")) return;
				int32 Handled = 0;
				for (TCHAR Letter : Args[1])
					Handled += App.ProcessKeyCharEvent(FCharacterEvent(Letter,FModifierKeysState(),0,false)) ? 1 : 0;
				UE_LOG(LogTemp, Display, TEXT("FOLD probe characters handled=%d/%d"), Handled, Args[1].Len());
			}
			else if (Op == TEXT("Key") && Args.Num()==2)
			{
				const FKey Key(*Args[1]);
				auto Slate = Active->TakeWidget();
				const auto Reply = Slate->OnKeyDown(Slate->GetCachedGeometry(),FKeyEvent(Key,FModifierKeysState(),0,false,0,0));
				UE_LOG(LogTemp,Display,TEXT("FOLD probe key=%s handled=%d"),*Args[1],Reply.IsEventHandled());
			}
			else if (Op == TEXT("Close")) Active->DeactivateWidget();
			else if (Op == TEXT("CloseSource") && Active->IsA<UFOLDRetroConfirm>())
			{
				auto* Menu = Root->GetLayerWidget(FOLDTags::LayerMenu);
				if (Menu && Menu->GetActiveWidget()) Menu->GetActiveWidget()->DeactivateWidget();
			}
			else if (Op == TEXT("Confirm"))
				UFOLDRetroConfirm::Ask(*Active,TEXT("ПОДТВЕРЖДЕНИЕ"),TEXT("Проверка возврата фокуса"),[]{});
			else if (Op == TEXT("State"))
				UE_LOG(LogTemp, Display, TEXT("FOLD probe top=%s depth=%d focus=%d"),*Active->GetName(),
					Stack->GetNumWidgets(),Active->HasUserFocus(PC) || Active->HasUserFocusedDescendants(PC));
			return;
		}
		// The front end has a real UI stack but no selected party member.
		auto* Selection = PC->FindComponentByClass<UFOLDSelectionComponent>();
		auto* Hero = Selection ? Cast<AFOLDCharacter>(Selection->GetSelected()) : nullptr;
		if (!Hero || !Hero->CharacterExtension->GetCharacterInstance()) return;
		if (const auto* Page = Pages().Find(Op))
		{
			UFOLDCharacterScreen::Open(PC,*Page);
			return;
		}
		if (Op == TEXT("Menu"))
		{
			Root->PushWidgetToLayerStack<UFOLDStartMenu>(FOLDTags::LayerMenu,UFOLDStartMenu::StaticClass());
			return;
		}
		if (Op == TEXT("Context"))
		{
			TArray<FText> Rows;
			Rows.Init(NSLOCTEXT("FOLD","Inspect","Осмотреть"),Args.Num()>1 ? FMath::Clamp(FCString::Atoi(*Args[1]),0,30) : 1);
			if (!Rows.IsEmpty()) Root->PushWidgetToLayerStack<UFOLDInteractionPopup>(
				FOLDTags::LayerGameMenu, UFOLDInteractionPopup::StaticClass(),[&Rows](UFOLDInteractionPopup& Popup)
				{
					Popup.Configure(MoveTemp(Rows),{});
				});
			return;
		}
		if (Op == TEXT("Walk") && (Args.Num() == 3 || Args.Num() == 4) && Hero)
		{
			FFOLDActionRequest Move;
			Move.ActionTag = FOLDTags::MoveToLocation;
			Move.Hit.Location = FVector(FCString::Atod(*Args[1]), FCString::Atod(*Args[2]),
				Args.Num() == 4 ? FCString::Atod(*Args[3]) : Hero->GetNavAgentLocation().Z);
			const auto ID = Hero->Hero->Submit(Move);
			UE_LOG(LogTemp, Display, TEXT("FOLD walk %s %s"), *ID.ToString(), *Move.Hit.Location.ToCompactString());
			return;
		}
		if (Op == TEXT("Encounter"))
		{
			for (TActorIterator<AFOLDCharacter> It(World); It; ++It)
			{
				if (*It != Hero && (Args.Num()==1 || Args[1]==It->GetActorLabel()))
				{
					const bool bStarted = World->GetSubsystem<UFOLDCombatSubsystem>()->StartHostilities(Hero, *It, Hero);
					UE_LOG(LogTemp, Display, TEXT("FOLD probe encounter %s started=%d"), *It->GetActorLabel(), bStarted);
					return;
				}
			}
			return;
		}
		if (Op == TEXT("Mode"))
		{
			auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>();
			const bool bChanged = Modes->ToggleCombatMode();
			UE_LOG(LogTemp,Display,TEXT("FOLD probe mode changed=%d combat=%d"), bChanged,Modes->IsInCombat());
			return;
		}
		if (Op == TEXT("SetAP") && Args.Num()==2)
		{
			if (auto* ASC = Hero->GetAbilitySystemComponent())
			{
				ASC->SetNumericAttributeBase(UFOLDActionPointSet::GetCurrentPointsAttribute(), FMath::Max(0.f, FCString::Atof(*Args[1])));
				UE_LOG(LogTemp, Display, TEXT("FOLD probe M2 AP fixture=%.0f"), ASC->GetNumericAttribute(UFOLDActionPointSet::GetCurrentPointsAttribute()));
			}
			return;
		}
		if (Op == TEXT("Ballast") && Args.Num()==3)
		{
			// Only the isolated PIE fixture grants cargo. No edits to definitions or saved profiles.
			for (TActorIterator<AFOLDCharacter> It(World); It; ++It)
			{
				if (Args[1]==TEXT("Self") ? *It!=Hero : It->GetActorLabel()!=Args[1]) continue;
				auto* User = It->CharacterExtension->GetCharacterInstance();
				auto* Registry = World->GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
				if (!User || !Registry) return;
				auto& Bag = *User->Inventory;
				const auto Load = Bag.Load();
				int64 Needed = Load.Limit - Load.Current + FMath::Clamp(FCString::Atoi(*Args[2]),0,100);
				for (const TCHAR* Path : { TEXT("/Game/Items/DA_FirstAid.DA_FirstAid"), TEXT("/Game/Items/DA_RangeRounds.DA_RangeRounds") })
				{
					auto* Type = LoadObject<UFOLDItemDefinition>(nullptr,Path);
					if (!Type || Type->Mass <= 0 || Type->MaxStackSize <= 0) return;
					for (int32 I=0; I<64 && Needed >= Type->Mass; ++I)
					{
						const int32 N = int32(FMath::Min<int64>(Needed/Type->Mass, Type->MaxStackSize));
						auto* Part = Registry->CreateItem(Type,N);
						if (!Part || !Bag.Add(Part)) return;
						Needed -= int64(Type->Mass)*N;
					}
				}
				UE_LOG(LogTemp, Display, TEXT("FOLD probe M2 ballast %s %s missing=%lld"), *It->GetActorLabel(), *Bag.Load().Summary(), Needed);
				return;
			}
			return;
		}
		if (Op == TEXT("UnloadTest"))
		{
			auto& Bag = *Hero->CharacterExtension->GetCharacterInstance()->Inventory;
			auto* Weapon = Bag.Gear().Weapon();
			const bool bReady = Weapon && Bag.Fire(Weapon,1) && Bag.Unequip(Bag.Gear().SlotOf(Weapon));
			UE_LOG(LogTemp, Display, TEXT("FOLD probe M2 weapon prepared=%d"), bReady);
			return;
		}
		if (Op == TEXT("Ledger"))
		{
			for (TActorIterator<AFOLDItemActor> It(World); It; ++It)
			{
				auto* Ground = It->GetItem();
				if (!Ground) continue;
				FVector2D Screen;
				PC->ProjectWorldLocationToScreen(It->GetActorLocation(), Screen, true);
				UE_LOG(LogTemp, Display, TEXT("FOLD probe M2 ground %s x%d +%d %s owner=%s screen=%s"),
					*GetNameSafe(Ground->GetDefinition()), Ground->GetQuantity(), Ground->GetRounds(),
					*Ground->GetInstanceID().ToString(), *Ground->GetDropOwner().ToString(), *Screen.ToString());
			}
		}
		if (Op == TEXT("Ledger") || (Op == TEXT("Wound") && Args.Num() >= 3))
		{
			for (TActorIterator<AFOLDCharacter> It(World); It; ++It)
			{
				auto* Actor = *It;
				auto* Person = Actor->CharacterExtension->GetCharacterInstance();
				auto* ASC = Cast<UFOLDAbilitySystemComponent>(Actor->GetAbilitySystemComponent());
				if (!Person || !ASC) continue;
				if (Op == TEXT("Wound"))
				{
					if (Args[1] == TEXT("Self") ? Actor != Hero : Actor->GetActorLabel() != Args[1]) continue;
					ASC->ApplyHealthDelta(Actor, -FMath::Max(0.f, FCString::Atof(*Args[2])));
					if (Args.Num() == 4 && (Args[3] == TEXT("Arm") || Args[3] == TEXT("Leg")))
					{
						FFOLDConditionState Injury;
						Injury.Type = EFOLDConditionType::Crippled;
						Injury.Part = Args[3] == TEXT("Arm") ? EFOLDBodyPart::LeftArm : EFOLDBodyPart::RightLeg;
						Injury.RemainingTurns = 10;
						Actor->Combat->ApplyCondition(Injury);
					}
				}
				UE_LOG(LogTemp, Display, TEXT("FOLD probe M2 %s name=%s hp=%.0f/%.0f arm=%d leg=%d accuracyPenalty=%d"), *Actor->GetActorLabel(),
					*Actor->CharacterName(), ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute()),
					ASC->GetNumericAttribute(UFOLDHealthSet::GetMaxHealthAttribute()),
					Actor->Combat->Severity(EFOLDConditionType::Crippled, EFOLDBodyPart::LeftArm),
					Actor->Combat->Severity(EFOLDConditionType::Crippled, EFOLDBodyPart::RightLeg), Actor->Combat->AccuracyPenalty());
				UE_LOG(LogTemp, Display, TEXT("FOLD probe M2 %s mass=%s"), *Actor->GetActorLabel(), *Person->Inventory->Load().Summary());
				for (const auto& Entry : Person->Snapshot.Treatment)
					UE_LOG(LogTemp, Display, TEXT("FOLD probe M2 %s %s attempts=%d until=%lld"), *Actor->GetActorLabel(),
						*Entry.Key.ToString(), Entry.Value.Attempts, Entry.Value.ResetAt);
				for (const auto& Entry : Person->Inventory->Items())
					if (Entry) UE_LOG(LogTemp, Display, TEXT("FOLD probe M2 %s %s x%d +%d %s"), *Actor->GetActorLabel(),
						*GetNameSafe(Entry->GetDefinition()), Entry->GetQuantity(), Entry->GetRounds(), *Entry->GetInstanceID().ToString());
			}
			return;
		}
		if (Op == TEXT("State"))
		{
			auto* Instance = Hero->CharacterExtension->GetCharacterInstance();
			auto* State = World->GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>();
			UE_LOG(LogTemp, Display, TEXT("FOLD probe xp=%d settlers=%d karma=%d minutes=%lld"),
				Instance->Progression.Experience, State->Reputation(FOLDTags::Settlers),State->Karma(),State->GetMinutes());
			for (const auto& Item : Instance->Inventory->Items())
				if (Item) UE_LOG(LogTemp, Display, TEXT("FOLD probe item=%s amount=%d"),
					*GetNameSafe(Item->GetDefinition()),Item->GetQuantity());
			auto* Weapon = Instance->Inventory->Gear().Weapon();
			auto* Fight = World->GetSubsystem<UFOLDCombatSubsystem>();
			const auto Size = View && View->Viewport ? View->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
			const auto* Party = UFOLDStatics::GetPlayerParty(World);
			auto* ASC = Hero->GetAbilitySystemComponent();
			auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
			FNavLocation Location;
			const auto* Preview = PC->FindComponentByClass<UFOLDNavigationPreview>();
			UE_LOG(LogTemp, Display, TEXT("FOLD probe preview tick=%d"), Preview && Preview->IsComponentTickEnabled());
			const bool bNav = Nav && Nav->ProjectPointToNavigation(Hero->GetActorLocation(),Location,FVector(60,60,160));
			UE_LOG(LogTemp,Display,TEXT("FOLD probe nav=%d controller=%s mode=%d canAct=%d enemies=%d"), bNav,
				*GetNameSafe(Hero->GetController()),World->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat(),
				Fight->CanAct(Hero),Fight->EnemiesOf(Hero).Num());
			UE_LOG(LogTemp,Display,TEXT("FOLD probe hp=%.0f ap=%.0f actor=%s hand=%s"),
				ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute()),
				ASC->GetNumericAttribute(UFOLDActionPointSet::GetCurrentPointsAttribute()),
				*Hero->CharacterName(), *Instance->Inventory->Gear().ActiveHand().ToString());
			UE_LOG(LogTemp,Display,TEXT("FOLD probe map=%s size=%s id=%s location=%s round=%d ammo=%d inventory=%d party=%d"),
				*World->GetName(), *Size.ToString(),*Instance->GetInstanceID().ToString(),*Hero->GetActorLocation().ToString(),
				Fight->GetRound(),Weapon ? Weapon->GetRounds() : 0,Instance->Inventory->Items().Num(),
				Party ? Party->GetMembers().Num() : 0);
			return;
		}
		if (Op == TEXT("Combat") && Args.Num()==2)
		{
			auto* Fight = World->GetSubsystem<UFOLDCombatSubsystem>();
			if (Args[1]==TEXT("End")) { Fight->EndTurn(Hero); return; }
			FFOLDActionRequest Request;
			Request.ActionTag = FOLDTags::Attack;
			if (Args[1]==TEXT("Switch")) Request.Combat.Action = EFOLDCombatAction::SwitchHand;
			else if (Args[1]==TEXT("Reload")) Request.Combat.Action = EFOLDCombatAction::Reload;
			else
			{
				const auto Enemies = Fight->EnemiesOf(Hero);
				if (Enemies.IsEmpty()) return;
				auto* Enemy = Enemies[0];
				Request.Hit = FHitResult(Enemy,nullptr,Enemy->GetActorLocation(),FVector::UpVector);
				if (Args[1]==TEXT("Shot")) Request.Combat.Action = EFOLDCombatAction::Shot;
				else if (Args[1]==TEXT("Throw")) Request.Combat.Action = EFOLDCombatAction::Throw;
				else return;
			}
			UE_LOG(LogTemp,Display,TEXT("FOLD probe combat=%s evaluate=%d"),*Args[1],int32(Hero->Actions->Evaluate(Request)));
			Hero->Hero->Submit(Request);
			return;
		}
		if (Args.Num()!=2) return;
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*Args[1]),false);
		if (!Tag.IsValid()) return;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			auto* Target = *It;
			if (!Target->IsA<AFOLDCharacter>() && !Target->IsA<AFOLDStation>()
				&& !Target->IsA<AFOLDGate>() && !Target->IsA<AFOLDItemActor>()) continue;
			if (Target == Hero) continue;
			FFOLDInteractionQuery Query;
			Query.Interactor = Hero;
			Query.Hit = FHitResult(Target,nullptr,Target->GetActorLocation(),FVector::UpVector);
			Query.Hit.bBlockingHit = true;
			for (const auto& Offer : FOLDInteraction::Gather(Query))
			{
				if (Offer.Action != Tag) continue;
				const FString Name = Target->GetActorLabel();
				if (Op != TEXT("First") && Name != Op) continue;
				FFOLDActionRequest Request;
				Request.ActionTag = Offer.Action;
				Request.Choice = Offer;
				Request.Hit = Query.Hit;
				UE_LOG(LogTemp, Display, TEXT("FOLD probe preview %s"), *UEnum::GetValueAsString(Hero->Actions->Evaluate(Request)));
				const auto ID = Hero->Hero->Submit(Request);
				UE_LOG(LogTemp,Display,TEXT("FOLD probe request=%s target=%s action=%s"),
					*ID.ToString(), *Name, *Tag.ToString());
				return;
			}
		}
		UE_LOG(LogTemp, Warning,TEXT("FOLD probe: no matching offer %s %s"), *Op, *Args[1]);
	}

	FAutoConsoleCommandWithWorldAndArgs Command(TEXT("FOLD.PIE.Probe"),
		TEXT("PIE only. Page name, Close, Confirm, Mode, State, Snapshot, Size W H, Drag X Y U V, Wheel X Y Delta, CloseSource, Path X Y Z U V W, or actor label and interaction tag."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
#endif
