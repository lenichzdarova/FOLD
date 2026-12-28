#include "Combat/FOLDCombatLog.h"
#include "Combat/FOLDCombatRules.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(CombatEventChannel, "FOLD.Combat.Event");

void UFOLDCombatLog::Record(const FFOLDCombatEvent& Event)
{
	const int32 Limit = FMath::Max(1, GetDefault<UFOLDCombatRules>()->HistoryLimit);
	if (History.Num() >= Limit) History.RemoveAt(0, History.Num() - Limit + 1);
	History.Add(Event);
	if (UGameplayMessageSubsystem::HasInstance(this))
		UGameplayMessageSubsystem::Get(this).BroadcastMessage(CombatEventChannel, Event);
}
