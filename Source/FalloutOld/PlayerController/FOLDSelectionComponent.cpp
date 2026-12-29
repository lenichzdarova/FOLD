#include "PlayerController/FOLDSelectionComponent.h"

#include "Character/FOLDHeroComponent.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "GameFramework/PlayerController.h"
#include "Core/Misc/FOLDStatics.h"

namespace
{
	bool IsPartyMember(AActor* Actor)
	{
		const auto* Identity = IsValid(Actor) ? Actor->FindComponentByClass<UFOLDIdentityComponent>() : nullptr;
		auto* Party = Identity ? UFOLDStatics::GetPlayerParty(Actor) : nullptr;
		return Party && Party->ContainsMember(Identity->GetID());
	}
}

AActor* UFOLDSelectionComponent::GetSelected() const
{
	return Selected.IsValid() ? Selected->GetOwner() : nullptr;
}

bool UFOLDSelectionComponent::SelectMember(AActor* Actor)
{
	auto* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !IsPartyMember(Actor) || Actor->GetWorld() != GetWorld()) return false;
	auto* Hero = Actor->FindComponentByClass<UFOLDHeroComponent>();
	if (!Hero) return false;
	if (Hero == Selected.Get()) return true;
	ClearSelection();
	Selected = Hero;
	Hero->Assign(PC);
	if (auto* Presenter = PC->FindComponentByClass<UFOLDInteractionPresenter>())
	{
		NoticeHandle = Hero->OnNotice.AddUObject(Presenter, &UFOLDInteractionPresenter::ShowNotice);
	}
	OnSelectionChanged.Broadcast();
	return true;
}

UFOLDHeroComponent* UFOLDSelectionComponent::ResolveHero()
{
	if (!IsPartyMember(GetSelected()))
	{
		ClearSelection();
		if (!SelectMember(UFOLDStatics::GetPlayerCharacter(GetWorld()))) OnSelectionChanged.Broadcast();
	}
	return Selected.Get();
}

void UFOLDSelectionComponent::ClearSelection()
{
	if (auto* Hero = Selected.Get())
	{
		Hero->OnNotice.Remove(NoticeHandle);
		Hero->Assign(nullptr);
	}
	Selected.Reset();
}

void UFOLDSelectionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearSelection();
	Super::EndPlay(Reason);
}
