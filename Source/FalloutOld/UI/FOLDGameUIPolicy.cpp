#include "UI/FOLDGameUIPolicy.h"

#include "UI/FOLDPrimaryGameLayout.h"
#include "UI/FOLDRetroTheme.h"

void UFOLDUIManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Theme = UFOLDRetroTheme::Get();
	Super::Initialize(Collection);
}

UFOLDGameUIPolicy::UFOLDGameUIPolicy()
{
	LayoutClass = UFOLDPrimaryGameLayout::StaticClass();
}
