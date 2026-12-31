#include "Character/FOLDHeroComponent.h"
#include "GameFramework/Actor.h"

#include "Actions/FOLDActionComponent.h"
#include "GameFramework/PlayerController.h"

void UFOLDHeroComponent::Assign(APlayerController* Player, bool bKeepMove)
{
	const bool bRelease = LocalPlayer.IsValid() && Player != LocalPlayer.Get();
	LocalPlayer = Player;
	if (bRelease)
	{
		if (auto* Actions = GetOwner()->FindComponentByClass<UFOLDActionComponent>())
			Actions->ReleaseControl(bKeepMove);
	}
}

FGuid UFOLDHeroComponent::Submit(const FFOLDActionRequest& Request, bool bQueue)
{
	if (!LocalPlayer.IsValid()) return {};
	if (auto* Actions = GetOwner()->FindComponentByClass<UFOLDActionComponent>())
	{
		auto Order = Request;
		Order.bPlayerOrder = true;
		return bQueue ? Actions->Enqueue(Order) : Actions->Submit(Order);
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
