#include "SaveGame/PersistentDataSubsystem.h"

#include "Character/FOLDCharacterCreation.h"
#include "SaveGame/FOLDSlotStorage.h"

#include "Character/FOLDCharacterFeatures.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDActorsDataStorage.h"
#include "Core/FOLDGameData.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Character/FOLDCharacterInstance.h"
#include "Dialogue/FOLDDialogueMemory.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Core/FOLDCampaignSubsystem.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/WorldPresetSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "SaveGame/FOLDSaveGame.h"
#include "World/FOLDWorldState.h"
#include "Story/FOLDJournal.h"
#include "Travel/LevelTransitionSubsystem.h"
#include "UObject/StrongObjectPtrTemplates.h"

namespace
{
	bool ValidSlotName(const FString& Name)
	{
		if (Name.IsEmpty() || Name.Len() > 64) return false;
		for (TCHAR Ch : Name)
		{
			if (!FChar::IsAlnum(Ch) && Ch != TEXT('_') && Ch != TEXT('-')) return false;
		}
		return true;
	}
}

TArray<IFOLDSaveParticipant*> UPersistentDataSubsystem::Participants() const
{
	return { GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>(),
		GetGameInstance()->GetSubsystem<UFOLDJournal>(),
		GetGameInstance()->GetSubsystem<UFOLDDialogueMemory>() };
}

bool UPersistentDataSubsystem::Capture(UFOLDSaveGame& Save)
{
	auto* GI = GetGameInstance();
	auto* Maps = GI->GetSubsystem<UWorldPresetSubsystem>();
	const auto* Storage = GI->GetSubsystem<UFOLDActorsDataStorage>();
	const auto* Campaign = GI->GetSubsystem<UFOLDCampaignSubsystem>();
	const auto* Registry = GI->GetSubsystem<UFOLDEntitySubsystem>();
	if (!Maps || !Storage || !Registry || !Campaign || !Campaign->GetPlayerParty()
		|| !Maps->MakePresetFromWorld(GetWorld())) return false;

	Save.Version = UFOLDSaveGame::CurrentVersion;
	Save.CurrentLevel = UFOLDStatics::GetMapPackage(*GetWorld());
	Save.CampaignID = Campaign->GetCampaignID();
	UFOLDStatics::RefreshAvailability(*GetWorld());
	Save.Party = Campaign->GetPlayerParty()->GetMembers();
	Save.PartyOrder = Campaign->GetPlayerParty()->GetOrder();
	Save.Maps = Maps->Presets;

	// Old actor records can remain in the cache after pickup. Only reachable records belong in the slot.
	TSet<FGuid> Reachable = Maps->GlobalID;
	for (const auto& Map : Save.Maps) Reachable.Append(Map.Value.GameplayActorsID);
	for (FGuid ID : Reachable)
	{
		const auto* Actor = Storage->ActorsSerializedData.Find(ID);
		if (!Actor) return false;
		Save.Actors.Add(ID, *Actor);
	}
	for (const auto& Entry : Registry->Instances)
	{
		if (const auto* Character = Cast<UFOLDCharacterInstance>(Entry.Value.Get()))
		{
			auto& Record = Save.Characters.Add(Entry.Key);
			Record.Definition.Capture(*Character);
			Record.Resources = Character->Snapshot;
			Record.Progression = Character->Progression;
			for (const auto& Item : Character->Inventory->Stacks) Record.Items.Add(Item->GetInstanceID());
			Record.bOffHand = Character->Inventory->Equipment.bOffHand;
			for (const auto& Slot : Character->Inventory->Equipment.Slots)
				Record.Equipment.Add(Slot.Key, Slot.Value->GetInstanceID());
		}
		else if (const auto* Item = Cast<UFOLDItemInstance>(Entry.Value.Get()))
		{
			if (Item->bTransferring || !Item->GetDefinitionID().IsValid()) return false;
			if (Item->Holder.IsValid())
			{
				const auto* Holder = Registry->FindCharacter(Item->Holder);
				if (!Holder || !Holder->Inventory->Stacks.Contains(Item)) return false;
			}
			auto& Record = Save.Items.Add(Entry.Key);
			Record.Definition.Capture(*Item);
			Record.Quantity = Item->Quantity;
			Record.Rounds = Item->Rounds;
			Record.GroundMap = Item->GroundMap;
			Record.DroppedBy = Item->DroppedBy;
		}
		else return false;
	}
	for (auto* Participant : Participants())
	{
		if (!Participant) return false;
		Participant->CaptureSave(Save);
		if (!Participant->ValidateSave(Save)) return false;
	}
	return Save.ValidateReferences();
}

