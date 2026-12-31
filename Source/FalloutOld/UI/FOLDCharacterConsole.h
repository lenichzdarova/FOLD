#pragma once

#include "Blueprint/UserWidget.h"
#include "UI/FOLDMenuScreen.h"
#include "Items/FOLDEconomy.h"
#include "Rules/FOLDAttributes.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Contracts/FOLDActionResult.h"
#include "Contracts/FOLDPlayMode.h"
#include "FOLDCharacterConsole.generated.h"

struct FFOLDActionRequest;
class UFOLDSelectionComponent;
class UFOLDInventory;
class UFOLDCharacterDefinition;
class UAbilitySystemComponent;

class SFOLDGenesis;
class SBox;
class SScrollBox;
class SButton;
class UFOLDInteractionPresenter;
class UFOLDInventoryTile;
class AFOLDCharacter;
class UFOLDItemDefinition;
namespace FOLDRetro { struct FFOLDRetroCanvas; }

enum class EFOLDConsolePage : uint8
{
	Inventory, UseOn, Loot, Barter, Sheet, Creation, Perks, Select, Target, Skilldex,
	Status, Journal, CombatLog, Rest, Archive, World, Town, Automap, Options, Preferences,
	Amount, Timer, Party, Quick, Name, Age, Gender, Tactics, Save, Load, Transfer
};

UCLASS()
class FALLOUTOLD_API UFOLDCharacterConsole : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void Refresh();
	void Open(EFOLDConsolePage Page);
	void RecordNotice(const FText& Message);
	void Cycle();
	void Command(EFOLDCombatAction Kind);
	void RenderHistory();
	void BindSubject();
	void UnbindSubject();
	void ScheduleRefresh();
	UFUNCTION()
	void TurnChanged(AFOLDCharacter* Active);
	UFUNCTION()
	void ModeChanged(EFOLDPlayMode Before, EFOLDPlayMode After);
	UFUNCTION()
	void ActionFinished(FGuid ID, EFOLDActionResult Result);
	FGuid Pending;
	FTimerHandle RefreshTimer;
	TWeakObjectPtr<UFOLDSelectionComponent> Selection;
	TWeakObjectPtr<UFOLDInventory> Inventory;
	TWeakObjectPtr<UAbilitySystemComponent> Attributes;
	TWeakObjectPtr<UFOLDInteractionPresenter> Presenter;
	TWeakObjectPtr<UObject> Source;
	TWeakObjectPtr<AFOLDCharacter> Subject;
	EFOLDCombatAction Mode = EFOLDCombatAction::Default;
	TArray<FString> Recent;
	TSharedPtr<SScrollBox> History;
	TSharedPtr<SBox> Identity, Item, ModeLabel, PointsLabel, TurnLamp;
	TSharedPtr<SButton> EndTurn, Combat, Hand, Activate, Reload;
	TArray<TSharedPtr<SBox>> Lamps, Ammo, Digits;
	TMap<const SBox*, FString> Values;
};

UCLASS()
class FALLOUTOLD_API UFOLDCharacterScreen : public UFOLDMenuScreen
{
	GENERATED_BODY()

public:
	static void Open(APlayerController* Controller, EFOLDConsolePage Page,
		EFOLDCombatAction Mode = EFOLDCombatAction::Default);
	static void PickUp(APlayerController* Controller, AFOLDCharacter* Actor, FFOLDActionRequest Order);
	static void OpenTransfer(APlayerController* Controller, const FFOLDActionRequest& Order);
	static void OpenDraft(APlayerController* Controller, UFOLDCharacterDefinition& Type);
	static bool OpenExchange(APlayerController& Controller, AFOLDCharacter& Actor, AActor& Target, bool bTrade);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	friend class FFOLDScreenStateTest;
	friend class SFOLDGenesis;
	using EPage = EFOLDConsolePage;
	using FCanvasView = FOLDRetro::FFOLDRetroCanvas;
	void Navigate(EPage Next);
	void Back();
	void Refresh();
	void Observe();
	void ScheduleObservation();
	UFUNCTION()
	void ModeChanged(EFOLDPlayMode Before, EFOLDPlayMode After);
	void Display(FCanvasView& Canvas);
	TSharedRef<SScrollBox> PageList(FName Column = NAME_None);
	void RememberScroll();
	struct FListPosition
	{
		TWeakPtr<SScrollBox> Visible;
		float Offset = 0.f;
	};
	TMap<TPair<EPage, FName>, FListPosition> Positions;
	void Dispatch(FFOLDActionRequest Request, bool bClose);
	void Submit(FFOLDCombatChoice Choice, AFOLDCharacter* Target=nullptr);
	UFUNCTION()
	void Complete(FGuid RequestID, EFOLDActionResult Result);

	TSharedPtr<SBox> Host;
	TArray<EPage> Previous;
	EPage Page = EPage::Sheet;
	FTimerHandle Watch;
	FTimerHandle QueuedObservation;
	TWeakObjectPtr<UFOLDSelectionComponent> Selection;
	TWeakObjectPtr<AFOLDCharacter> Customer;
	TWeakObjectPtr<AActor> Partner;
	FString Message;
	FGuid Pending;
	bool bCloseOnSuccess = false;

	void Inventory(AFOLDCharacter& Actor);
	bool MoveItem(UFOLDItemInstance* Item, FGameplayTag Where);
	TWeakObjectPtr<UFOLDItemInstance> Inspected;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UFOLDInventoryTile>> Tiles;

	void Transfer();
	FGuid TransferID;
	int32 TransferBalance = 0;
	int32 TransferCount = 1;
	void Exchange();
	bool ExchangeAllowed() const;
	bool bBarter = false;
	FFOLDExchangeSelection ExchangeSelection;
	FName AmountIcon;
	void ChooseAmount(FName Icon, int32 Available, TFunction<void(int32)> Confirm, bool bSplit = false);
	TFunction<void(int32)> AcceptAmount;
	int32 AmountMax = 0;
	int32 AmountStock = 0;
	int32 AmountValue = 1;
	int32 StoredCount = 0;
	int32 GoodsIndex = INDEX_NONE;
	int32 StoredAmount = 0;
	TWeakObjectPtr<UFOLDItemDefinition> StoredType;

	void Targeting(AFOLDCharacter& Actor);
	FFOLDCombatChoice Aim;
	TWeakObjectPtr<UObject> AttackSource;
	TWeakObjectPtr<AFOLDCharacter> Enemy;
	bool bPicked = false;
	bool bLiveTarget = false;
	int32 TargetCount = 0;
	FFOLDCombatPreview LastAim;
	bool bInCombat = false;

	void Sheet(AFOLDCharacter* Actor);
	UPROPERTY(Transient)
	TObjectPtr<UFOLDCharacterDefinition> DraftType;
	void Perks(AFOLDCharacter& Actor);
	void Party(AFOLDCharacter& Actor);
	void Skilldex(AFOLDCharacter& Actor);
	TSharedPtr<SFOLDGenesis> Genesis;
	int32 AttributeIndex = 0;
	int32 Detail = 0;
	FGuid Member;
	FGameplayTag Skill;
	FGameplayTag Perk;
	void Journal();
	void Map();
	void Stations(TSharedRef<SScrollBox> Rows, FGameplayTag Operation);
	void Options();
	void Quick();
	void AccessSlot(bool bSave, bool bConfirmed=false);
	void PreviewSlots();
	void Auxiliary();
};
