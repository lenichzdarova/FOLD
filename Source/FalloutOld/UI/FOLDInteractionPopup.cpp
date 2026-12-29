#include "UI/FOLDInteractionPopup.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void UFOLDInteractionPopup::Configure(TArray<FText> Labels, FOnChoice Callback)
{
	Rows = MoveTemp(Labels);
	OnChoice = MoveTemp(Callback);
}

TSharedRef<SWidget> UFOLDInteractionPopup::RebuildWidget()
{
	return SNew(SBorder)
		.Visibility(EVisibility::Visible)
		.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
		.Padding(0.f)
		.OnMouseButtonDown_UObject(this, &ThisClass::Dismiss)
		[
			SAssignNew(ContentBox, SBox).HAlign(HAlign_Left).VAlign(VAlign_Top)
		];
}

void UFOLDInteractionPopup::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (!ContentBox || !IsActivated()) return;

	// CommonUI pools widgets. Rebuild the choices on every activation.
	auto Menu = BuildMenu();
	Menu->SlatePrepass(1.f);
	const FVector2D Size = Menu->GetDesiredSize();
	const float Scale = FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this));
	const FVector2D View = UWidgetLayoutLibrary::GetViewportSize(this) / Scale;
	const FVector2D Anchor = UWidgetLayoutLibrary::GetMousePositionOnViewport(this) + FVector2D(8, 8);
	const double X = FMath::Clamp(Anchor.X, 0., FMath::Max(0., View.X - Size.X));
	const double Y = FMath::Clamp(Anchor.Y, 0., FMath::Max(0., View.Y - Size.Y));
	ContentBox->SetPadding(FMargin(static_cast<float>(X), static_cast<float>(Y), 0.f, 0.f));
	ContentBox->SetContent(Menu);
}

TSharedRef<SWidget> UFOLDInteractionPopup::BuildMenu()
{
	auto List = SNew(SVerticalBox);
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		List->AddSlot().AutoHeight().Padding(0, 1)
		[
			SNew(SButton)
			.ContentPadding(FMargin(12, 7))
			.ButtonColorAndOpacity(FLinearColor(0.075f, 0.145f, 0.11f))
			.OnClicked_UObject(this, &ThisClass::Select, Index)
			[
				SNew(STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle(Index == 0 ? "Bold" : "Regular", 11))
				.ColorAndOpacity(FLinearColor(0.82f, 0.95f, 0.76f))
				.WrapTextAt(196.f)
				.Text(Rows[Index])
			]
		];
	}
	// A short menu should have exactly the combined height of its buttons.
	TSharedRef<SWidget> Body = List;
	List->SlatePrepass(1.f);
	if (List->GetDesiredSize().Y > 270.f)
	{
		auto Scroll = SNew(SScrollBox);
		Scroll->AddSlot()[List];
		Body = Scroll;
	}
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.012f, 0.023f, 0.019f, 0.98f))
		.Padding(4)
		[
			SNew(SBox).WidthOverride(220.f).MaxDesiredHeight(270.f)[Body]
		];
}

FReply UFOLDInteractionPopup::Select(int32 Index)
{
	if (IsActivated() && Rows.IsValidIndex(Index))
	{
		// Release the menu layer before a command can open a dialogue.
		auto Callback = MoveTemp(OnChoice);
		DeactivateWidget();
		Callback.ExecuteIfBound(Index);
	}
	return FReply::Handled();
}

FReply UFOLDInteractionPopup::Dismiss(const FGeometry& Geometry, const FPointerEvent& Event)
{
	DeactivateWidget();
	return FReply::Handled();
}

void UFOLDInteractionPopup::NativeOnDeactivated()
{
	OnChoice.Unbind();
	Rows.Reset();
	if (ContentBox) ContentBox->SetContent(SNullWidget::NullWidget);
	Super::NativeOnDeactivated();
}

void UFOLDInteractionPopup::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	ContentBox.Reset();
}
