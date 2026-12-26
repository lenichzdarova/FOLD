#include "Dialogue/FOLDDialoguePanel.h"

#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor Phosphor(0.55f, 0.88f, 0.39f);
	const FLinearColor Amber(1.f, 0.60f, 0.18f);
	const FLinearColor Glass(0.009f, 0.022f, 0.016f);
	const FLinearColor Steel(0.16f, 0.145f, 0.115f);
	const FLinearColor Rim(0.32f, 0.28f, 0.20f);

	TSharedRef<SWidget> Frame(FLinearColor Color, float Padding, TSharedRef<SWidget> Content)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Color)
			.Padding(Padding)
			[Content];
	}

	TSharedRef<STextBlock> Label(const FText& Text, int32 Size, FLinearColor Color)
	{
		return SNew(STextBlock).Text(Text).ColorAndOpacity(Color).AutoWrapText(true)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", Size))
			.ShadowOffset(FVector2D(1, 1)).ShadowColorAndOpacity(FLinearColor::Black);
	}

	TSharedRef<SWidget> MakeMonitor(UTexture2D* Texture)
	{
		auto Display = SNew(SOverlay);
		if (Texture)
		{
			const TSharedRef<FSlateBrush> Brush = MakeShared<FSlateBrush>();
			Brush->SetResourceObject(Texture);
			Brush->SetImageSize(FVector2f(Texture->GetSizeX(), Texture->GetSizeY()));
			Display->AddSlot()
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
				[
					SNew(SImage).Image_Lambda([Brush]() -> const FSlateBrush* { return &Brush.Get(); })
				]
			];
		}
		else
		{
			Display->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)
			[Label(NSLOCTEXT("FOLD", "AudioOnly", "АУДИОКАНАЛ"), 14, Phosphor)];
		}
		auto Scan = SNew(SVerticalBox);
		for (int32 Index = 0; Index < 48; ++Index)
		{
			Scan->AddSlot().FillHeight(1.f).VAlign(VAlign_Top)
			[
				SNew(SBox).HeightOverride(1.f)
				[Frame(FLinearColor(0, 0, 0, 0.15f), 0.f, SNullWidget::NullWidget)]
			];
		}
		Display->AddSlot()[Scan];
		return Frame(Rim, 2.f, Frame(FLinearColor::Black, 5.f, Frame(Glass, 6.f, Display)));
	}
}

TSharedRef<SWidget> FOLDDialoguePanel::Build(const FFOLDConversationView& View, UTexture2D* Portrait,
	TFunction<void(FFOLDChoiceToken)> Choose, TFunction<void()> Leave)
{
	auto Answers = SNew(SScrollBox);
	for (int32 Index = 0; Index < View.Responses.Num(); ++Index)
	{
		const auto& Row = View.Responses[Index];
		auto Copy = SNew(SVerticalBox);
		Copy->AddSlot().AutoHeight()[Label(Row.Text, 14, Row.bPreviouslyChosen ? Phosphor * 0.72f : Phosphor)];
		if (!Row.bEnabled && !Row.Reason.IsEmpty())
			Copy->AddSlot().AutoHeight()[Label(Row.Reason, 11, Amber)];
		Answers->AddSlot().Padding(0, 2)
		[
			SNew(SButton).IsEnabled(Row.bEnabled)
			.ButtonColorAndOpacity(FLinearColor(0.055f, 0.095f, 0.07f))
			.ContentPadding(FMargin(12, 8))
			.OnClicked_Lambda([Choose, Token = Row.Token]()
			{
				Choose(Token);
				return FReply::Handled();
			})
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 16, 0)
				[Label(FText::AsNumber(Index + 1), 14, Amber)]
				+ SHorizontalBox::Slot().FillWidth(1.f)[Copy]
			]
		];
	}

	auto Text = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)[Label(View.Speaker, 19, Amber)]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[SNew(SScrollBox) + SScrollBox::Slot()[Label(View.Line, 16, FLinearColor(0.96f, 0.87f, 0.62f))]]
		+ SVerticalBox::Slot().AutoHeight()[Label(View.Notice, 12, Amber)];

	auto Console = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[Label(FText::FromString(TEXT("●   F O L D")), 11, Amber)]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton).Text(NSLOCTEXT("FOLD", "LeaveDialogue", "Завершить разговор   [Esc]"))
				.ButtonColorAndOpacity(FLinearColor(0.33f, 0.13f, 0.055f))
				.OnClicked_Lambda([Leave]() { Leave(); return FReply::Handled(); })
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f).Padding(0, 9)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(0.34f)[MakeMonitor(Portrait)]
			+ SHorizontalBox::Slot().FillWidth(0.66f).Padding(10, 0, 0, 0)
			[Frame(Rim, 2.f, Frame(Glass, 18.f, Text))]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)[Frame(FLinearColor::Black, 3.f, Frame(Glass, 9.f, Answers))];

	return SNew(SBox).WidthOverride(810.f).HeightOverride(550.f)
		[Frame(FLinearColor::Black, 4.f, Frame(Rim, 2.f, Frame(Steel, 13.f, Console)))];
}