TOptional<EFOLDSlotResult> UPersistentDataSubsystem::SaveBlocker(const FString& Name) const
{
	if (!ValidSlotName(Name)) return EFOLDSlotResult::InvalidName;
	const auto* Travel = GetGameInstance()->GetSubsystem<ULevelTransitionSubsystem>();
	if (IsBusy() || (Travel && Travel->HasPendingTravel())) return EFOLDSlotResult::Busy;
	auto* World = GetWorld();
	if (UFOLDDialogueSubsystem::IsTalking(World)) return EFOLDSlotResult::Busy;
	const auto* Manager = UFOLDExperienceManagerComponent::Find(World);
	const auto* Modes = World ? World->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr;
	if (!Modes || !Manager || !Manager->IsReady() || !Manager->GetExperience()->bUseCampaign
		|| Modes->IsInCombat() || Modes->IsApplyingMode()) return EFOLDSlotResult::NotReady;
	return {};
}

EFOLDSlotResult UPersistentDataSubsystem::SaveGame(const FString& Name)
{
	if (const auto Reason = SaveBlocker(Name)) return Reason.GetValue();
	TGuardValue<bool> Guard(bBusy, true);
	TStrongObjectPtr<UFOLDSaveGame> Save(NewObject<UFOLDSaveGame>());
	TArray<uint8> Bytes;
	if (!Capture(*Save.Get()) || !UFOLDSaveGame::Encode(Save.Get(), Bytes)) return EFOLDSlotResult::WriteFailed;
	return FOLDSlotStorage::Replace(Name, Bytes, &UGameplayStatics::SaveDataToSlot) ? EFOLDSlotResult::Saved : EFOLDSlotResult::WriteFailed;
}

bool UPersistentDataSubsystem::StageEntities(const UFOLDSaveGame& Save)
{
	auto* Registry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
	if (!Registry) return false;
	// Objects have their final outer, but are unreachable through the live registry until commit.
	for (const auto& Pair : Save.Items)
	{
		const auto& Record = Pair.Value;
		auto* Type = Cast<UFOLDItemDefinition>(Record.Definition.Resolve());
		if (!Type || Record.Quantity > Type->MaxStackSize) return false;
		auto* Item = NewObject<UFOLDItemInstance>(Registry);
		Staged.Add(Pair.Key, Item);
		Item->InstanceID = Pair.Key;
		Item->Definition = Type;
		Item->Quantity = Record.Quantity;
		if (Record.Rounds > 0)
		{
			const auto* Weapon = Item->Fragment<UFOLDWeaponFragment>();
			if (!Weapon || !Weapon->Ammunition || Record.Quantity != 1 || Record.Rounds > Weapon->Capacity) return false;
			Item->Rounds = Record.Rounds;
		}
		Item->GroundMap = Record.GroundMap;
		Item->DroppedBy = Record.DroppedBy;
	}
	for (const auto& Pair : Save.Characters)
	{
		const auto& Record = Pair.Value;
		auto* Type = Cast<UFOLDCharacterDefinition>(Record.Definition.Resolve());
		if (!Type && (Record.Definition.ID.IsValid() || !Record.Definition.Asset.IsNull()))
		{
			UE_LOG(LogTemp, Warning, TEXT("Cannot restore character %s. Missing definition %s"),
				*Pair.Key.ToString(), *Record.Definition.ID.ToString());
			return false;
		}
		const auto& Individual = Record.Resources.Individual;
		if (Record.Resources.bCreated && Individual.bOverrideTraits)
		{
			// Only new player records carry both flags. Cosmetics can disappear without invalidating a campaign.
			if (!Type) return false;
			const FString Error = FOLDCharacterCreation::CheckPlayer(*Type, Individual);
			if (!Error.IsEmpty())
			{
				UE_LOG(LogTemp, Warning, TEXT("Cannot restore character %s. %s"), *Pair.Key.ToString(), *Error);
				return false;
			}
		}
		FString Error;
		if (!UFOLDCharacterFeaturesFragment::Validate(Type, Error)) return false;
		auto* Character = NewObject<UFOLDCharacterInstance>(Registry);
		Staged.Add(Pair.Key, Character);
		Character->InstanceID = Pair.Key;
		Character->Definition = Type;
		Character->Snapshot = Record.Resources;
		Character->Progression = Record.Progression;
		for (FGuid ID : Record.Items)
		{
			auto* Item = Cast<UFOLDItemInstance>(Staged.FindRef(ID).Get());
			if (!Item) return false;
			Character->Inventory->Attach(*Item);
		}
		Character->Inventory->Equipment.bOffHand = Record.bOffHand;
		for (const auto& Slot : Record.Equipment)
		{
			auto* Item = Cast<UFOLDItemInstance>(Staged.FindRef(Slot.Value).Get());
			if (!Item || !Character->Inventory->RestoreEquipment(Item, Slot.Key)) return false;
		}
	}
	return true;
}

