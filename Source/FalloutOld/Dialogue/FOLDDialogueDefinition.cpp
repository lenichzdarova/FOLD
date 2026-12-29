#include "Dialogue/FOLDDialogueDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

TArray<FGuid> FFOLDDialogueNode::Destinations() const
{
	switch (Kind)
	{
	case EFOLDDialogueKind::Speech:
	{
		TArray<FGuid> Results;
		for (const auto& Reply : Replies) Results.Add(Reply.Next);
		return Results;
	}
	case EFOLDDialogueKind::Branch:
	case EFOLDDialogueKind::Check:
	case EFOLDDialogueKind::Call: return { Next, Alternate };
	case EFOLDDialogueKind::Effect: return { Next };
	default: return {};
	}
}

TArray<FFOLDDialogueIssue> UFOLDDialogueDefinition::CollectIssues() const
{
	TArray<FFOLDDialogueIssue> Issues;
	if (!Nodes.Contains(Entry)) Issues.Add({{}, TEXT("Не задана точка входа")});

	TSet<FGuid> ReplyIDs;
	for (const auto& Pair : Nodes)
	{
		const auto& Node = Pair.Value;
		const FGuid ID = Pair.Key;
		const FString Label = ID.ToString().Left(8) + TEXT("  ");
		if (!ID.IsValid()) Issues.Add({ID, TEXT("Пустой GUID узла")});
		if (Node.Kind == EFOLDDialogueKind::Speech)
		{
			if (Node.Text.IsEmptyOrWhitespace() || Node.Replies.IsEmpty())
				Issues.Add({ID, Label + TEXT("Нет текста или ответов")});
			bool bFallback = false;
			for (int32 Index = 0; Index < Node.Replies.Num(); ++Index)
			{
				const auto& Reply = Node.Replies[Index];
				const auto Error = [&](const TCHAR* Reason)
				{
					const FString Message = FString::Printf(TEXT("%sОтвет %d «%s» · %s"), *Label, Index + 1,
						*Reply.Text.ToString().Left(42).Replace(TEXT("\n"), TEXT(" ")), Reason);
					Issues.Add({ID, Message, false, Reply.ID});
				};
				if (!Nodes.Contains(Reply.Next)) Error(TEXT("Выход не подключён"));
				if (Reply.Text.IsEmptyOrWhitespace()) Error(TEXT("Пустой ответ"));
				if (!Reply.ID.IsValid() || ReplyIDs.Contains(Reply.ID)) Error(TEXT("Пустой или повторный GUID"));
				ReplyIDs.Add(Reply.ID);
				if (!Reply.Visible.IsConfigured() || !Reply.Available.IsConfigured() || !Reply.Effects.IsConfigured())
					Error(TEXT("Неполное условие или последствие"));
				bFallback |= Reply.Repeat == EFOLDReplyRepeat::Allow && Reply.Visible.Groups.IsEmpty() && Reply.Available.Groups.IsEmpty();
			}
			if (!bFallback) Issues.Add({ID, Label + TEXT("Нет безусловного ответа"), true});
			continue;
		}
		for (FGuid Destination : Node.Destinations())
		{
			if (!Nodes.Contains(Destination)) Issues.Add({ID, Label + TEXT("Выход не подключён")});
		}
		if ((Node.Kind == EFOLDDialogueKind::Branch && !Node.Condition.IsConfigured())
			|| (Node.Kind == EFOLDDialogueKind::Check && !Node.Chance.IsConfigured())
			|| (Node.Kind == EFOLDDialogueKind::Effect && !Node.Effects.IsConfigured()))
			Issues.Add({ID, Label + TEXT("Неполная настройка узла")});
	}
	if (!Issues.ContainsByPredicate([](const FFOLDDialogueIssue& Issue) { return !Issue.bWarning; }))
		ValidateFlow(Issues);
	return Issues;
}

bool UFOLDDialogueDefinition::Validate(TArray<FString>& Errors, TArray<FString>& Warnings) const
{
	Errors.Reset();
	Warnings.Reset();
	for (auto& Issue : CollectIssues())
		(Issue.bWarning ? Warnings : Errors).Add(MoveTemp(Issue.Message));
	return Errors.IsEmpty();
}

#if WITH_EDITOR
EDataValidationResult UFOLDDialogueDefinition::IsDataValid(FDataValidationContext& Context) const
{
	TArray<FString> Errors, Warnings;
	Validate(Errors, Warnings);
	for (const auto& Message : Errors) Context.AddError(FText::FromString(Message));
	for (const auto& Message : Warnings) Context.AddWarning(FText::FromString(Message));
	return Errors.IsEmpty() ? EDataValidationResult::Valid : EDataValidationResult::Invalid;
}
#endif
