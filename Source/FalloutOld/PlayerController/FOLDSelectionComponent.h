#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FOLDSelectionComponent.generated.h"

class UFOLDHeroComponent;

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDSelectionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Party")
	bool SelectMember(AActor* Actor);

	UFUNCTION(BlueprintPure, Category="Party")
	AActor* GetSelected() const;

	DECLARE_MULTICAST_DELEGATE(FSelectionChanged);
	FSelectionChanged OnSelectionChanged;
	UFOLDHeroComponent* ResolveHero();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void ClearSelection();
	TWeakObjectPtr<UFOLDHeroComponent> Selected;
	FDelegateHandle NoticeHandle;
};
