#pragma once

#include "CoreMinimal.h"

class Serializer
{
public:
	static bool SerializeObject(UObject* Object, TArray<uint8>& Storage);
	static void DeserializeObject(UObject* Object, const TArray<uint8>& Storage);
};
