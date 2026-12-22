#include "UI/FOLDInteractionPopup.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"

TSharedRef<SWidget> UFOLDInteractionPopup::RebuildWidget()
{
	auto List = SNew(SScrollBox);
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		auto Label = SNew(STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle(Index == 0 ? "Bold" : "Regular", 11))
			.ColorAndOpacity(FLinearColor(0.82f, 0.95f, 0.76f))
			.Text(Rows[Index]);
		if (bNotice)
		{
			List->AddSlot().Padding(10, 7)[Label];
			continue;
		}
		List->AddSlot().Padding(0, 1)
		[
			SNew(SButton)
			.ContentPadding(FMargin(12, 7))
			.ButtonColorAndOpacity(FLinearColor(0.075f, 0.145f, 0.11f))
			.OnClicked_Lambda([Weak = TWeakObjectPtr<UFOLDInteractionPopup>(this), Index]()
			{
				if (auto* Popup = Weak.Get()) Popup->OnChoice.ExecuteIfBound(Index);
				return FReply::Handled();
			})
			[Label]
		];
	}
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.012f, 0.023f, 0.019f, 0.98f))
		.Padding(4)
		[
			SNew(SBox).WidthOverride(220.f).MaxDesiredHeight(270.f)[List]
		];
}
