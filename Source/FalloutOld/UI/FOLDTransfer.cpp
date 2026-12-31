#include "UI/FOLDCharacterConsole.h"

#include "Core/FOLDGameplayTags.h"
#include "Core/Misc/FOLDStatics.h"
#include "GameFramework/PlayerController.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "UI/FOLDRetroCharacter.h"

using namespace FOLDRetro;

void UFOLDCharacterScreen::OpenTransfer(APlayerController* Controller, const FFOLDActionRequest& Order)
{
	auto* Root = UPrimaryGameLayout::GetPrimaryGameLayout(Controller);
	if (!Root) return;
	Root->PushWidgetToLayerStack<UFOLDCharacterScreen>(FOLDTags::LayerMenu, StaticClass(),
		[&](UFOLDCharacterScreen& Screen)
		{
			Screen.Page = EPage::Transfer;
			Screen.Customer = UFOLDStatics::PartyActor(&Screen,Order.OwnerID);
			Screen.Partner = Order.Hit.GetActor();
			Screen.TransferBalance = Order.ExpectedQuantity;
			Screen.TransferID = Order.ItemID;
			Screen.TransferCount = 1;
		});
}

void UFOLDCharacterScreen::Transfer()
{
	auto* Actor = Customer.Get();
	auto* To = Cast<AFOLDCharacter>(Partner.Get());
	if (!Actor || Actor!=Selected(*this) || !To || !Actor->GetEntityInstance() || !To->GetEntityInstance()) return DeactivateWidget();
	const auto* Party = UFOLDStatics::GetPlayerParty(this);
	if (!Party || !Party->CanHandOver(Actor->GetEntityInstance()->GetInstanceID(), To->GetEntityInstance()->GetInstanceID()))
		return DeactivateWidget();
	auto* Item = Actor->CharacterExtension->GetCharacterInstance()->Inventory->FindStack(TransferID);
	if (!Item || TransferBalance != Item->GetQuantity()) return DeactivateWidget();
	FFOLDActionRequest Order;
	Order.ActionTag = FOLDTags::Give;
	Order.OwnerID = Order.PerformerID = Item->GetHolderID();
	Order.ItemID = TransferID;
	Order.Quantity = TransferCount;
	Order.ExpectedQuantity = TransferBalance;
	Order.TargetID = To->GetEntityInstance()->GetInstanceID();
	Order.Hit = FHitResult(To,nullptr,To->GetActorLocation(),FVector::UpVector);
	Order.Hit.bBlockingHit = true;
	Order.RequestID = FGuid::NewGuid();
	const auto View = Actor->Actions->Preview(Order);
	const bool bReady = View.Result == EFOLDActionResult::Success;
	FCanvasView C(FVector2D(476,309));
	C.Box(TEXT("Hull"),0,0,476,309,21,21);
	C.Put(17,11,25,25,Picture(C.Theme->Texture(TEXT("Actions.Transfer")),true,FVector2D::ZeroVector,Gold));
	C.Text(48,11,394,25,TEXT("ПЕРЕДАЧА СНАРЯЖЕНИЯ"),12,Gold,true);
	FFOLDStackSelection Offer;
	Offer.Add(TransferID,FFOLDStackAmount{TransferCount,TransferBalance});
	auto& SenderBag = *Actor->CharacterExtension->GetCharacterInstance()->Inventory;
	auto& RecipientBag = *To->CharacterExtension->GetCharacterInstance()->Inventory;
	auto Side = [&](int32 X, AFOLDCharacter& Person, const FFOLDLoad& Load)
	{
		C.Box(TEXT("Well"),X,43,207,75);
		C.Box(TEXT("Pocket"),X+8,53,54,54);
		C.Art(C.Theme->Portrait(Person.CharacterExtension->GetCharacterInstance(),true),X+12,57,46,46);
		C.Text(X+70,54,128,20,Person.CharacterName(),10,Gold,true);
		C.Text(X+68,78,132,22,Load.Summary(),8,Load.Allowed() ? Green : Red);
	};
	Side(16,*Actor, SenderBag.Load(&RecipientBag,Offer,{}));
	Side(253,*To, RecipientBag.Load(&SenderBag,{},Offer));
	C.Art(TEXT("Actions.Transfer"),225,68,26,26);
	C.Box(TEXT("CRT"),16,123,444,127,14,14);
	C.Box(TEXT("Pocket"),33,139,74,58);
	C.Art(C.Theme->Art(Item->GetDefinition()),37,144,66,48);
	C.Text(122,138,311,23,ItemName(Item),12);
	C.Text(122,163,311,21,FString::Printf(TEXT("В рюкзаке  %d шт."), TransferBalance),10,Ivory);
	C.Art(TEXT("Actions.Split"),35,209,22,22);
	C.Text(61,209,84,22,TEXT("Количество"),10,Ivory);
	C.Key(146,205,26,26,TEXT("−"),[this]{ --TransferCount; Refresh(); },TransferCount>1);
	C.Button(175,205,36,26,LexToString(TransferCount),[this,Icon=C.Theme->Art(Item->GetDefinition())]
	{
		ChooseAmount(Icon,TransferBalance,[this](int32 Count){ TransferCount = Count; Refresh(); });
	},TransferBalance>1,TEXT("Ввести число"));
	C.Key(213,205,26,26,TEXT("+"),[this]{ ++TransferCount; Refresh(); },TransferCount<TransferBalance);
	C.Key(243,205,39,26,TEXT("ВСЕ"),[this]{ TransferCount=TransferBalance; Refresh(); });
	C.Text(294,206,142,24,FString::Printf(TEXT("Останется  %d"),TransferBalance-TransferCount),10);
	C.Text(37,247,406,17,bReady ? FString::Printf(TEXT("%s%d ОД"),View.bApproach ? TEXT("Подход  ·  ") : TEXT(""),
		View.MoveAP + View.ActionAP) : View.Reason,9,bReady ? Ivory : Red,false,HAlign_Center);
	C.RedKey(28,265,118,TEXT("ПЕРЕДАТЬ"),[this,Order]
	{
		if (!IsActivated() || !Customer.IsValid() || Customer.Get()!=Selected(*this)) return;
		auto* Sender = Customer.Get();
		if (Sender->Actions->Evaluate(Order)!=EFOLDActionResult::Success) return Refresh();
		DeactivateWidget();
		Sender->Hero->Submit(Order);
	},bReady);
	C.RedKey(354,265,108,TEXT("ОТМЕНА"),[this]{ Back(); });
	Display(C);
}
