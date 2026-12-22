#include "UI/HUDBase.h"

#include "GameFramework/PlayerController.h"
#include "PlayerController/FOLDNavigationPreview.h"

void AHUDBase::DrawHUD()
{
	if (PlayerOwner)
	{
		if (const auto* Preview = PlayerOwner->FindComponentByClass<UFOLDNavigationPreview>())
		{
			int32 Width = 0;
			int32 Height = 0;
			PlayerOwner->GetViewportSize(Width, Height);
			Preview->Draw(*this, static_cast<float>(Width), static_cast<float>(Height));
		}
	}
	Super::DrawHUD();
}
