#include "FOLDDialogueEditor.h"

#include "Dialogue/FOLDDialogueDefinition.h"
#include "FOLDDialogueGraph.h"
#include "FOLDDialogueToolkit.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, FOLDDialogueEditor)

UFOLDDialogueFactory::UFOLDDialogueFactory()
{
	SupportedClass = UFOLDDialogueDefinition::StaticClass();
	bCreateNew = true;
	bEditAfterNew = true;
}

UObject* UFOLDDialogueFactory::FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName,
	EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	auto* Asset = NewObject<UFOLDDialogueDefinition>(InParent, InClass, InName, Flags | RF_Transactional);
	UFOLDDialogueGraph::Open(*Asset);
	return Asset;
}

FText UAssetDefinition_FOLDDialogue::GetAssetDisplayName() const
{
	return NSLOCTEXT("FOLD", "DialogueAsset", "Диалог FOLD");
}

FLinearColor UAssetDefinition_FOLDDialogue::GetAssetColor() const
{
	return { 0.18f, 0.66f, 0.32f };
}

TSoftClassPtr<UObject> UAssetDefinition_FOLDDialogue::GetAssetClass() const
{
	return UFOLDDialogueDefinition::StaticClass();
}

TConstArrayView<FAssetCategoryPath> UAssetDefinition_FOLDDialogue::GetAssetCategories() const
{
	static const FAssetCategoryPath Categories[]{ FAssetCategoryPath(NSLOCTEXT("FOLD", "Category", "FOLD")) };
	return Categories;
}

EAssetCommandResult UAssetDefinition_FOLDDialogue::OpenAssets(const FAssetOpenArgs& OpenArgs) const
{
	for (auto* Asset : OpenArgs.LoadObjects<UFOLDDialogueDefinition>())
	{
		auto Toolkit = MakeShared<FFOLDDialogueToolkit>();
		Toolkit->Open(*Asset, OpenArgs.GetToolkitMode(), OpenArgs.ToolkitHost);
	}
	return EAssetCommandResult::Handled;
}
