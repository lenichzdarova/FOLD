#include "Core/Misc/FOLDStatics.h"
#include "Engine/World.h"

#include "Core/FOLDActorRefSubsystem.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDGameInstance.h"
#include "Core/Misc/FOLDParty.h"

AActor* UFOLDStatics::GetPlayerCharacter(UObject* WorldContext)
{
	UWorld* World = GetWorldFromContext(WorldContext);
	if (!World) return nullptr;
	UFOLDActorRefSubsystem* RefSubsystem = World->GetSubsystem<UFOLDActorRefSubsystem>();
	return RefSubsystem ? RefSubsystem->GetActorByTag(FOLDTags::Player) : nullptr;
}

UFOLDParty* UFOLDStatics::GetPlayerParty(UObject* WorldContext)
{
	UWorld* World = GetWorldFromContext(WorldContext);
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UFOLDGameInstance* FOLDGameInstance = Cast<UFOLDGameInstance>(GameInstance);
	return FOLDGameInstance ? FOLDGameInstance->GetPlayerParty() : nullptr;
}

UWorld* UFOLDStatics::GetWorldFromContext(const UObject* Context)
{
	if (!Context) return nullptr;
	if ( UWorld* World = Context->GetWorld())
	{
		return World;
	}
	return GetWorldFromContext(Context->GetOuter());
}
