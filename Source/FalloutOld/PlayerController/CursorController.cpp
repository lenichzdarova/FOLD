#include "PlayerController/CursorController.h"
#include "GameFramework/PlayerController.h"
#include "Core/FOLDGameplayTags.h"

UCursorController::UCursorController()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UCursorController::Init(TSubclassOf<UWidgetCursor> WidgetClass, TMap<FGameplayTag, UTexture2D*> InTextureMap)
{
	auto* PC = Cast<APlayerController>(GetOwner());
	if (!PC) return;
	PC->bShowMouseCursor = true;
	if (!WidgetClass) return;
	Widget = CreateWidget<UWidgetCursor>(PC, WidgetClass);
	if (!Widget) return;
	TextureMap = MoveTemp(InTextureMap);
	PC->SetMouseCursorWidget(EMouseCursor::Default, Widget);
	SetCursorContextGameplayTag(FGameplayTag());
}

void UCursorController::SetCursorContextGameplayTag(FGameplayTag ContextTag)
{
	if (!Widget) return;

	if (!TextureMap.FindRef(ContextTag)) ContextTag = FOLDTags::DefaultCursor;
	if (ContextTag == LastContextTag) return;
	LastContextTag = ContextTag;
	if (auto* Texture = TextureMap.FindRef(ContextTag)) Widget->SetCursorAppearance(Texture);
}
