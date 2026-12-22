#include "Core/FOLDGameInstance.h"
#include "Components/GameFrameworkComponentManager.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/Misc/FOLDParty.h"

void UFOLDGameInstance::Init()
{
	Super::Init();
	if (auto* Manager = GetSubsystem<UGameFrameworkComponentManager>())
	{
		FGameplayTag Previous;
		for (const FGameplayTag& State : FOLDTags::InitChain())
		{
			Manager->RegisterInitState(State, false, Previous);
			Previous = State;
		}
	}
	PlayerParty = NewObject<UFOLDParty>(this);
}
