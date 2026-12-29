#include "Dialogue/FOLDDialogueSession.h"

namespace
{
	enum class EReplyState : uint8 { Hidden, Locked, Repeated, Enabled };

	// Rendering and token validation must agree, including after a saved game is restored.
	EReplyState EvaluateReply(const FFOLDReply& Reply, const FFOLDRuleContext& Context, TArray<FString>* Trace)
	{
		if (!Reply.Visible.Meets(Context, Trace)) return EReplyState::Hidden;
		if (Context.ChosenReplies.Contains(Reply.ID))
		{
			if (Reply.Repeat == EFOLDReplyRepeat::Hide) return EReplyState::Hidden;
			if (Reply.Repeat == EFOLDReplyRepeat::Disable) return EReplyState::Repeated;
		}
		return Reply.Available.Meets(Context, Trace) ? EReplyState::Enabled : EReplyState::Locked;
	}
}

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
	for (int32 Hop = 0; Hop < FOLDDialogue::MaxTransitionNodes; ++Hop)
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
				if (ForcedRoll > 0) TransitionTrace.Add(TEXT("Нет данных   ") + Node->Chance.DescribeSource());
				return false;
			}
			const int64 Value = FMath::Clamp<int64>(Source.GetValue(), -1000, 1000);
			const int64 Chance = FMath::Clamp<int64>(Value - Node->Difficulty, 0, 100);
			const int32 Roll = ForcedRoll > 0 ? ForcedRoll : FMath::RandRange(1, 100);
			if (ForcedRoll > 0) TransitionTrace.Add(FString::Printf(TEXT("%s   d100 = %d   /   %d%%"),
				*Node->Chance.DescribeSource(), Roll, int32(Chance)));
			Current = Roll <= Chance ? Node->Next : Node->Alternate;
			break;
		}
		case EFOLDDialogueKind::Effect:
			if (!Plan.Apply(Node->Effects))
			{
				if (ForcedRoll > 0) TransitionTrace.Add(TEXT("Не удалось применить последствия узла ") + Current.ToString().Left(8));
				return false;
			}
			Current = Node->Next;
			break;
		case EFOLDDialogueKind::Call:
			if (Returns.Num() >= FOLDDialogue::MaxCallDepth) return false;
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
	if (!Selected || !Selected->ID.IsValid() || EvaluateReply(*Selected, Plan.State, nullptr) != EReplyState::Enabled)
		return false;

	auto Candidate = *this;
	auto Pending = Plan;
	Candidate.Current = Selected->Next;
	++Candidate.Step;
	TransitionTrace.Reset();
	if (!Pending.Apply(Selected->Effects))
	{
		if (ForcedRoll > 0) TransitionTrace.Add(TEXT("Не удалось применить последствия ответа ") + Token.Reply.ToString().Left(8));
		return false;
	}
	Pending.State.ChosenReplies.Add(Selected->ID);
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
	View.Step = Step;
	const auto* Node = Definition.Nodes.Find(Current);
	if (!Node || bFinished) return View;
	View.Speaker = Node->Speaker;
	View.Line = Node->Text;
	for (const auto& Reply : Node->Replies)
	{
		auto* Trace = bDebug ? &View.Diagnostics : nullptr;
		const bool bChosen = Context.ChosenReplies.Contains(Reply.ID);
		if (Trace) Trace->Add(Reply.ID.ToString().Left(8) + TEXT("  ") + Reply.Text.ToString());
		const auto State = EvaluateReply(Reply, Context, Trace);
		if (State == EReplyState::Hidden)
		{
			if (Trace) Trace->Add(bChosen && Reply.Repeat == EFOLDReplyRepeat::Hide
				? TEXT("Скрыто после выбора") : TEXT("Скрыто по условию"));
			continue;
		}
		auto& Row = View.Responses.AddDefaulted_GetRef();
		Row.Token = { ID, Step, Reply.ID };
		Row.Text = Reply.Text;
		const auto* Next = Definition.Nodes.Find(Reply.Next);
		Row.bOpensTrade = Next && Next->Kind==EFOLDDialogueKind::End && Next->Exit==EFOLDDialogueExit::Trade;
		Row.bPreviouslyChosen = bChosen;
		Row.bEnabled = State == EReplyState::Enabled;
		if (!Row.bEnabled)
		{
			Row.Reason = State == EReplyState::Repeated
				? NSLOCTEXT("FOLD", "DialogueRepeated", "Уже обсуждали.") : Reply.LockedReason;
			if (Trace) Trace->Add(TEXT("Недоступно  ") + Row.Reason.ToString());
		}
	}
	if (!View.HasEnabledResponse())
	{
		View.Notice = NSLOCTEXT("FOLD", "DialogueNoReplies", "Нет доступных ответов. Можно завершить разговор.");
		if (bDebug) View.Diagnostics.Insert(Current.ToString().Left(8)
			+ TEXT("  Нет доступных ответов для текущего профиля. Проверьте условия и добавьте выход."), 0);
	}
	return View;
}
