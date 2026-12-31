#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FOLDHeroComponent.generated.h"

class APlayerController;
struct FFOLDActionRequest;

// Local command source. AI possession of the pawn is independent of party selection.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDHeroComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void Assign(APlayerController* Player, bool bKeepMove = false);
	FGuid Submit(const FFOLDActionRequest& Request, bool bQueue = false);
	void Cancel();
	bool HasControl() const { return LocalPlayer.IsValid(); }
	DECLARE_MULTICAST_DELEGATE_OneParam(FNotice, const FText&);
	FNotice OnNotice;

private:
	TWeakObjectPtr<APlayerController> LocalPlayer;
};
