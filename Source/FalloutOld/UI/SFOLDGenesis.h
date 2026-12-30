#pragma once

#include "CoreMinimal.h"
#include "UI/FOLDCharacterPreview.h"
#include "UI/FOLDRetroCanvas.h"

class UFOLDCharacterScreen;
class UFOLDCharacterDefinition;
class SEditableTextBox;
struct FFOLDCharacterStats;

class SFOLDGenesis final : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFOLDGenesis) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, UFOLDCharacterScreen* Owner, UFOLDCharacterDefinition* Definition, bool bMenu);
	bool Back();
	virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;

private:
	using FPanel = FOLDRetro::FFOLDRetroCanvas;
	enum class EView : uint8 { Profiles, Sheet, Name, Age, Gender, Appearance, Options, Reset };
	void Draw(int32 Focus = INDEX_NONE);
	void Open(EView Next);
	void Pick(int32 Index);
	void Commit();
	void Accept();
	void Change(int32 Field, int32 Delta);
	void Toggle(FGameplayTag ChoiceTag, bool bTrait);
	void Describe(int32 Id);
	void Option(int32 Command);
	void Profiles(FPanel& Panel);
	void Sheet(FPanel& Panel);
	void Appearance(FPanel& Panel);
	void Options(FPanel& Panel);
	void Identity(FPanel& Panel);
	void Track(TSharedRef<SWidget> Button, int32 Id);
	void Explain(TSharedRef<SButton> Button, int32 Id);
	EActiveTimerReturnType FocusControl(double, float);
	EActiveTimerReturnType RefreshModel(double, float);
	int32 PendingCaptures = 0;

	TWeakObjectPtr<UFOLDCharacterScreen> Screen;
	TWeakObjectPtr<UFOLDCharacterDefinition> Type;
	FFOLDCharacterDraft Draft;
	FFOLDIndividual Working;
	FFOLDCharacterPreview Preview;
	TSharedPtr<SEditableTextBox> NameInput;
	TSharedPtr<SBox> Card;
	TMap<int32, TWeakPtr<SWidget>> Controls;
	FString Error;
	EView View = EView::Profiles;
	bool bFromMenu = false;
	bool bSubmitted = false;
	bool bFocusQueued = false;
	int32 Current = 0;
	int32 Highlight = 0;
	int32 Desired = INDEX_NONE;
};
