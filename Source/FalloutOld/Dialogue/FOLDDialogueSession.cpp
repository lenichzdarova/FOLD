#include "Dialogue/FOLDDialogueSession.h"

bool FFOLDDialogueSession::Start(const UFOLDDialogueDefinition& Definition, FFOLDRulePlan& Plan,
	int32 ForcedRoll, FGuid StartAt)
{
	FFOLDDialogueSession Candidate;
	Candidate.ID = FGuid::NewGuid();
	Candidate.Current = StartAt.IsValid() ? StartAt : Definition.Entry;
	auto Pending = Plan;
	if (!Candidate.Advance(Definition, Pending, ForcedRoll))
	{
		TransitionTrace = MoveTemp(Candidate.TransitionTrace);
		return false;
	}
	*this = MoveTemp(Candidate);
	Plan = MoveTemp(Pending);
	return true;
}

bool FFOLDDialogueSession::Advance(const UFOLDDialogueDefinition& Definition, FFOLDRulePlan& Plan, int32 ForcedRoll)
{
	// Bound traversal even for malformed cooked content and recursive subdialogues.
	TransitionTrace.Reset();
	for (int32 Hop = 0; Hop < 128; ++Hop)
	{
		const auto* Node = Definition.Nodes.Find(Current);
		if (!Node) return false;
		if (ForcedRoll > 0) TransitionTrace.Add(Current.ToString().Left(8) + TEXT("  ")
			+ StaticEnum<EFOLDDialogueKind>()->GetNameStringByValue(int64(Node->Kind)));
		switch (Node->Kind)
		{
		case EFOLDDialogueKind::Speech:
			return !Node->Replies.IsEmpty();
		case EFOLDDialogueKind::Branch:
		{
			const auto Result = Node->Condition.Evaluate(Plan.State, ForcedRoll > 0 ? &TransitionTrace : nullptr);
			if (Result == EFOLDVerdict::Unresolved) return false;
			Current = Result == EFOLDVerdict::Pass ? Node->Next : Node->Alternate;
			break;
		}
		case EFOLDDialogueKind::Check:
		{
			const auto Source = Node->Chance.Read(Plan.State);
			if (!Source.IsSet())
			{
				if (ForcedRoll > 0) TransitionTrace.Add(TEXT("Нет данных   ") + Node->Chance.Tag.ToString());
				return false;
			}
			const int64 Value = FMath::Clamp<int64>(Source.GetValue(), -1000, 1000);
			const int64 Chance = FMath::Clamp<int64>(Value - Node->Difficulty, 0, 100);
			const int32 Roll = ForcedRoll > 0 ? ForcedRoll : FMath::RandRange(1, 100);
			if (ForcedRoll > 0) TransitionTrace.Add(FString::Printf(TEXT("%s   d100 = %d   /   %d%%"),
				*Node->Chance.Tag.ToString(), Roll, int32(Chance)));
			Current = Roll <= Chance ? Node->Next : Node->Alternate;
			break;
		}
		case EFOLDDialogueKind::Effect:
			if (!Plan.Apply(Node->Effects)) return false;
			Current = Node->Next;
			break;
		case EFOLDDialogueKind::Call:
			if (Returns.Num() >= 16) return false;
			Returns.Add(Node->Alternate);
			Current = Node->Next;
			break;
		case EFOLDDialogueKind::Return:
			if (Returns.IsEmpty()) return false;
			Current = Returns.Pop();
			break;
		case EFOLDDialogueKind::End:
			Exit = Node->Exit;
			bFinished = true;
			return true;
		}
	}
	return false;
}

bool FFOLDDialogueSession::Choose(const UFOLDDialogueDefinition& Definition, const FFOLDChoiceToken& Token,
	FFOLDRulePlan& Plan, int32 ForcedRoll)
{
	if (bFinished || !ID.IsValid() || Token.Session != ID || Token.Step != Step || Step == MAX_int32) return false;
	const auto* Node = Definition.Nodes.Find(Current);
	if (!Node || Node->Kind != EFOLDDialogueKind::Speech) return false;
	const auto* Selected = Node->Replies.FindByPredicate([&Token](const FFOLDReply& Reply)
	{
		return Reply.ID == Token.Reply;
	});
	if (!Selected || !Selected->Visible.Meets(Plan.State) || !Selected->Available.Meets(Plan.State)) return false;

	auto Candidate = *this;
	auto Pending = Plan;
	Candidate.Current = Selected->Next;
	++Candidate.Step;
	TransitionTrace.Reset();
	if (!Pending.Apply(Selected->Effects)) return false;
	if (!Candidate.Advance(Definition, Pending, ForcedRoll))
	{
		TransitionTrace = MoveTemp(Candidate.TransitionTrace);
		return false;
	}
	*this = MoveTemp(Candidate);
	Plan = MoveTemp(Pending);
	return true;
}

FFOLDConversationView FFOLDDialogueSession::Describe(const UFOLDDialogueDefinition& Definition,
	const FFOLDRuleContext& Context, bool bDebug) const
{
	FFOLDConversationView View;
	const auto* Node = Definition.Nodes.Find(Current);
	if (!Node || bFinished) return View;
	View.Speaker = Node->Speaker;
	View.Line = Node->Text;
	for (const auto& Reply : Node->Replies)
	{
		auto* Trace = bDebug ? &View.Diagnostics : nullptr;
		if (Trace) Trace->Add(Reply.Text.ToString());
		if (!Reply.Visible.Meets(Context, Trace))
		{
			if (Trace) Trace->Add(TEXT("Скрыто"));
			continue;
		}
		auto& Row = View.Responses.AddDefaulted_GetRef();
		Row.Token = { ID, Step, Reply.ID };
		Row.Text = Reply.Text;
		Row.bEnabled = Reply.Available.Meets(Context, Trace);
		if (!Row.bEnabled) Row.Reason = Reply.LockedReason;
	}
	return View;
}
