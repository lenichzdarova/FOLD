#include "Character/FOLDHeroComponent.h"
#include "GameFramework/Actor.h"

#include "Actions/FOLDActionComponent.h"
#include "GameFramework/PlayerController.h"

void UFOLDHeroComponent::Assign(APlayerController* Player)
{
	if (LocalPlayer.IsValid() && Player != LocalPlayer.Get()) Cancel();
	LocalPlayer = Player;
}

void UFOLDHeroComponent::Submit(const FFOLDActionRequest& Request, bool bQueue)
{
	if (!LocalPlayer.IsValid()) return;
	if (auto* Actions = GetOwner()->FindComponentByClass<UFOLDActionComponent>())
	{
		if (bQueue) Actions->Enqueue(Request);
		else Actions->Submit(Request);
	}
}

void UFOLDHeroComponent::Cancel()
{
	if (LocalPlayer.IsValid())
	{
		if (auto* Actions = GetOwner()->FindComponentByClass<UFOLDActionComponent>()) Actions->CancelActive();
	}
}
