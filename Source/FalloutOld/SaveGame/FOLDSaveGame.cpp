#include "SaveGame/FOLDSaveGame.h"

#include "Engine/AssetManager.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Misc/PackageName.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

namespace
{
	constexpr int32 MaxPayloadBytes = 64 * 1024 * 1024;

	// Resolve renamed native classes before trying to load a missing package.
	// Blueprint classes can still require a synchronous load on a fresh session.
	class FFOLDSlotReader final : public FObjectAndNameAsStringProxyArchive
	{
	public:
		explicit FFOLDSlotReader(FMemoryReader& Reader) : FObjectAndNameAsStringProxyArchive(Reader, false)
		{
			bResolveCoreRedirects = true;
		}

		using FObjectAndNameAsStringProxyArchive::operator<<;
		virtual FArchive& operator<<(UObject*& Object) override
		{
			const int64 Start = Tell();
			FObjectAndNameAsStringProxyArchive::operator<<(Object);
			if (!Object && !IsError())
			{
				Seek(Start);
				TGuardValue<bool> AllowLoad(bLoadIfFindFails, true);
				FObjectAndNameAsStringProxyArchive::operator<<(Object);
			}
			return *this;
		}
	};

	bool ValidResources(const FFOLDCharacterState& State)
	{
		if (!State.Individual.IsValid()) return false;
		for (const auto& Pair : State.Treatment)
			if (!Pair.Key.IsValid() || Pair.Value.Attempts <= 0 || Pair.Value.ResetAt <= 0) return false;
		for (const auto& Effect : State.Conditions) if (!Effect.IsValid()) return false;
		return !State.Home.ContainsNaN() && FMath::IsFinite(State.MaxHealth) && State.MaxHealth >= 1.f
			&& FMath::IsFinite(State.MaxActionPoints) && State.MaxActionPoints >= 0.f
			&& FMath::IsWithinInclusive(State.Health, 0.f, State.MaxHealth)
			&& FMath::IsWithinInclusive(State.ActionPoints, 0.f, State.MaxActionPoints);
	}
}

void FFOLDSavedDefinition::Capture(const UFOLDEntityInstance& Instance)
{
	ID = Instance.GetDefinitionID();
	Asset = Instance.GetDefinition();
}

UFOLDEntityDefinition* FFOLDSavedDefinition::Resolve() const
{
	if (!ID.IsValid()) return nullptr;
	const auto* Manager = UAssetManager::GetIfInitialized();
	const auto Path = Manager ? Manager->GetPrimaryAssetPath(ID) : FSoftObjectPath();
	auto* Result = Path.IsValid() ? Cast<UFOLDEntityDefinition>(Path.TryLoad()) : Asset.LoadSynchronous();
	return Result && Result->GetPrimaryAssetId() == ID ? Result : nullptr;
}

TSet<FGuid> UFOLDSaveGame::UnavailableMembers() const
{
	TSet<FGuid> Result;
	for (FGuid ID : Party)
	{
		const auto* Person = Characters.Find(ID);
		if (!Person || Person->Resources.Health <= 0.f ||
			Person->Resources.Conditions.ContainsByPredicate([](const FFOLDConditionState& State)
				{ return State.Type == EFOLDConditionType::Unconscious; }))
			Result.Add(ID);
	}
	return Result;
}

bool UFOLDSaveGame::Migrate()
{
	// Schema 1 stored the travelling party inside the active location.
	if (Version == 1)
	{
		auto* Map = Maps.Find(CurrentLevel);
		if (!Map) return false;
		for (FGuid ID : Party) Map->GameplayActorsID.Remove(ID);
		Version = 2;
	}
	if (Version == 2)
	{
		DialogueMemory.Reset();
		DialogueRewards.Reset();
		Version = 3;
	}
	if (Version == 3)
	{
		// Earlier versions stored explicit memory tags, without reply identities.
		DialogueHistory.Reset();
		Version = 4;
	}
	if (Version == 4)
	{
		TMap<FGuid, FFOLDProgression> Converted;
		for (const auto& Pair : Characters)
		{
			auto& Sheet = Converted.Add(Pair.Key, Pair.Value.Progression);
			if (!Sheet.MigrateLegacy()) return false;
		}
		for (auto& Pair : Converted) Characters.FindChecked(Pair.Key).Progression = MoveTemp(Pair.Value);
		Version = 5;
	}
	if (Version == 5)
	{
		for (auto& Pair : Characters) Pair.Value.bOffHand = false;
		for (auto& Pair : Items) Pair.Value.Rounds = 0;
		Version = 6;
	}
	if (Version == 6)
	{
		PartyOrder = {};
		if (!Party.IsEmpty())
		{
			auto& Group = PartyOrder.Groups.AddDefaulted_GetRef();
			Group.Members = Party;
			const auto Blocked = UnavailableMembers();
			const auto* First = Party.FindByPredicate([&Blocked](FGuid ID) { return !Blocked.Contains(ID); });
			if (First) Group.Leader = PartyOrder.Active = *First;
		}
		Version = 7;
	}
	if (Version == 7)
	{
		// A missing individual inherits the authored values. Do not initialize progression or loadout.
		// Tagged properties default to inheritance. Preserve any individual already present.
		Version = 8;
	}
	if (Version == 8)
	{
		for (auto& Pair : Characters) Pair.Value.Resources.Treatment.Reset();
		Version = 9;
	}
	if (Version == 9)
	{
		for (auto& Pair : Items) Pair.Value.DroppedBy.Invalidate();
		Version = 10;
	}
	return Version == CurrentVersion;
}

