#pragma once

#include "CoreMinimal.h"
#include "Rules/FOLDAttributes.h"
#include "Character/FOLDAdvancement.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "FOLDRules.generated.h"

class AActor;
class UFOLDCharacterDefinition;
class UFOLDRuleInputSource;
class UFOLDItemDefinition;
class UFOLDStoryDefinition;

UENUM(BlueprintType)
enum class EFOLDValue : uint8
{
	Intelligence, Strength, Perception, Endurance, Charisma, Agility, Luck, Level, Health,
	Skill, Perk, Trait, Item, Equipped, Reputation, Companion, QuestStarted, QuestStage,
	QuestCompleted, Fact, Memory, Local, Rewarded, Hour, InParty, Parameter, Custom, PerkRank, Karma
};

UENUM(BlueprintType)
enum class EFOLDCompare : uint8 { AtLeast, AtMost, Equal, NotEqual, Greater, Less };

UENUM(BlueprintType)
enum class EFOLDMatch : uint8 { All, Any };

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDRuleActor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character")
	bool bPresent = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character")
	FFOLDAttributes Attributes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character")
	int32 Level = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character")
	int32 Health = 30;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character")
	TMap<FGameplayTag, int32> Skills;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character")
	FGameplayTagContainer Perks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character")
	TMap<FGameplayTag, int32> PerkRanks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character")
	FGameplayTagContainer Traits;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character")
	TMap<TObjectPtr<UFOLDItemDefinition>, int64> Items;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character")
	TSet<TObjectPtr<UFOLDItemDefinition>> Equipped;
};

// Value-only inputs. Neither evaluation nor simulation accesses an actor or a live world.
USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDRuleContext
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Participants")
	FFOLDRuleActor Hero;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Participants")
	FFOLDRuleActor NPC;

	// Standalone preview profiles have all domains by default. Live scopes mark missing data.
	UPROPERTY(BlueprintReadOnly, Category="Inputs")
	bool bHasWorld = true;

	UPROPERTY(BlueprintReadOnly, Category="Inputs")
	bool bHasJournal = true;

	UPROPERTY(BlueprintReadOnly, Category="Inputs")
	bool bHasParty = true;

	UPROPERTY(BlueprintReadOnly, Category="Inputs")
	bool bHasMemory = true;

	UPROPERTY(BlueprintReadOnly, Category="Inputs")
	bool bHasConversation = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Participants")
	TSet<TObjectPtr<UFOLDCharacterDefinition>> Companions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Participants")
	bool bNPCInParty = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	int64 Minutes = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	FGameplayTagContainer Facts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	TMap<FGameplayTag, int32> Reputation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	int32 Karma = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	TMap<TObjectPtr<UFOLDStoryDefinition>, FName> Quests;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	FGameplayTagContainer Rewards;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	FGameplayTagContainer Memory;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	FGameplayTagContainer Local;

	// Selected replies for the active dialogue and NPC. Available to custom queries.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Conversation")
	TSet<FGuid> ChosenReplies;

	// Additional values supplied by the caller. Missing and zero have different meanings.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inputs")
	TMap<FGameplayTag, int64> Parameters;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign", meta=(ClampMin=0))
	int32 Experience = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	FFOLDAdvancement Advancement;

	// Negative means use the preview profile's endurance.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	int32 BaseEndurance = -1;

	bool Collect(const TArray<TObjectPtr<UFOLDRuleInputSource>>& Sources, AActor* Player, AActor* Target);
};

// Implementations must be deterministic and side-effect free. The same query runs in the editor.
UCLASS(Abstract, BlueprintType, Blueprintable)
class FALLOUTOLD_API UFOLDRuleQuery : public UDataAsset
{
	GENERATED_BODY()

public:
	// False means unavailable, including for negated predicates. For a boolean result return 0 or 1 in Value.
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category="Rules")
	bool TryRead(const FFOLDRuleContext& Inputs, FGameplayTag Key, int64& Value) const;
	virtual bool TryRead_Implementation(const FFOLDRuleContext& Inputs, FGameplayTag Key, int64& Value) const;
};

// World access stays at the boundary. Preview profiles supply the same parameters directly.
UCLASS(Abstract, BlueprintType, Blueprintable)
class FALLOUTOLD_API UFOLDRuleInputSource : public UDataAsset
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category="Rules")
	TMap<FGameplayTag, int64> Gather(AActor* Hero, AActor* NPC) const;
	virtual TMap<FGameplayTag, int64> Gather_Implementation(AActor* Hero, AActor* NPC) const;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDValueSource
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Check")
	EFOLDValue Source = EFOLDValue::Intelligence;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Check")
	bool bUseNPC = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Check", meta=(EditCondition="Source == EFOLDValue::Skill || Source == EFOLDValue::Perk || Source == EFOLDValue::PerkRank || Source == EFOLDValue::Trait || Source == EFOLDValue::Reputation || Source == EFOLDValue::Fact || Source == EFOLDValue::Memory || Source == EFOLDValue::Local || Source == EFOLDValue::Rewarded || Source == EFOLDValue::Parameter || Source == EFOLDValue::Custom", EditConditionHides))
	FGameplayTag Tag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Check", meta=(EditCondition="Source == EFOLDValue::Item || Source == EFOLDValue::Equipped", EditConditionHides))
	TObjectPtr<UFOLDItemDefinition> Item;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Check", meta=(EditCondition="Source == EFOLDValue::Companion", EditConditionHides))
	TObjectPtr<UFOLDCharacterDefinition> Companion;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Check", meta=(EditCondition="Source == EFOLDValue::QuestStarted || Source == EFOLDValue::QuestStage || Source == EFOLDValue::QuestCompleted", EditConditionHides))
	TObjectPtr<UFOLDStoryDefinition> Quest;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Check", meta=(EditCondition="Source == EFOLDValue::QuestStage", EditConditionHides))
	FName Stage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Check", meta=(EditCondition="Source == EFOLDValue::Custom", EditConditionHides))
	TObjectPtr<UFOLDRuleQuery> Query;

	bool IsConfigured() const;
	TOptional<int64> Read(const FFOLDRuleContext& Context) const;
	FString DescribeSource() const;
};

enum class EFOLDVerdict : uint8 { Pass, Fail, Unresolved };

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDPredicate : public FFOLDValueSource
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Check")
	EFOLDCompare Comparison = EFOLDCompare::AtLeast;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Check")
	int32 Threshold = 1;

	EFOLDVerdict Test(const FFOLDRuleContext& Context, TArray<FString>* Trace = nullptr) const;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDRuleGroup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Group")
	EFOLDMatch Match = EFOLDMatch::All;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Group")
	bool bNegate = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Group", meta=(TitleProperty="Source"))
	TArray<FFOLDPredicate> Checks;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rules")
	EFOLDMatch Match = EFOLDMatch::All;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rules", meta=(TitleProperty="Match"))
	TArray<FFOLDRuleGroup> Groups;

	bool IsConfigured() const;
	EFOLDVerdict Evaluate(const FFOLDRuleContext& Context, TArray<FString>* Trace = nullptr) const;
	bool Meets(const FFOLDRuleContext& Context, TArray<FString>* Trace = nullptr) const
	{
		return Evaluate(Context, Trace) == EFOLDVerdict::Pass;
	}
};
