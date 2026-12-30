#pragma once

#include "CoreMinimal.h"
#include "UI/FOLDRetroTheme.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"

class SConstraintCanvas;
class AFOLDCharacter;
class UUserWidget;

namespace FOLDRetro
{
	inline const FLinearColor Green = FLinearColor::FromSRGBColor(FColor(101,244,68));
	inline const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(248,199,87));
	inline const FLinearColor Ivory = FLinearColor::FromSRGBColor(FColor(246,232,190));
	inline const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(255,126,87));
	using FClick = TFunction<void()>;
	using FWidget = TSharedRef<SWidget>;

	AFOLDCharacter* Selected(const UUserWidget& Owner);
	FString Label(FName Key);
	template<typename T> FString Title(T Value)
	{
		return Label(StaticEnum<T>()->GetNameByValue(int64(Value)));
	}

	FWidget Picture(UTexture2D* Texture, bool bFit = true, FVector2D Edge = FVector2D::ZeroVector,
		FLinearColor Tint = FLinearColor::White);
	FWidget Image(FName Key, bool bFit = true);
	FWidget Line(const FString& Value, float Size=11, FLinearColor Color=Green, bool bBold=false, bool bWrap=false);
	TSharedRef<SButton> Action(FWidget Content, FClick Click, const FString& Hint={}, bool bEnabled=true);
	TSharedRef<SScrollBox> List();
	void Append(TSharedRef<SScrollBox> Rows, const FString& Value, FLinearColor Color=Green, float Size=11);

	// All caller coordinates are logical pixels. Slate applies the single outer transform.
	struct FFOLDRetroCanvas
	{
		explicit FFOLDRetroCanvas(FName Name);
		explicit FFOLDRetroCanvas(FVector2D PanelSize);
		void Put(float X, float Y, float W, float H, FWidget Widget);
		void Fill(float X, float Y, float W, float H, FLinearColor Color);
		void Art(FName Key, float X, float Y, float W, float H, bool bFit=true);
		void Box(FName Key, float X, float Y, float W, float H, float A=9, float B=9);
		void Text(float X, float Y, float W, float H, const FString& Value, float Size=11,
			FLinearColor Color=Green, bool bBold=false, EHorizontalAlignment Align=HAlign_Left);
		TSharedRef<SButton> Button(float X, float Y, float W, float H, const FString& Value, FClick Click,
			bool bEnabled=true, const FString& Hint={}, float Size=10);
		void Key(float X, float Y, float W, float H, const FString& Value, FClick Click, bool bEnabled=true,
			const FString& Hint={}, float Size=10);
		TSharedRef<SButton> RedKey(float X, float Y, float W, const FString& Value, FClick Click, bool bEnabled=true,
			const FString& Hint={});
		void Arrows(float X, float Y, const TSharedRef<SScrollBox>& Scroll, float Step=48);
		void Number(float X, float Y, const FString& Value);
		void Scanlines();
		FWidget Finish(const UObject* Owner=nullptr) const;

		UFOLDRetroTheme* Theme;
		FVector2D Size;
		FName Page;
		bool bOverHUD = false;
		TSharedRef<SConstraintCanvas> Surface;
	};
}
