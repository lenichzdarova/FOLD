#pragma once

#include "Entities/FOLDEntity.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "Engine/DeveloperSettings.h"
#include "FOLDCommunity.generated.h"

class UFOLDParty;
struct FFOLDSubgroup;
enum class EFOLDFormation : uint8;

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="FOLD Party"))
class FALLOUTOLD_API UFOLDMarchSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Slots in multiples of the spacing. X runs forward and Y to the right.
	UPROPERTY(Config, EditAnywhere, Category="Formation")
	TArray<FVector2D> Wedge = { {-1,-1},{-1,1},{-2,-2},{-2,2},{-2,0} };

	UPROPERTY(Config, EditAnywhere, Category="Formation")
	TArray<FVector2D> Line = { {0,-1},{0,1},{0,-2},{0,2},{0,-3} };

	UPROPERTY(Config, EditAnywhere, Category="Formation")
	TArray<FVector2D> Spread = { {-1,-2},{-1,2},{-3,-3},{-3,3},{-3,0} };

	UPROPERTY(Config, EditAnywhere, Category="Formation", meta=(ClampMin="1"))
	float Spacing = 135.f;

	UPROPERTY(Config, EditAnywhere, Category="Formation", meta=(ClampMin="1"))
	float ColumnSpacing = 112.f;

	UPROPERTY(Config, EditAnywhere, Category="Formation", meta=(ClampMin="0.15"))
	float Interval = .35f;

	UPROPERTY(Config, EditAnywhere, Category="Formation", meta=(ClampMin="1"))
	float StopRadius = 42.f;

	FVector Offset(EFOLDFormation Form, int32 Index, const FVector& Forward, float Clearance) const;
	bool NeedsMove(const FVector& Feet, const FVector& Target) const;
};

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

	bool IsStranded(const AFOLDCharacter& Actor) const;
	void PassageChanged();
	void RegisterArrival(FGuid ID, FVector Feet) { Arrivals.Add(ID, Feet); }
#if WITH_DEV_AUTOMATION_TESTS
	int32 SlotChecks = 0;
	int32 MarchCommands = 0;
	bool Adapted(FGuid Leader) const { const auto* A = Anchors.Find(Leader); return A && A->bColumn; }
#endif

private:
	struct FRoute
	{
		TWeakObjectPtr<AFOLDCharacter> Actor;
		FGuid Request;
		FGuid Leader;
		FVector Destination = FVector::ZeroVector;
		int32 Failures = 0;
		FVector Sample = FVector::ZeroVector;
		int32 IdleSamples = 0;
		bool bCheckPath = false;
		bool bHasGoal = false;
		bool bDetour = false;
		bool bStranded = false;
		void Stop();
	};

	struct FAnchor
	{
		TArray<FGuid> Members;
		EFOLDFormation Formation{};
		FVector Origin = FVector::ZeroVector;
		TArray<FVector, TInlineAllocator<12>> Approach;
		FVector Heading = FVector::ForwardVector;
		bool bDirty = true;
		bool bColumn = false;
	};

	TMap<FGuid, FVector> Arrivals;
	TMap<FGuid,FRoute> Routes;
	TMap<FGuid,FAnchor> Anchors;
	TWeakObjectPtr<UFOLDParty> BoundParty;
	FTimerHandle MarchTimer;
	void March();
	void OrderChanged();
	void Follow(const FFOLDSubgroup& Group, AFOLDCharacter& Leader, TArray<FVector>& Taken);
	void Pulse();
	bool CanSee(const AFOLDCharacter& Witness, const AFOLDCharacter& Other, float Radius) const;
	TMap<TWeakObjectPtr<AFOLDCharacter>, FVector> Homes;
	FTimerHandle Clock;
};
