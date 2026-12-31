#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Contracts/FOLDPartyOrder.h"
#include "FOLDParty.generated.h"

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDParty : public UObject
{
	GENERATED_BODY()

public:
	void BindPlayer(FGuid ID);
	FGuid GetPlayerID() const { return PlayerID; }
	bool CanChangeCompanion(FGuid ID, bool bRecruit, int32 Limit) const;

	UFUNCTION(BlueprintCallable, Category="Party")
	void AddMember(FGuid ID);

	UFUNCTION(BlueprintCallable, Category="Party")
	void RemoveMember(FGuid ID);

	UFUNCTION(BlueprintPure, Category="Party")
	bool ContainsMember(FGuid ID) const { return Members.Contains(ID); }

	bool CanHandOver(FGuid From, FGuid To) const
	{
		return From != To && ContainsMember(From) && ContainsMember(To) && Available(From) && Available(To);
	}

	UFUNCTION(BlueprintPure, Category="Party")
	TArray<FGuid> GetMembers() const { return Members; }

	const FFOLDPartyOrder& GetOrder() const { return Order; }
	uint64 GetRevision() const { return Revision; }
	bool RestoreOrder(const FFOLDPartyOrder& Saved, TSet<FGuid> Blocked);
	bool Select(FGuid ID);
	bool Detach(FGuid ID);
	bool Insert(FGuid ID, FGuid Target, bool bAfter);
	bool ToggleLinks();
	bool SetFormation(EFOLDFormation Formation);
	void UpdateUnavailable(TSet<FGuid> Blocked);

	DECLARE_MULTICAST_DELEGATE(FChanged);
	FChanged Changed;

private:
	void Publish(FFOLDPartyOrder Next, bool bForce = false);
	bool Available(FGuid ID) const { return ID.IsValid() && !Unavailable.Contains(ID); }

	UPROPERTY()
	FGuid PlayerID;

	// Campaign identity order. The player always occupies the first slot.
	UPROPERTY()
	TArray<FGuid> Members;

	UPROPERTY()
	FFOLDPartyOrder Order;

	TSet<FGuid> Unavailable;
	uint64 Revision = 0;
};
