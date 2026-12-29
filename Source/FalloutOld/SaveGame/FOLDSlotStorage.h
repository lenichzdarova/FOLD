#pragma once

#include "CoreMinimal.h"

class UFOLDSaveGame;

namespace FOLDSlotStorage
{
	using FWrite = TFunctionRef<bool(const TArray<uint8>&, const FString&, int32)>;
	bool Exists(const FString& Name);
	bool Replace(const FString& Name, const TArray<uint8>& Bytes, FWrite Write);
	UFOLDSaveGame* Read(const FString& Name, bool& bRecovered);
}
