#include "Combat/FOLDEncounter.h"

#include "Character/FOLDCharacterInstance.h"
#include "GameplayActors/FOLDCharacter.h"

AFOLDCharacter* UFOLDEncounter::Active() const
{
	const int32 Index = Turns.Active();
	return Order.IsValidIndex(Index) ? Order[Index].Character.Get() : nullptr;
}

const UFOLDEncounter::FParticipant* UFOLDEncounter::Find(const AActor* Actor) const
{
	return IsValid(Actor) ? Order.FindByPredicate([Actor](const FParticipant& Entry)
	{
		return Entry.Character.Get() == Actor;
	}) : nullptr;
}

void UFOLDEncounter::Advance()
{
	Turns.Advance(Order.Num(), [this](int Index)
	{
		const auto* Member = Order[Index].Character.Get();
		const auto* Instance = Member ? Member->CharacterExtension->GetCharacterInstance() : nullptr;
		return Instance ? Instance->ReadStats().Sequence : MIN_int32;
	}, Initiator);
}
