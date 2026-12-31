#include "UI/FOLDRetroCanvas.h"

#include "Blueprint/UserWidget.h"
#include "Widgets/SOverlay.h"
#include "Engine/Texture2D.h"
#include "GameplayActors/FOLDCharacter.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SSpacer.h"

namespace FOLDRetro
{
	AFOLDCharacter* Selected(const UUserWidget& Owner)
	{
		auto* PC = Owner.GetOwningPlayer();
		const auto* Selection = PC ? PC->FindComponentByClass<UFOLDSelectionComponent>() : nullptr;
		return Selection ? Cast<AFOLDCharacter>(Selection->GetSelected()) : nullptr;
	}

	FString Label(FName Key)
	{
		FString Value = Key.ToString();
		int32 Separator;
		if (Value.FindLastChar('.', Separator)) Value.RightChopInline(Separator+1);
		if (Value.FindLastChar(':', Separator)) Value.RightChopInline(Separator+1);
		const auto* Theme = UFOLDRetroTheme::Get();
		const auto* Title = Theme ? Theme->Labels.Find(FName(*Value)) : nullptr;
		return Title ? *Title : Value;
	}

	FWidget Picture(UTexture2D* Texture, bool bFit, FVector2D Edge, FLinearColor Tint)
	{
		if (!Texture) return SNew(SSpacer);
		auto Brush = MakeShared<FSlateBrush>();
		Brush->SetResourceObject(Texture);
		Brush->SetImageSize(FVector2f(Texture->GetSizeX(), Texture->GetSizeY()));
		if (!Edge.IsZero())
		{
			const auto& Slice = UFOLDRetroTheme::Get()->Slice;
			Brush->Margin = FMargin(Slice.X, Slice.Y);
			Brush->DrawAs = ESlateBrushDrawType::Box;
			Brush->SetImageSize(FVector2f(2*Edge.X/Slice.X, 2*Edge.Y/Slice.Y));
		}
		auto Art = SNew(SImage).Visibility(EVisibility::HitTestInvisible).ColorAndOpacity(Tint)
			.Image_Lambda([Brush]() -> const FSlateBrush* { return &Brush.Get(); });
		if (!bFit) return Art;
		return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).Visibility(EVisibility::HitTestInvisible)[Art];
	}

	FWidget Image(FName Key, bool bFit)
	{
		const auto* Theme = UFOLDRetroTheme::Get();
		return Picture(Theme ? Theme->Texture(Key) : nullptr, bFit);
	}

	FWidget Line(const FString& Value, float Size, FLinearColor Color, bool bBold, bool bWrap)
	{
		auto Copy = SNew(STextBlock).Text(FText::FromString(Value)).AutoWrapText(bWrap)
			.WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
			.Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FMath::RoundToInt(1.5f*Size)))
			.ColorAndOpacity(Color).ShadowOffset(FVector2D(1.6,2)).ShadowColorAndOpacity(FLinearColor(0,0,0,.8f))
			.Visibility(EVisibility::HitTestInvisible);
		if (bWrap) return Copy;
		return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			.Visibility(EVisibility::HitTestInvisible)[Copy];
	}

	static FButtonStyle MakeButtonStyle()
	{
		auto Shade = [](FLinearColor Color)
		{
			auto Brush = *FCoreStyle::Get().GetBrush("WhiteBrush");
			Brush.TintColor = Color;
			return Brush;
		};
		FButtonStyle Style;
		Style.SetNormal(Shade(FLinearColor::Transparent)).SetHovered(Shade(FLinearColor(1,.7f,.21f,.18f)))
			.SetPressed(Shade(FLinearColor(0,0,0,.36f))).SetNormalPadding(FMargin(0))
			.SetPressedPadding(FMargin(0,2,0,0));
		return Style;
	}

	TSharedRef<SButton> Action(FWidget Content, FClick Click, const FString& Hint, bool bEnabled)
	{
		static const FButtonStyle Style = MakeButtonStyle();
		return SNew(SButton).ButtonStyle(&Style).IsEnabled(bEnabled).ToolTipText(FText::FromString(Hint))
			.ContentPadding(0).HAlign(HAlign_Fill).VAlign(VAlign_Fill)
			.OnClicked_Lambda([Click=MoveTemp(Click)]()
			{
				if (Click) Click();
				return FReply::Handled();
			})[Content];
	}

	TSharedRef<SScrollBox> List()
	{
		return SNew(SScrollBox).ScrollBarThickness(FVector2D(6,6))
			.ConsumeMouseWheel(EConsumeMouseWheel::Always);
	}

	void Append(TSharedRef<SScrollBox> Rows, const FString& Value, FLinearColor Color, float Size)
	{
		Rows->AddSlot().Padding(1,3)[Line(Value, Size, Color, false, true)];
	}

	FFOLDRetroCanvas::FFOLDRetroCanvas(FVector2D PanelSize)
		: Theme(UFOLDRetroTheme::Get()), Size(PanelSize), Surface(SNew(SConstraintCanvas))
	{
	}

	FFOLDRetroCanvas::FFOLDRetroCanvas(FName Name)
		: Theme(UFOLDRetroTheme::Get()), Size(640,480), Page(Name), Surface(SNew(SConstraintCanvas))
	{
		const auto* View = Theme ? Theme->Views.Find(Name) : nullptr;
		if (!View)
		{
			Fill(0,0,640,480,FLinearColor(.07f,.06f,.04f));
			Text(20,5,600,18,TEXT("Не загружена тема Retro"),11,Red);
			return;
		}
		Size = View->Size;
		bOverHUD = View->bOverHUD;
		for (const auto& Layer : View->Decor)
		{
			const auto& R = Layer.Rect;
			if (Page == TEXT("Menu") && Layer.Image == TEXT("Depot")) continue;
			if (Page == TEXT("Amount") && Layer.Image == TEXT("Ammo")) continue;
			// Leave an actual window through both opaque upper panels to the scene.
			if (Name == TEXT("SceneTalk") && R.Y < 9 && (Layer.Image == TEXT("Hull") || Layer.Image == TEXT("Well")))
			{
				Box(Layer.Image,R.X,R.Y,126-R.X,R.W,Layer.Edge.X,Layer.Edge.Y);
				Box(Layer.Image,514,R.Y,R.X+R.Z-514,R.W,Layer.Edge.X,Layer.Edge.Y);
				Box(Layer.Image,126,0,388,9,10,3);
				continue;
			}
			const auto Color = FLinearColor::FromSRGBColor(Layer.Tint);
			if (Layer.Image.IsNone()) Fill(R.X,R.Y,R.Z,R.W,Color);
			else Put(R.X,R.Y,R.Z,R.W,Picture(Theme->Texture(Layer.Image),false,Layer.Edge,Color));
		}
	}

	void FFOLDRetroCanvas::Put(float X, float Y, float W, float H, FWidget Widget)
	{
		Surface->AddSlot().Anchors(FAnchors(0,0)).Alignment(FVector2D::ZeroVector)
			.Offset(FMargin(X*2,Y*2,W*2,H*2))[Widget];
	}

	void FFOLDRetroCanvas::Fill(float X,float Y,float W,float H,FLinearColor Color)
	{
		Put(X,Y,W,H,SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(Color).Visibility(EVisibility::HitTestInvisible));
	}

	void FFOLDRetroCanvas::Box(FName Key,float X,float Y,float W,float H,float A,float B)
	{
		const auto ImageWidget = Picture(Theme ? Theme->Texture(Key) : nullptr,false,FVector2D(A,B));
		if (!Page.IsNone()) return Put(X,Y,W,H,ImageWidget);
		// A texture-backed Slate box uses the source texels for the corners. Fit the frame locally
		// without scaling labels, pointer targets or the CommonGame design surface again.
		const float Scale = Key == TEXT("Hull") ? 1.65f : Key == TEXT("CRT") ? 1.2f : 2.6f;
		Put(X,Y,W,H,SNew(SScaleBox).Stretch(EStretch::ScaleToFit).Visibility(EVisibility::HitTestInvisible)
			[SNew(SBox).WidthOverride(2*W*Scale).HeightOverride(2*H*Scale)[ImageWidget]]);
	}

	void FFOLDRetroCanvas::Art(FName Key,float X,float Y,float W,float H,bool bFit)
	{
		Put(X,Y,W,H,Image(Key,bFit));
	}

	void FFOLDRetroCanvas::Text(float X,float Y,float W,float H,const FString& Value,float SizePx,
		FLinearColor Color,bool bBold,EHorizontalAlignment Align)
	{
		Put(X,Y,W,H,SNew(SBox).HAlign(Align).VAlign(VAlign_Center).Visibility(EVisibility::HitTestInvisible)
			[Line(Value,SizePx,Color,bBold)]);
	}

	TSharedRef<SButton> FFOLDRetroCanvas::Button(float X,float Y,float W,float H,const FString& Value,
		FClick Click,bool bEnabled,const FString& Hint,float SizePx)
	{
		auto Control = Action(SNew(SBox).Padding(3,0).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[Line(Value,SizePx,Ivory,true)],MoveTemp(Click),Hint.IsEmpty()?Value:Hint,bEnabled);
		Put(X,Y,W,H,Control);
		return Control;
	}

	void FFOLDRetroCanvas::Key(float X,float Y,float W,float H,const FString& Value,FClick Click,
		bool bEnabled,const FString& Hint,float SizePx)
	{
		Box(TEXT("Keycap"),X,Y,W,H,9,7);
		Button(X,Y,W,H,Value,MoveTemp(Click),bEnabled,Hint,SizePx);
	}

	TSharedRef<SButton> FFOLDRetroCanvas::RedKey(float X,float Y,float W,const FString& Value,FClick Click,
		bool bEnabled,const FString& Hint)
	{
		auto Control = Action(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(40).HeightOverride(40)[Image(TEXT("HandButton"),false)]]
			+ SHorizontalBox::Slot().Padding(6,0).VAlign(VAlign_Center).HAlign(HAlign_Left)
				[Line(Value,10,Gold,true)],MoveTemp(Click),Hint.IsEmpty()?Value:Hint,bEnabled);
		Put(X,Y-2,W,24,Control);
		return Control;
	}

	void FFOLDRetroCanvas::Arrows(float X,float Y,const TSharedRef<SScrollBox>& Scroll,float Step)
	{
		Key(X,Y,21,21,TEXT("▲"),[Scroll,Step]{ Scroll->SetScrollOffset(FMath::Max(0.f,Scroll->GetScrollOffset()-2*Step)); });
		Key(X,Y+22,21,21,TEXT("▼"),[Scroll,Step]{ Scroll->SetScrollOffset(Scroll->GetScrollOffset()+2*Step); });
	}

	void FFOLDRetroCanvas::Number(float X,float Y,const FString& Value)
	{
		for (int32 I=0; I<Value.Len(); ++I)
			Text(X+I*15,Y,16,24,Value.Mid(I,1),16,Ivory,true,HAlign_Center);
	}

	void FFOLDRetroCanvas::Scanlines()
	{
		for (int32 Y=10; Y<214; Y+=3) Fill(126,Y,388,1,FLinearColor(0,.01f,0,.14f));
	}

	FWidget FFOLDRetroCanvas::Finish(const UObject* Owner) const
	{
		auto Frame = SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBorder")).Padding(0)
			.OnMouseButtonDown_Lambda([](const FGeometry&,const FPointerEvent&){ return FReply::Handled(); })
			.OnMouseButtonUp_Lambda([](const FGeometry&,const FPointerEvent&){ return FReply::Handled(); })
			[SNew(SBox).Clipping(EWidgetClipping::ClipToBounds).WidthOverride(Size.X*2).HeightOverride(Size.Y*2)[Surface]];
		if (!Owner) return Frame;
		// CommonGame already applies ScaleToFit. These are design units at 1920 x 1080.
		if (Page == TEXT("HUD")) return Frame;
		const bool bSkill = Page == TEXT("Skilldex");
		const auto Panel = SNew(SBox).Visibility(EVisibility::SelfHitTestInvisible)
			.Padding(FMargin(bSkill ? 1280.f - 2*Size.X : 0.f, 0, 0, bOverHUD ? 200.f : 0.f))
			[
				// Reserve the HUD area before centering. Slate applies asymmetric
				// padding in full when both are set on the same centered slot.
				SNew(SBox).Visibility(EVisibility::SelfHitTestInvisible)
				.HAlign(HAlign_Center).VAlign(bSkill ? VAlign_Bottom : VAlign_Center)[Frame]
			];
		if (Page != TEXT("Menu")) return Panel;
		return SNew(SOverlay).Clipping(EWidgetClipping::ClipToBounds)
			+ SOverlay::Slot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFill)
				.Visibility(EVisibility::HitTestInvisible)[Image(TEXT("Depot"),false)]]
			+ SOverlay::Slot()[Panel];
	}
}
