#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mechanics/Interaction/FOLDInteraction.h"
#include "InteractableActorComponent.generated.h"

UCLASS(Blueprintable, ClassGroup=(FOLD), meta=(BlueprintSpawnableComponent))
class FALLOUTOLD_API UInteractableActorComponent : public UActorComponent, public IFOLDInteractionTarget
{
	GENERATED_BODY()

public:
	UInteractableActorComponent() { bAutoActivate = true; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	TArray<FFOLDInteractionOption> Options;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	FGameplayTag InteractionContextTag;

	virtual TArray<FFOLDInteractionOption> GatherInteractionOptions_Implementation(
		const FFOLDInteractionQuery& Query) const override;
};