TOptional<EFOLDSlotResult> UPersistentDataSubsystem::LoadBlocker(const FString& Name) const
{
	if (!ValidSlotName(Name)) return EFOLDSlotResult::InvalidName;
	const auto* Travel = GetGameInstance()->GetSubsystem<ULevelTransitionSubsystem>();
	if (IsBusy() || (Travel && Travel->HasPendingTravel()) || UFOLDDialogueSubsystem::IsTalking(GetWorld()))
		return EFOLDSlotResult::Busy;
	if (!GetWorld() || !GEngine) return EFOLDSlotResult::NotReady;
	// Retry from a failed world opens a fresh level. Never nest a load in restoration callbacks.
	const auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	if (Manager && !Manager->IsReady() && Manager->GetState() != EFOLDExperienceState::Failed)
		return EFOLDSlotResult::NotReady;
	return {};
}

EFOLDSlotResult UPersistentDataSubsystem::LoadGame(const FString& Name)
{
	if (const auto Reason = LoadBlocker(Name)) return Reason.GetValue();
	TGuardValue<bool> Guard(bBusy, true);
	if (!FOLDSlotStorage::Exists(Name)) return EFOLDSlotResult::ReadFailed;
	bool bRecovered = false;
	TStrongObjectPtr<UFOLDSaveGame> Save(FOLDSlotStorage::Read(Name, bRecovered));
	if (!Save.IsValid()) return EFOLDSlotResult::Corrupt;
	if (!Save->Migrate()) return EFOLDSlotResult::UnsupportedVersion;
	if (!Save->ValidateReferences()) return EFOLDSlotResult::Corrupt;
	// Reject broken records even on unloaded maps while the current world is still intact.
	for (const auto& Pair : Save->Actors)
	{
		if (!Pair.Value.IsRestorable()) return EFOLDSlotResult::Corrupt;
	}
	for (auto* Participant : Participants())
	{
		if (!Participant || !Participant->ValidateSave(*Save.Get())) return EFOLDSlotResult::Corrupt;
	}
	for (const auto& Map : Save->Maps)
	{
		if (!FPackageName::DoesPackageExist(Map.Key.ToString())) return EFOLDSlotResult::MissingContent;
	}
	if (!StageEntities(*Save.Get()))
	{
		Staged.Reset();
		return EFOLDSlotResult::MissingContent;
	}

	if (!RequestTravel(*Save.Get())) return EFOLDSlotResult::ReadFailed;
	return bRecovered ? EFOLDSlotResult::BackupTravelRequested : EFOLDSlotResult::TravelRequested;
}

bool UPersistentDataSubsystem::StartCampaign(const FFOLDCharacterDraft& Draft)
{
	const auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	const auto* Data = Manager ? Manager->GetGameData() : nullptr;
	auto* Travel = GetGameInstance()->GetSubsystem<ULevelTransitionSubsystem>();
	if (!GEngine || IsBusy() || !Data || !Manager->IsReady() || !Data->NewGameHero
		|| (Travel && Travel->HasPendingTravel()) || UFOLDDialogueSubsystem::IsTalking(GetWorld())) return false;
	const FString Map = Data->NewGameMap.ToSoftObjectPath().GetLongPackageName();
	FFOLDProgression Preview;
	if (!FPackageName::DoesPackageExist(Map) || !Data->NewGameHero->BuildPlayerProgression(Draft, Preview)) return false;

	// Use a clean in-memory campaign. No slot is opened or written during creation.
	auto* Fresh = NewObject<UFOLDSaveGame>(this);
	Fresh->CampaignID = FGuid::NewGuid();
	Fresh->CurrentLevel = FName(*Map);
	NewHero = Data->NewGameHero;
	PendingDraft = Draft;
	return RequestTravel(*Fresh);
}

bool UPersistentDataSubsystem::RequestTravel(UFOLDSaveGame& Save)
{
	Pending = &Save;
	Ticket = FGuid::NewGuid();
	GEngine->OnTravelFailure().AddUObject(this, &UPersistentDataSubsystem::TravelFailed);
	UGameplayStatics::OpenLevel(GetWorld(), Save.CurrentLevel, true, TEXT("FOLDLoad=") + Ticket.ToString());
	return Pending != nullptr;
}

