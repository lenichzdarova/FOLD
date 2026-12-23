#include "SaveGame/Serializer.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

bool Serializer::SerializeObject(UObject* Object, TArray<uint8>& Storage)
{
	FMemoryWriter Writer(Storage, true);
	FObjectAndNameAsStringProxyArchive Ar(Writer, false);
	Ar.ArIsSaveGame = true;
	Object->Serialize(Ar);
	return !Ar.IsError() && !Writer.IsError();
}

bool Serializer::DeserializeObject(UObject* Object, const TArray<uint8>& Storage)
{
	FMemoryReader Reader(Storage, true);
	FObjectAndNameAsStringProxyArchive Ar(Reader, false);
	Ar.ArIsSaveGame = true;
	Object->Serialize(Ar);
	return !Ar.IsError() && !Reader.IsError();
}