bool UFOLDSaveGame::ValidateReferences() const
{
	if (Version != CurrentVersion || !CampaignID.IsValid() || Party.IsEmpty() || !Maps.Contains(CurrentLevel))
		return false;

	if (!PartyOrder.Matches(Party) || !PartyOrder.HasValidLeaders(UnavailableMembers())) return false;
	TSet<FGuid> Placed;
	for (FGuid ID : Party)
	{
		if (!Characters.Contains(ID) || Placed.Contains(ID)) return false;
		Placed.Add(ID);
	}
	for (const auto& Pair : Maps)
	{
		if (!FPackageName::IsValidLongPackageName(Pair.Key.ToString())) return false;
		for (FGuid ID : Pair.Value.GameplayActorsID)
		{
			if (Placed.Contains(ID)) return false;
			if (const auto* Item = Items.Find(ID); Item && Item->GroundMap != Pair.Key) return false;
			Placed.Add(ID);
		}
	}
	if (Placed.Num() != Actors.Num()) return false;
	for (const auto& Pair : Actors)
	{
		const auto& Actor = Pair.Value;
		if (!Pair.Key.IsValid() || !Placed.Contains(Pair.Key) || !Actor.ActorSubtype
			|| Actor.ActorSubtype->HasAnyClassFlags(CLASS_Abstract) || !Actor.Transform.IsValid()
			|| Actor.ActorSubtype->IsChildOf(AFOLDCharacter::StaticClass()) != Characters.Contains(Pair.Key)
			|| Actor.ActorSubtype->IsChildOf(AFOLDItemActor::StaticClass()) != Items.Contains(Pair.Key)) return false;
		for (const auto& Component : Actor.Components)
		{
			if (!Component.ComponentSubtype || Component.ComponentName.IsNone()) return false;
		}
	}

	TSet<FGuid> Held;
	for (const auto& Pair : Characters)
	{
		const auto& Character = Pair.Value;
		if (!Pair.Key.IsValid() || Items.Contains(Pair.Key) || !ValidResources(Character.Resources)
			|| !Character.Progression.IsValid()) return false;
		for (FGuid ID : Character.Items)
		{
			if (!Items.Contains(ID) || Placed.Contains(ID) || Held.Contains(ID)) return false;
			Held.Add(ID);
		}
		TSet<FGuid> Equipped;
		for (const auto& Slot : Character.Equipment)
		{
			if (!Slot.Key.IsValid() || !Character.Items.Contains(Slot.Value) || Equipped.Contains(Slot.Value)) return false;
			Equipped.Add(Slot.Value);
		}
	}
	for (const auto& Pair : Items)
	{
		if (!Pair.Key.IsValid() || !Pair.Value.Definition.ID.IsValid() || Pair.Value.Quantity <= 0 || Pair.Value.Rounds < 0
			|| (Pair.Value.DroppedBy.IsValid() && (!Characters.Contains(Pair.Value.DroppedBy) || Pair.Value.GroundMap.IsNone()))
			|| Placed.Contains(Pair.Key) != !Pair.Value.GroundMap.IsNone()) return false;
	}
	return true;
}

bool UFOLDSaveGame::Encode(UFOLDSaveGame* Save, TArray<uint8>& Bytes)
{
	TArray<uint8> Payload;
	if (!IsValid(Save) || !UGameplayStatics::SaveGameToMemory(Save, Payload)
		|| Payload.IsEmpty() || Payload.Num() > MaxPayloadBytes) return false;
	const uint32 Checksum = FCrc::MemCrc32(Payload.GetData(), Payload.Num());
	Payload.Append(reinterpret_cast<const uint8*>(&Checksum), sizeof(Checksum));
	Bytes = MoveTemp(Payload);
	return true;
}

UFOLDSaveGame* UFOLDSaveGame::Decode(const TArray<uint8>& Bytes)
{
	const int32 Size = Bytes.Num() - static_cast<int32>(sizeof(uint32));
	if (Size <= 0 || Size > MaxPayloadBytes) return nullptr;
	uint32 Stored = 0;
	FMemory::Memcpy(&Stored, Bytes.GetData() + Size, sizeof(Stored));
	if (Stored != FCrc::MemCrc32(Bytes.GetData(), Size)) return nullptr;
	auto Reader = UGameplayStatics::StripSaveGameHeader(Bytes);
	Reader.SetLimitSize(Size);
	if (Reader.IsError() || Reader.AtEnd()) return nullptr;
	auto* Save = NewObject<UFOLDSaveGame>();
	FFOLDSlotReader Archive(Reader);
	Save->Serialize(Archive);
	return !Archive.IsError() && !Reader.IsError() && Reader.Tell() == Size ? Save : nullptr;
}
