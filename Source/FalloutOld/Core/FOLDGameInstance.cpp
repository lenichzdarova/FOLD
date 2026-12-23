#include "Core/FOLDGameInstance.h"
#include "Components/GameFrameworkComponentManager.h"
#include "Core/FOLDGameplayTags.h"

UFOLDGameInstance::UFOLDGameInstance(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
}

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
}
