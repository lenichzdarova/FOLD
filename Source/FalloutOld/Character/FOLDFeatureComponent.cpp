#include "Character/FOLDFeatureComponent.h"
#include "GameFramework/Actor.h"

#include "Components/GameFrameworkComponentManager.h"
#include "Core/FOLDGameplayTags.h"

void UFOLDFeatureComponent::OnRegister()
{
	Super::OnRegister();
	if (GetOwner()) RegisterInitStateFeature();
}

void UFOLDFeatureComponent::BeginPlay()
{
	Super::BeginPlay();
	BindOnActorInitStateChanged(NAME_None, FGameplayTag(), false);
	CheckDefaultInitialization();
}

void UFOLDFeatureComponent::CheckDefaultInitialization()
{
	if (bChecking || !GetOwner()) return;
	TGuardValue<bool> Guard(bChecking, true);
	if (!GetInitState().IsValid()) TryToChangeInitState(FOLDTags::Spawned);
	ContinueInitStateChain(FOLDTags::InitChain());
}

void UFOLDFeatureComponent::OnActorInitStateChanged(const FActorInitStateChangedParams& Params)
{
	if (Params.FeatureName != GetFeatureName()) CheckDefaultInitialization();
}

void UFOLDFeatureComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	UnregisterInitStateFeature();
	Super::EndPlay(Reason);
}