bool UPersistentDataSubsystem::CommitLoad(UWorld& World, const FString& Options, FString& OutError)
{
	auto* GI = GetGameInstance();
	auto* Campaign = GI->GetSubsystem<UFOLDCampaignSubsystem>();
	auto* Maps = GI->GetSubsystem<UWorldPresetSubsystem>();
	auto* Storage = GI->GetSubsystem<UFOLDActorsDataStorage>();
	auto* Registry = GI->GetSubsystem<UFOLDEntitySubsystem>();
	const auto* Manager = UFOLDExperienceManagerComponent::Find(&World);
	if (!Pending || (!NewHero && Pending->Party.IsEmpty()) || !Campaign || !Maps || !Storage || !Registry || !Manager || !Manager->GetExperience()
		|| !Manager->GetExperience()->bUseCampaign || Pending->CurrentLevel != UFOLDStatics::GetMapPackage(World)
		|| UGameplayStatics::ParseOption(Options, TEXT("FOLDLoad")) != Ticket.ToString())
	{
		OutError = TEXT("Campaign load ticket, map or scenario no longer matches");
		ClearPending();
		return false;
	}

	// Retain the old campaign until every representation has been restored. Staged and
	// Pending are reflected, so the swapped-out objects stay reachable during callbacks.
	TGuardValue<bool> Guard(bBusy, true);
	if (GEngine) GEngine->OnTravelFailure().RemoveAll(this);
	TStrongObjectPtr<UFOLDParty> PreviousParty(Campaign->GetPlayerParty());
	TStrongObjectPtr<UFOLDSaveGame> PreviousState(NewObject<UFOLDSaveGame>());
	const auto Systems = Participants();
	for (auto* System : Systems)
	{
		if (!System || !System->ValidateSave(*Pending))
		{
			OutError = TEXT("Campaign participant unavailable or rejected the staged save");
			ClearPending();
			return false;
		}
		System->CaptureSave(*PreviousState.Get());
	}

	auto* Party = NewObject<UFOLDParty>(Campaign);
	if (!NewHero) Party->BindPlayer(Pending->Party[0]);
	TSet<FGuid> Travellers;
	for (FGuid ID : Pending->Party)
	{
		Party->AddMember(ID);
		Travellers.Add(ID);
	}
	if (!NewHero && !Party->RestoreOrder(Pending->PartyOrder, Pending->UnavailableMembers()))
	{
		OutError = TEXT("Invalid party order in staged campaign");
		ClearPending();
		return false;
	}
	auto SwapCampaign = [&]()
	{
		Swap(Campaign->CampaignID, Pending->CampaignID);
		Swap(Registry->Instances, Staged);
		Swap(Storage->ActorsSerializedData, Pending->Actors);
		Swap(Maps->Presets, Pending->Maps);
		Swap(Maps->GlobalID, Travellers);
	};
	Campaign->PlayerParty = Party;
	SwapCampaign();
	for (auto* System : Systems) System->RestoreSave(*Pending);
	GI->GetSubsystem<UFOLDJournal>()->RefreshObjectives(*GI->GetSubsystem<UFOLDWorldStateSubsystem>());

	bool bRestored = Maps->InitializeWorld(World, OutError);
	if (bRestored && NewHero)
	{
		// The map owns the role and persistent ID. Bind the finalized instance before BeginPlay.
		const auto* Actor = Cast<AFOLDCharacter>(UFOLDStatics::GetPlayerCharacter(&World));
		auto* Hero = Actor && (Actor->Template.IsNull() || Actor->Template.ToSoftObjectPath() == FSoftObjectPath(NewHero.Get()))
			? Registry->ResolveCharacter(Party->GetPlayerID(), NewHero) : nullptr;
		bRestored = Hero && Hero->FinalizeCreation(PendingDraft);
		if (!bRestored) OutError = TEXT("Starting map and hero draft are incompatible");
	}
	if (!bRestored)
	{
		SwapCampaign();
		Campaign->PlayerParty = PreviousParty.Get();
		for (auto* System : Systems) System->RestoreSave(*PreviousState.Get());
	}
	ClearPending();
	return bRestored;
}

void UPersistentDataSubsystem::ClearPending()
{
	if (GEngine) GEngine->OnTravelFailure().RemoveAll(this);
	Ticket.Invalidate();
	Pending = nullptr;
	NewHero = nullptr;
	PendingDraft = {};
	Staged.Reset();
}

void UPersistentDataSubsystem::TravelFailed(UWorld* World, ETravelFailure::Type Failure, const FString& Reason)
{
	if (!World || World->GetGameInstance() == GetGameInstance()) ClearPending();
}

void UPersistentDataSubsystem::Deinitialize()
{
	ClearPending();
	Super::Deinitialize();
}
