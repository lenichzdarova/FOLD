#include "SaveGame/Serializer.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

bool Serializer::SerializeObject(UObject* Object, TArray<uint8>& Storage)
{
	if (!IsValid(Object)) return false;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	FObjectAndNameAsStringProxyArchive Ar(Writer, false);
	Ar.ArIsSaveGame = true;
	// A rollback must restore values equal to the class defaults, too.
	Ar.ArNoDelta = true;
	Object->Serialize(Ar);
	if (Ar.IsError() || Writer.IsError() || Bytes.IsEmpty()) return false;
	Storage = MoveTemp(Bytes);
	return true;
}

bool Serializer::DeserializeObject(UObject* Object, const TArray<uint8>& Storage)
{
	if (!IsValid(Object) || Storage.IsEmpty()) return false;
	FMemoryReader Reader(Storage, true);
	FObjectAndNameAsStringProxyArchive Ar(Reader, false);
	Ar.ArIsSaveGame = true;
	Object->Serialize(Ar);
	return !Ar.IsError() && !Reader.IsError() && Reader.Tell() == Storage.Num();
}
