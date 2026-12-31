#include "UI/FOLDTargetBanner.h"

#include "Actions/FOLDTargetAction.h"
#include "UI/FOLDRetroCharacter.h"
#include "GameFramework/PlayerController.h"
#include "GameplayActors/FOLDCharacter.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "UI/FOLDRetroCanvas.h"
#include "World/FOLDWorldObjects.h"

TSharedRef<SWidget> UFOLDTargetBanner::RebuildWidget()
{
	Super::RebuildWidget();
	return SAssignNew(Host, SBox).Padding(FMargin(0,24,0,0));
}

void UFOLDTargetBanner::NativeConstruct()
{
	Super::NativeConstruct();
	Presenter = GetOwningPlayer()->FindComponentByClass<UFOLDInteractionPresenter>();
	if (Presenter.IsValid()) Presenter->OnTargetChanged.AddUObject(this, &ThisClass::Refresh);
	Refresh();
}

void UFOLDTargetBanner::NativeDestruct()
{
	if (Presenter.IsValid()) Presenter->OnTargetChanged.RemoveAll(this);
	Presenter.Reset();
	Super::NativeDestruct();
}

void UFOLDTargetBanner::ReleaseSlateResources(bool bReleaseChildren)
{
	Host.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UFOLDTargetBanner::Refresh()
{
	using namespace FOLDRetro;
	SetVisibility(ESlateVisibility::Collapsed);
	if (!Host || !Presenter.IsValid() || !Presenter->IsAiming()) return;
	const auto& Order = Presenter->Aimed();
	const auto& View = Presenter->Estimate();
	const auto* Rule = UFOLDTargetSettings::Find(Order.ActionTag);
	const auto* Source = Selected(*this);
	if (!Rule || !Source) return;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	const auto* Target = Order.Hit.GetActor();
	const auto* Person = Cast<AFOLDCharacter>(Target);
	const FString To = Person ? Person->CharacterName() : Cast<AFOLDGate>(Target) ? TEXT("Ворота") : TEXT("Выберите цель");
	const bool bReady = View.Result == EFOLDActionResult::Success;
	FString Status = View.Reason;
	if (bReady)
	{
		Status = FString::Printf(TEXT("%s%d ОД  ·  %d мин"), View.bApproach ? TEXT("Подход  ·  ") : TEXT(""), View.MoveAP + View.ActionAP, View.Minutes);
	}
	FFOLDRetroCanvas C(FVector2D(419,112));
	C.Box(TEXT("Hull"),0,0,419,112,21,21);
	C.Put(19,21,34,34,Picture(C.Theme->Texture(Rule->Icon),true,FVector2D::ZeroVector,Gold));
	const auto* Item = Source->CharacterExtension->GetCharacterInstance()->Inventory->FindStack(Order.ItemID);
	const FString Header = Item ? ItemName(Item) + FString::Printf(TEXT("  × %d"), Order.Quantity) : Rule->Title.ToUpper();
	C.Text(61,14,330,24,Header,11,Gold,true);
	C.Text(61,36,330,22,Source->CharacterName()+TEXT("  →  ")+To,10,Ivory);
	C.Box(TEXT("Well"),18,65,383,30);
	C.Text(28,66,286,28,Status,10,bReady ? Green : Gold);
	C.Text(315,66,73,28,TEXT("Esc  Отмена"),9,Ivory,false,HAlign_Right);
	Host->SetContent(C.Finish());
}
