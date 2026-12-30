#include "Story/FOLDStoryDefinition.h"

#include "World/FOLDWorldState.h"

bool UFOLDStoryDefinition::IsPlayable() const
{
	if (!StartCondition.IsConfigured() || !Nodes.Contains(Entry)) return false;
	for (const auto& Node : Nodes)
	{
		if (Node.Key.IsNone()) return false;
		if (Node.Value.bFailed)
		{
			if (!Node.Value.Choices.IsEmpty() || !Node.Value.Redirect.IsNone() || Node.Value.Text.IsEmptyOrWhitespace()) return false;
			continue;
		}
		if (Node.Value.Choices.IsEmpty()) return false;
		FName Target = Node.Value.Redirect;
		for (int32 Depth = 0; !Target.IsNone(); ++Depth)
		{
			const auto* Next = Nodes.Find(Target);
			if (!Next || Depth >= Nodes.Num() || Target == Node.Key) return false;
			Target = Next->Redirect;
		}
		if (!Node.Value.Redirect.IsNone() && (Node.Value.RedirectWhen.Rules.Groups.IsEmpty()
			|| !Node.Value.RedirectWhen.IsConfigured())) return false;
		for (const auto& Pair : Node.Value.Choices)
		{
			const auto& Choice = Pair.Value;
			if (Pair.Key.IsNone() || !Choice.Condition.IsConfigured() || !Choice.Effect.IsValid() || Choice.Next == Node.Key
				|| (!Choice.Next.IsNone() && !Nodes.Contains(Choice.Next))) return false;
		}
	}
	return true;
}

bool FFOLDStoryInstance::IsFailed() const
{
	const auto* Node = Definition ? Definition->Nodes.Find(Current) : nullptr;
	return Node && Node->bFailed;
}

void FFOLDStoryInstance::Refresh(const UFOLDWorldStateSubsystem& State)
{
	if (!Definition || Current.IsNone()) return;
	for (int32 Step = 0; Step < Definition->Nodes.Num(); ++Step)
	{
		const auto* Node = Definition->Nodes.Find(Current);
		if (!Node || Node->Redirect.IsNone() || !State.Meets(Node->RedirectWhen, nullptr)) return;
		Current = Node->Redirect;
	}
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
	if (!Selected) return false;
	// Apply may refresh the journal synchronously. Evaluate redirects on the destination.
	Current = Selected->Next;
	if (State.Apply(Selected->Effect)) return true;
	Current = ExpectedNode;
	return false;
}
