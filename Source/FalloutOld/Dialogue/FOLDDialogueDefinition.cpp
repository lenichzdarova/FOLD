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

bool UFOLDDialogueDefinition::Validate(TArray<FString>& Errors, TArray<FString>& Warnings) const
{
	Errors.Reset();
	Warnings.Reset();
	if (!Nodes.Contains(Entry)) Errors.Add(TEXT("Не задана точка входа"));

	TSet<FGuid> ReplyIDs;
	TSet<FGuid> Reachable;
	TArray<FGuid> Pending{ Entry };
	while (!Pending.IsEmpty())
	{
		const FGuid ID = Pending.Pop();
		if (Reachable.Contains(ID)) continue;
		Reachable.Add(ID);
		if (const auto* Node = Nodes.Find(ID)) Pending.Append(Node->Destinations());
	}

	// Remove nodes with a safe stopping point. An automatic path must yield to the user.
	TSet<FGuid> Automatic;
	bool bHasEnd = false;
	for (const auto& Pair : Nodes)
	{
		const auto& Node = Pair.Value;
		bHasEnd |= Node.Kind == EFOLDDialogueKind::End && Reachable.Contains(Pair.Key);
		const FString Label = Pair.Key.ToString().Left(8) + TEXT("  ");
		if (!Pair.Key.IsValid()) Errors.Add(TEXT("Пустой GUID узла"));
		if (!Reachable.Contains(Pair.Key)) Warnings.Add(Label + TEXT("Нет пути от входа"));
		for (FGuid Destination : Node.Destinations())
		{
			if (!Nodes.Contains(Destination)) Errors.Add(Label + TEXT("Выход не подключён"));
		}
		if (Node.Kind == EFOLDDialogueKind::Speech)
		{
			if (Node.Text.IsEmpty() || Node.Replies.IsEmpty()) Errors.Add(Label + TEXT("Нет текста или ответов"));
			bool bFallback = false;
			for (const auto& Reply : Node.Replies)
			{
				if (!Reply.ID.IsValid() || ReplyIDs.Contains(Reply.ID) || Reply.Text.IsEmpty())
					Errors.Add(Label + TEXT("Пустой ответ или повтор GUID"));
				ReplyIDs.Add(Reply.ID);
				if (!Reply.Visible.IsConfigured() || !Reply.Available.IsConfigured() || !Reply.Effects.IsConfigured())
					Errors.Add(Label + TEXT("Неполное условие или последствие"));
				bFallback |= Reply.Visible.Groups.IsEmpty() && Reply.Available.Groups.IsEmpty();
			}
			if (!bFallback) Warnings.Add(Label + TEXT("Нет безусловного ответа"));
		}
		else if (Node.Kind != EFOLDDialogueKind::Return && Node.Kind != EFOLDDialogueKind::End)
		{
			Automatic.Add(Pair.Key);
			if ((Node.Kind == EFOLDDialogueKind::Branch && !Node.Condition.IsConfigured())
				|| (Node.Kind == EFOLDDialogueKind::Check && !Node.Chance.IsConfigured())
				|| (Node.Kind == EFOLDDialogueKind::Effect && !Node.Effects.IsConfigured()))
				Errors.Add(Label + TEXT("Неполная настройка узла"));
		}
	}
	bool bChanged;
	do
	{
		bChanged = false;
		for (auto It = Automatic.CreateIterator(); It; ++It)
		{
			const auto Targets = Nodes.FindChecked(*It).Destinations();
			if (!Targets.ContainsByPredicate([&](FGuid Target) { return Automatic.Contains(Target); }))
			{
				It.RemoveCurrent();
				bChanged = true;
			}
		}
	} while (bChanged);
	if (!Automatic.IsEmpty()) Errors.Add(TEXT("Цикл автоматических переходов без ввода"));
	if (!bHasEnd)
		Errors.Add(TEXT("Нет завершения диалога"));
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
