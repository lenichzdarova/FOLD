#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FOLDSelectionComponent.generated.h"

class UFOLDHeroComponent;
class AFOLDCharacter;

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDSelectionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Party")
	bool SelectMember(AActor* Actor);
	bool CanChangeOrder() const;
	bool SelectFromPartyScreen(AActor* Actor);
	bool FocusMember(FGuid ID);

	UFUNCTION(BlueprintPure, Category="Party")
	AActor* GetSelected() const;

	DECLARE_MULTICAST_DELEGATE(FSelectionChanged);
	FSelectionChanged OnSelectionChanged;
	UFOLDHeroComponent* ResolveHero();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool Choose(AActor* Actor, bool bPartyScreen);
	bool Assign(AFOLDCharacter* Actor);
	void ClearSelection(bool bKeepMove = false);
	TWeakObjectPtr<UFOLDHeroComponent> Selected;
	FDelegateHandle NoticeHandle;
};
