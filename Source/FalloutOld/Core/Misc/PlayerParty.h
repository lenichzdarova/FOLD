#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "PlayerParty.generated.h"

// Ordered and independent of world actors. The player occupies the first slot.
UCLASS(BlueprintType)
class FALLOUTOLD_API UPlayerParty : public UObject
{
	GENERATED_BODY()

public:
	void BindPlayer(FGuid ID);

	UFUNCTION(BlueprintCallable, Category="Party")
	void AddMember(FGuid ID);

	UFUNCTION(BlueprintCallable, Category="Party")
	void RemoveMember(FGuid ID);

	UFUNCTION(BlueprintPure, Category="Party")
	bool ContainsMember(FGuid ID) const { return Members.Contains(ID); }

	UFUNCTION(BlueprintPure, Category="Party")
	TArray<FGuid> GetMembers() const { return Members; }

	DECLARE_MULTICAST_DELEGATE(FChanged);
	FChanged Changed;

private:
	UPROPERTY()
	FGuid PlayerID;

	UPROPERTY()
	TArray<FGuid> Members;
};
