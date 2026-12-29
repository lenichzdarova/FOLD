#pragma once

#include "Blueprint/UserWidget.h"
#include "UI/FOLDMenuScreen.h"
#include "Items/FOLDEconomy.h"
#include "Rules/FOLDAttributes.h"
#include "GameplayTagContainer.h"
#include "FOLDCharacterConsole.generated.h"

class UTextBlock;
class UButton;
class UHorizontalBox;
class UFOLDInteractionPresenter;
class UVerticalBox;
class AFOLDCharacter;

enum class EFOLDConsolePage : uint8 { Inventory, Sheet, Targeting, Journal, Creation };

UCLASS()
class UFOLDConsoleBinding : public UObject
{
	GENERATED_BODY()

public:
	TFunction<void()> Callback;

	UFUNCTION()
	void Invoke() { if (Callback) Callback(); }
};

UCLASS()
class FALLOUTOLD_API UFOLDCharacterConsole : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void Refresh();
	void Open(EFOLDConsolePage Page);
	FTimerHandle RefreshTimer;

	void RecordNotice(const FText& Message);
	TWeakObjectPtr<UFOLDInteractionPresenter> Presenter;
	TArray<FString> Recent;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Identity;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> History;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Health;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Phase;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PointsLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WeaponLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> AmmoLabel;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Lamps;

	UPROPERTY(Transient)
	TObjectPtr<UButton> Reload;

	UPROPERTY(Transient)
	TObjectPtr<UButton> EndTurnButton;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UFOLDConsoleBinding>> CommandBindings;
};

UCLASS()
class FALLOUTOLD_API UFOLDCharacterScreen : public UFOLDMenuScreen
{
	GENERATED_BODY()

public:
	void ShowPage(EFOLDConsolePage Page);
	static bool OpenExchange(APlayerController& Controller, AFOLDCharacter& Actor, AActor& Target, bool bTrade);

protected:
	virtual void NativeOnInitialized() override;

private:
	AFOLDCharacter* SelectedActor() const;
	void AddLine(const FString& Value);
	void Inventory(AFOLDCharacter& Actor);
	void Sheet(AFOLDCharacter& Actor);
	void Creation();
	FFOLDAttributes Draft;
	FGameplayTagContainer DraftSkills;
	void Targeting(AFOLDCharacter& Actor);
	void Journal();
	void Exchange();
	bool ExchangeAllowed() const;
	TWeakObjectPtr<AFOLDCharacter> Customer;
	TWeakObjectPtr<AActor> Partner;
	bool bBarter = false;
	FFOLDExchangeSelection ExchangeSelection;
	void Button(const FString& Label, TFunction<void()> Action);

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Rows;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UFOLDConsoleBinding>> CommandBindings;
};
