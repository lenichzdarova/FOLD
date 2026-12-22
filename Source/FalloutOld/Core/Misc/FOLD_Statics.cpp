// Fill out your copyright notice in the Description page of Project Settings.


#include "FOLD_Statics.h"

#include "FOLD_ActorRefSubsystem.h"
#include "FOLDGameplayTags.h"
#include "FOLD_GameInstanceBase.h"
#include "Misc/PlayerParty.h"

AActor* UFOLD_Statics::GetPlayerCharacter(UObject* WorldContext)
{
	UWorld* World = GetWorldFromContext(WorldContext);
	if (!World) return nullptr;
	UFOLD_ActorRefSubsystem* RefSubsystem = World->GetSubsystem<UFOLD_ActorRefSubsystem>();
	return RefSubsystem ? RefSubsystem->GetActorByTag(FOLDTags::Player) : nullptr;
}

UPlayerParty* UFOLD_Statics::GetPlayerParty(UObject* WorldContext)
{
	UWorld* World = GetWorldFromContext(WorldContext);
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UFOLD_GameInstanceBase* FOLDGameInstance = Cast<UFOLD_GameInstanceBase>(GameInstance);
	return FOLDGameInstance ? FOLDGameInstance->GetPlayerParty() : nullptr;
}

UWorld* UFOLD_Statics::GetWorldFromContext(const UObject* Context)
{
	if (!Context) return nullptr;
	if ( UWorld* World = Context->GetWorld())
	{
		return World;
	}
	return GetWorldFromContext(Context->GetOuter());
}
