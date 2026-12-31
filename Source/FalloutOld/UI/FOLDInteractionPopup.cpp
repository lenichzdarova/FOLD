#include "UI/FOLDInteractionPopup.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SNullWidget.h"
#include "UI/FOLDRetroCanvas.h"
#include "Core/FOLDGameplayTags.h"
#include "Actions/FOLDTargetAction.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

void UFOLDInteractionPopup::Configure(TArray<FText> Labels, FOnChoice Callback, TArray<FGameplayTag> Actions,
	TOptional<FVector2D> ScreenPosition)
{
	MenuPosition = ScreenPosition;
	Commands = MoveTemp(Actions);
	Rows = MoveTemp(Labels);
	OnChoice = MoveTemp(Callback);
}

TSharedRef<SWidget> UFOLDInteractionPopup::RebuildWidget()
{
	// The custom Slate root still needs CommonUI's activation and focus routing.
	Super::RebuildWidget();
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

	if (Rows.IsEmpty()) return DeactivateWidget();
	auto Menu = BuildMenu();
	Menu->SlatePrepass(1.f);
	const FVector2D Size = Menu->GetDesiredSize();
	const FVector2D Point = MenuPosition.IsSet()
		? UWidgetLayoutLibrary::GetViewportWidgetGeometry(this).AbsoluteToLocal(*MenuPosition)
		: UWidgetLayoutLibrary::GetMousePositionOnViewport(this);
	const FVector2D Anchor = Point + FVector2D(8, 8);
	ContentBox->SetPadding(TAttribute<FMargin>::CreateWeakLambda(this, [this, Size, Anchor]
	{
		const float Scale = FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(this));
		return Placement(Anchor, Size, UWidgetLayoutLibrary::GetViewportSize(this) / Scale);
	}));
	ContentBox->SetContent(Menu);
}

FMargin UFOLDInteractionPopup::Placement(FVector2D Anchor, FVector2D Size, FVector2D View)
{
	return FMargin(FMath::Clamp(Anchor.X, 0., FMath::Max(0., View.X - Size.X)),
		FMath::Clamp(Anchor.Y, 0., FMath::Max(0., View.Y - Size.Y)), 0.f, 0.f);
}

TSharedRef<SWidget> UFOLDInteractionPopup::BuildMenu()
{
	using namespace FOLDRetro;
	auto Options = SNew(SVerticalBox);
	const auto* Theme = UFOLDRetroTheme::Get();
	const auto* View = Theme ? Theme->Views.Find(TEXT("Context")) : nullptr;
	auto Row = View ? View->Size * 2 : FVector2D(292,76);
	// The second menu also shows the stack balance and AP. Keep them inside the metal rim.
	const bool bItems = Commands.Num()==Rows.Num() && !Commands.IsEmpty()
		&& !Commands.ContainsByPredicate([](FGameplayTag Tag){ return Tag != FOLDTags::UseOn; });
	if (bItems) Row.X = FMath::Max(440., Row.X);
	for (int32 I=0; I<Rows.Num(); ++I)
	{
		const auto Tag = Commands.IsValidIndex(I) ? Commands[I] : FGameplayTag();
		const auto* Rule = UFOLDTargetSettings::Find(Tag);
		const FName Icon = Rule ? Rule->Icon : Tag==FOLDTags::Attack ? TEXT("Fist") : Tag==FOLDTags::Trade ? TEXT("Coins") :
			Tag==FOLDTags::Talk ? TEXT("Radio") : Tag==FOLDTags::Inspect ? TEXT("Optics") :
			Tag==FOLDTags::OpenDoor || Tag==FOLDTags::CloseDoor ? TEXT("DoorKey") :
			Tag==FOLDTags::Loot || Tag==FOLDTags::PickUp ? TEXT("Pack") : TEXT("Unknown");
		auto Caption = SNew(STextBlock).Text(Rows[I])
			.Font(FCoreStyle::GetDefaultFontStyle("Regular",bItems ? 16 : 18)).ColorAndOpacity(Ivory)
			.WrapTextAt(Row.X-108).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
		auto Face = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14,12,22,12)
				[SNew(SBox).WidthOverride(48).HeightOverride(48)[Image(Icon)]]
			+ SHorizontalBox::Slot().VAlign(VAlign_Center).Padding(0,bItems ? 18 : 12,20,bItems ? 18 : 12)[Caption];
		auto Button = Action(Face, [Weak=TWeakObjectPtr<UFOLDInteractionPopup>(this),I]
		{
			if (auto* Popup = Weak.Get()) Popup->Select(I);
		}, Rows[I].ToString());
		Options->AddSlot().AutoHeight()
		[
			SNew(SBox).MinDesiredHeight(Row.Y)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					// Decorative nine-slice must never set the row height.
					SNew(SBox).HeightOverride(0)[Picture(Theme ? Theme->Texture(TEXT("Well")) : nullptr,false,FVector2D(9,9))]
				]
				+ SOverlay::Slot()[Button]
			]
		];
	}
	constexpr float Limit = 760.f;
	Options->SlatePrepass(1.f);
	if (Options->GetDesiredSize().Y <= Limit)
		return SNew(SBox).WidthOverride(Row.X)[Options];
	auto Scroll = List();
	Scroll->AddSlot()[Options];
	return SNew(SBox).WidthOverride(Row.X+12).HeightOverride(Limit)[Scroll];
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
	Commands.Reset();
	if (ContentBox)
	{
		ContentBox->SetPadding(FMargin(0));
		ContentBox->SetContent(SNullWidget::NullWidget);
	}
	Super::NativeOnDeactivated();
}

void UFOLDInteractionPopup::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	ContentBox.Reset();
}
