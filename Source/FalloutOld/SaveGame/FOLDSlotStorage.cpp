#include "SaveGame/FOLDSlotStorage.h"

#include "Kismet/GameplayStatics.h"
#include "SaveGame/FOLDSaveGame.h"

namespace
{
	// A period is outside the public slot alphabet. Another user slot cannot alias this copy.
	FString PreviousSlot(const FString& Name)
	{
		return Name + TEXT(".previous");
	}

	bool StoreChecked(const FString& Name, const TArray<uint8>& Bytes, FOLDSlotStorage::FWrite Write)
	{
		TArray<uint8> ReadBack;
		return Write(Bytes, Name, 0) && UGameplayStatics::LoadDataFromSlot(ReadBack, Name, 0)
			&& ReadBack == Bytes;
	}
}

bool FOLDSlotStorage::Exists(const FString& Name)
{
	return UGameplayStatics::DoesSaveGameExist(Name, 0)
		|| UGameplayStatics::DoesSaveGameExist(PreviousSlot(Name), 0);
}

bool FOLDSlotStorage::Replace(const FString& Name, const TArray<uint8>& Bytes, FWrite Write)
{
	if (UGameplayStatics::DoesSaveGameExist(Name, 0))
	{
		TArray<uint8> Original;
		if (!UGameplayStatics::LoadDataFromSlot(Original, Name, 0)) return false;
		auto Payload = Original;
		if (auto* Save = UFOLDSaveGame::Decode(Payload))
		{
			// A failed migration must never overwrite a newer save or its fallback.
			if (!Save->Migrate() || !Save->ValidateReferences()) return false;
			if (!StoreChecked(PreviousSlot(Name), Original, Write)) return false;
		}
		// If a previous write was interrupted, preserve the existing backup.
	}
	return StoreChecked(Name, Bytes, Write);
}

UFOLDSaveGame* FOLDSlotStorage::Read(const FString& Name, bool& bRecovered)
{
	bRecovered = false;
	TArray<uint8> Bytes;
	if (UGameplayStatics::DoesSaveGameExist(Name, 0) && UGameplayStatics::LoadDataFromSlot(Bytes, Name, 0))
	{
		if (auto* Primary = UFOLDSaveGame::Decode(Bytes)) return Primary;
	}
	Bytes.Reset();
	const FString Backup = PreviousSlot(Name);
	if (!UGameplayStatics::DoesSaveGameExist(Backup, 0)
		|| !UGameplayStatics::LoadDataFromSlot(Bytes, Backup, 0)) return nullptr;
	auto* Previous = UFOLDSaveGame::Decode(Bytes);
	bRecovered = Previous != nullptr;
	return Previous;
}
