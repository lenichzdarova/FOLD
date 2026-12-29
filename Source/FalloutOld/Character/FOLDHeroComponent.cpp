#include "Character/FOLDHeroComponent.h"
#include "GameFramework/Actor.h"

#include "Actions/FOLDActionComponent.h"
#include "GameFramework/PlayerController.h"

void UFOLDHeroComponent::Assign(APlayerController* Player)
{
	if (LocalPlayer.IsValid() && Player != LocalPlayer.Get()) Cancel();
	LocalPlayer = Player;
}

FGuid UFOLDHeroComponent::Submit(const FFOLDActionRequest& Request, bool bQueue)
{
	if (!LocalPlayer.IsValid()) return {};
	if (auto* Actions = GetOwner()->FindComponentByClass<UFOLDActionComponent>())
	{
		return bQueue ? Actions->Enqueue(Request) : Actions->Submit(Request);
	}
	return {};
}

void UFOLDHeroComponent::Cancel()
{
	if (LocalPlayer.IsValid())
	{
		if (auto* Actions = GetOwner()->FindComponentByClass<UFOLDActionComponent>()) Actions->CancelActive();
	}
}
