#include "Story/FOLDStoryDefinition.h"

#include "World/FOLDWorldState.h"

bool UFOLDStoryDefinition::IsPlayable() const
{
	if (!StartCondition.IsConfigured() || !Nodes.Contains(Entry)) return false;
	for (const auto& Node : Nodes)
	{
		if (Node.Key.IsNone() || Node.Value.Choices.IsEmpty()) return false;
		for (const auto& Pair : Node.Value.Choices)
		{
			const auto& Choice = Pair.Value;
			if (Pair.Key.IsNone() || !Choice.Condition.IsConfigured() || !Choice.Effect.IsValid() || Choice.Next == Node.Key
				|| (!Choice.Next.IsNone() && !Nodes.Contains(Choice.Next))) return false;
		}
	}
	return true;
}

const FFOLDStoryChoice* FFOLDStoryInstance::Resolve(FName ExpectedNode, FName Choice,
	const UFOLDCharacterInstance* Speaker, const UFOLDWorldStateSubsystem& State) const
{
	if (!IsValid(Definition) || Current.IsNone() || Current != ExpectedNode) return nullptr;
	const auto* Node = Definition->Nodes.Find(Current);
	const auto* Selected = Node ? Node->Choices.Find(Choice) : nullptr;
	if (!Selected || !Selected->Effect.IsValid()
		|| (!Selected->Next.IsNone() && !Definition->Nodes.Contains(Selected->Next))) return nullptr;
	return State.Meets(Selected->Condition, Speaker) ? Selected : nullptr;
}

bool FFOLDStoryInstance::Choose(FName ExpectedNode, FName Choice, const UFOLDCharacterInstance* Speaker,
	UFOLDWorldStateSubsystem& State)
{
	const auto* Selected = Resolve(ExpectedNode, Choice, Speaker, State);
	if (!Selected || !State.Apply(Selected->Effect)) return false;
	Current = Selected->Next;
	return true;
}
