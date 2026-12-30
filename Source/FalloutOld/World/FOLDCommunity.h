#pragma once

#include "Entities/FOLDEntity.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "FOLDCommunity.generated.h"

class ACharacter;
class AFOLDCharacter;

USTRUCT()
struct FALLOUTOLD_API FFOLDShift
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Schedule")
	int32 StartHour = 0;

	UPROPERTY(EditAnywhere, Category="Schedule")
	int32 EndHour = 24;

	UPROPERTY(EditAnywhere, Category="Schedule")
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category="Schedule")
	bool bTrading = true;

	bool Covers(int32 Hour) const
	{
		if (StartHour < 0 || StartHour >= 24 || EndHour < 0 || EndHour > 24 || Hour < 0 || Hour >= 24) return false;
		return StartHour <= EndHour ? Hour >= StartHour && Hour < EndHour : Hour >= StartHour || Hour < EndHour;
	}
};

UCLASS(meta=(DisplayName="Community behaviour"))
class FALLOUTOLD_API UFOLDCommunityFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Community")
	bool bMerchant = false;

	UPROPERTY(EditDefaultsOnly, Category="Community")
	bool bRecruitable = false;

	UPROPERTY(EditDefaultsOnly, Category="Community")
	bool bGuard = false;

	UPROPERTY(EditDefaultsOnly, Category="Community")
	float SightRadius = 900.f;

	UPROPERTY(EditDefaultsOnly, Category="Community")
	float FollowRange = 220.f;

	UPROPERTY(EditDefaultsOnly, Category="Community")
	int32 HostileBelow = -50;

	UPROPERTY(EditDefaultsOnly, Category="Community")
	FGameplayTag DeathFact;

	UPROPERTY(EditDefaultsOnly, Category="Community")
	FGameplayTag ReportedTheftFact;

	UPROPERTY(EditDefaultsOnly, Category="Community")
	FText HostileNotice;

	UPROPERTY(EditDefaultsOnly, Category="Community")
	TArray<FFOLDShift> Schedule;

	const FFOLDShift* Shift(int64 Minutes) const;
	bool GetFollowGoal(const ACharacter& Leader, const FVector& FollowerFeet, FVector& OutGoal) const;
	static const UFOLDCommunityFragment* Find(const AFOLDCharacter& Actor);
};

UCLASS()
class FALLOUTOLD_API UFOLDCommunity : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	void Register(AFOLDCharacter& Actor);
	void RecordDeath(const AFOLDCharacter& Actor);
	void ReportTheft(AFOLDCharacter& Offender, FGameplayTag OwnerFaction);
	bool CanTrade(const AFOLDCharacter& Customer, const AFOLDCharacter& Merchant) const;
	bool IsCompanion(const AFOLDCharacter& Actor) const;

private:
	void Pulse();
	bool CanSee(const AFOLDCharacter& Witness, const AFOLDCharacter& Other, float Radius) const;
	TMap<TWeakObjectPtr<AFOLDCharacter>, FVector> Homes;
	FTimerHandle Clock;
};
