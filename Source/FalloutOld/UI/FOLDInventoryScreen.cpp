#include "UI/FOLDCharacterConsole.h"

#include "UI/FOLDInventoryTile.h"
#include "UI/FOLDRetroCharacter.h"
#include "Core/FOLDGameplayTags.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

using namespace FOLDRetro;

bool UFOLDCharacterScreen::MoveItem(UFOLDItemInstance* Item,FGameplayTag Where)
{
	auto* Actor = Customer.Get();
	if (!Actor || Actor!=Selected(*this) || !Actor->GetEntityInstance() || !Item || Pending.IsValid()) return false;
	const auto& Bag = *Actor->CharacterExtension->GetCharacterInstance()->Inventory;
	if (!Bag.Items().Contains(Item)) return false;
	FFOLDCombatChoice Choice;
	Choice.Action = Where.IsValid() ? EFOLDCombatAction::Equip : EFOLDCombatAction::Unequip;
	Choice.Slot = Where.IsValid() ? Where : Bag.Gear().SlotOf(Item);
	Choice.Item = Item;
	const auto View = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>()->Preview(Actor,nullptr,Choice);
	if (View.Result!=EFOLDActionResult::Success)
	{
		Message = Title(View.Result);
		Refresh();
		return false;
	}
	Submit(Choice);
	return true;
}

void UFOLDCharacterScreen::Inventory(AFOLDCharacter& Actor)
{
	const bool bUse = Page==EPage::UseOn;
	FCanvasView C(bUse ? TEXT("UseOn") : TEXT("Inventory"));
	const auto* Instance = Actor.CharacterExtension->GetCharacterInstance();
	const auto& Bag = *Instance->Inventory;
	if (!Bag.Items().Contains(Inspected.Get())) Inspected.Reset();
	const auto* Fight = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	auto Tile = [&](UFOLDItemInstance* Item,FGameplayTag Destination,const FString& Empty)
	{
		auto* Widget = CreateWidget<UFOLDInventoryTile>(GetOwningPlayer());
		Tiles.Add(Widget);
		Widget->Configure(FText::FromString(Item ? ItemName(Item) : Empty),Item,Destination);
		const TWeakObjectPtr<UFOLDCharacterScreen> Weak(this);
		if (!bUse) Widget->Accept = [Weak](UFOLDItemInstance* Source,FGameplayTag Where)
		{
			return Weak.IsValid() && Weak->IsActivated() && Weak->MoveItem(Source,Where);
		};
		Widget->Inspect = [Weak,Ref=TWeakObjectPtr<UFOLDItemInstance>(Item)]
		{
			if (!Weak.IsValid() || !Weak->IsActivated()) return;
			Weak->Inspected = Ref;
			Weak->Message.Reset();
			Weak->Refresh();
		};
		return Widget->TakeWidget();
	};
	auto Rows = PageList();
	bool bEmpty = true;
	for (const auto& Entry : Bag.Items())
	{
		if (!Entry) continue;
		const auto Equipped = Bag.Gear().SlotOf(Entry);
		if (Bag.SupportsEquipment() && (Equipped==FOLDTags::MainHand || Equipped==FOLDTags::OffHand
			|| Equipped==FOLDTags::BodyArmor)) continue;
		bEmpty = false;
		Rows->AddSlot()[SNew(SBox).HeightOverride(96)[Tile(Entry,{},TEXT(""))]];
	}
	if (bEmpty) Append(Rows,TEXT("Пусто"),Gold,9);
	C.Put(bUse ? 26 : 29,bUse ? 40 : 39,64,288,Rows);
	C.Arrows(bUse ? 99 : 103,bUse ? 41 : 37,Rows);
	auto* Item = Inspected.Get();
	if (bUse)
	{
		C.Art(Body(C.Theme,Actor),155,47,92,128);
		C.Text(137,190,130,21,Actor.CharacterName(),11,Gold,true,HAlign_Center);
		C.Text(130,216,145,23,Item ? ItemName(Item) : TEXT("Выберите предмет"),11,Ivory);
		FFOLDCombatChoice Use;
		Use.Item = Item;
		Use.Action = EFOLDCombatAction::Use;
		const auto View = Fight->Preview(&Actor,nullptr,Use);
		const bool bCan = View.Result==EFOLDActionResult::Success;
		C.Key(131,246,141,25,FString::Printf(TEXT("НА СЕБЯ · %d ОД"),View.Cost),[this]
		{
			FFOLDCombatChoice Choice;
			Choice.Item = Inspected.Get();
			Choice.Action = EFOLDCombatAction::Use;
			Submit(Choice);
		},bCan);
		const auto* UseData = Item ? Item->Fragment<UFOLDConsumableFragment>() : nullptr;
		const bool bAimed = Item && Bag.CanUse(Item) && ((UseData && UseData->bTreatOthers) || Item->Fragment<UFOLDKeyFragment>());
		C.Key(131,276,141,25,TEXT("НА ЦЕЛЬ…"),[this]
		{
			auto* Source = Inspected.Get();
			auto* Presenter = GetOwningPlayer()->FindComponentByClass<UFOLDInteractionPresenter>();
			if (!Source || !Presenter) return;
			FFOLDActionRequest Order;
			Order.ActionTag = FOLDTags::UseOn;
			Order.OwnerID = Source->GetHolderID();
			Order.ItemID = Source->GetInstanceID();
			DeactivateWidget();
			Presenter->Aim(Order);
		},bAimed,TEXT("Выбрать персонажа или объект"));
		if (!Message.IsEmpty()) C.Text(130,168,145,20,Message,9,Red);
		C.RedKey(150,309,124,TEXT("ОТМЕНА"),[this]{ Back(); });
		return Display(C);
	}
	C.Art(Body(C.Theme,Actor),138,41,60,100);
	if (Bag.SupportsEquipment())
	{
		auto SlotView = [&](float X,float Y,FGameplayTag Tag,const FString& Caption)
		{
			C.Text(X,Y-22,90,20,Caption,10,Tag==Bag.Gear().ActiveHand() ? Ivory : Gold,true,HAlign_Center);
			C.Put(X+3,Y+3,84,55,Tile(Bag.GetEquipped(Tag),Tag,TEXT("—")));
		};
		SlotView(126,181,FOLDTags::BodyArmor,TEXT("БРОНЯ"));
		SlotView(124,271,FOLDTags::MainHand,TEXT("РУКА I"));
		SlotView(218,271,FOLDTags::OffHand,TEXT("РУКА II"));
		C.Put(23,331,84,27,Tile(nullptr,{},TEXT("↓ РЮКЗАК")));
	}
	auto Info = List();
	const auto Stats = Instance->ReadStats();
	Append(Info,Actor.CharacterName(),Gold);
	Append(Info,TEXT("Здоровье     ")+HealthText(Actor));
	const auto Load = Bag.Load();
	Append(Info,TEXT("Вес  ")+Load.Summary(),Load.After > Load.Limit ? Red : Green);
	Append(Info,FString::Printf(TEXT("Броня %d"),FFOLDCombatPlan::ArmorClass(*Instance)));
	if (!Message.IsEmpty()) Append(Info,Message,Gold);
	if (Item)
	{
		Append(Info,FString::Printf(TEXT("%s × %d"),*ItemName(Item),Item->GetQuantity()),Ivory);
		if (Bag.CanUse(Item))
		{
			auto DropRow = SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(13).HeightOverride(13)
					[Picture(C.Theme->Texture(TEXT("Actions.Drop")),true,FVector2D::ZeroVector,Gold)]]
				+ SHorizontalBox::Slot().AutoWidth().Padding(4,0)[Line(TEXT("Выбросить…"),10,Gold)];
			Info->AddSlot()[Action(DropRow,[this]
			{
				auto* Stack = Inspected.Get();
				if (!Stack) return;
				ChooseAmount(UFOLDRetroTheme::Get()->Art(Stack->GetDefinition()),Stack->GetQuantity(),[this,ID=Stack->GetInstanceID(),Balance=Stack->GetQuantity()](int32 Count)
				{
					auto* OwnerActor = Customer.Get();
					if (!OwnerActor || OwnerActor!=Selected(*this) || !OwnerActor->GetEntityInstance()) return;
					FFOLDActionRequest Order;
					Order.Hit = FHitResult(OwnerActor,nullptr,OwnerActor->GetActorLocation(),FVector::UpVector);
					Order.Hit.bBlockingHit = true;
					Order.ActionTag = FOLDTags::Drop;
					Order.Quantity = Count;
					Order.ExpectedQuantity = Balance;
					Order.OwnerID = OwnerActor->GetEntityInstance()->GetInstanceID();
					Order.ItemID = ID;
					Dispatch(Order,false);
				});
			})];
			Info->AddSlot()[Action(Line(TEXT("Передать спутнику…"),10,Gold),[this]
			{
				auto* Stack = Inspected.Get();
				auto* AimMode = GetOwningPlayer()->FindComponentByClass<UFOLDInteractionPresenter>();
				if (!Stack || !AimMode) return;
				FFOLDActionRequest Order;
				Order.ActionTag = FOLDTags::Give;
				Order.ItemID = Stack->GetInstanceID();
				Order.OwnerID = Stack->GetHolderID();
				Order.ExpectedQuantity = Stack->GetQuantity();
				DeactivateWidget();
				AimMode->Aim(Order);
			})];
		}
		for (const auto& Other : Bag.Items())
		{
			if (!Bag.CanMerge(Item, Other)) continue;
			Info->AddSlot()[Action(Line(FString::Printf(TEXT("Объединить  +%d"),Other->GetQuantity()),10,Gold),
				[this, Into=Item->GetInstanceID(), From=Other->GetInstanceID()]
				{
					if (!Customer.IsValid() || Customer.Get()!=Selected(*this)) return;
					auto& Pack = *Customer->CharacterExtension->GetCharacterInstance()->Inventory;
					Message = Pack.Merge(Pack.FindStack(Into), Pack.FindStack(From)) ? TEXT("Объединено") : TEXT("Стопки изменились");
					Refresh();
				})];
			break;
		}
		const auto Current = Bag.Gear().SlotOf(Item);
		auto Offer = [&](FGameplayTag Where,const FString& Caption)
		{
			// Only offer usable destinations. Preview can still explain an AP or turn restriction.
			if (Where.IsValid() && !Bag.CanEquipIn(Item,Where)) return;
			FFOLDCombatChoice Choice;
			Choice.Action = Where.IsValid() ? EFOLDCombatAction::Equip : EFOLDCombatAction::Unequip;
			Choice.Item = Item;
			Choice.Slot = Where.IsValid() ? Where : Current;
			const auto View = Fight->Preview(&Actor,nullptr,Choice);
			const bool bCan = View.Result==EFOLDActionResult::Success;
			Info->AddSlot()[Action(Line(Caption+(bCan ? FString::Printf(TEXT(" · %d ОД"),View.Cost) :
				TEXT(" · ")+Title(View.Result)),10,Gold),[this,Where]{ MoveItem(Inspected.Get(),Where); },Caption,bCan)];
		};
		if (Current.IsValid()) Offer({},TEXT("Снять"));
		else if (Bag.SupportsEquipment())
		{
			Offer(FOLDTags::MainHand,TEXT("В руку I"));
			Offer(FOLDTags::OffHand,TEXT("В руку II"));
			Offer(FOLDTags::BodyArmor,TEXT("Надеть"));
			const auto Extra = Bag.Gear().ResolveSlot(*Item,{});
			if (Extra.IsValid() && Extra!=FOLDTags::BodyArmor && Extra!=FOLDTags::MainHand && Extra!=FOLDTags::OffHand)
				Offer(Extra,Extra==FOLDTags::Headwear ? TEXT("Надеть на голову") : Label(Extra.GetTagName()));
		}
	}
	else
	{
		const auto& A = Stats.Attributes;
		Append(Info,FString::Printf(TEXT("СЛ %d   ВС %d   ВН %d   ХР %d"),A.Strength,A.Perception,A.Endurance,A.Charisma));
		Append(Info,FString::Printf(TEXT("ИН %d   ЛВ %d   УД %d"),A.Intelligence,A.Agility,A.Luck));
		Append(Info,TEXT("Выберите предмет или перетащите его в слот либо на кнопку рюкзака."),Ivory,10);
	}
	C.Put(247,42,209,182,Info);
	C.Key(124,339,96,23,TEXT("ПРИМЕНИТЬ"),[this]{ Navigate(EPage::UseOn); });
	C.Key(222,339,82,23,TEXT("РАЗДЕЛИТЬ"),[this]
	{
		auto* Stack = Inspected.Get();
		if (!Stack) return;
		ChooseAmount(UFOLDRetroTheme::Get()->Art(Stack->GetDefinition()),Stack->GetQuantity(),[this,ID=Stack->GetInstanceID(),N=Stack->GetQuantity()](int32 Count)
		{
			if (!Customer.IsValid() || Customer.Get()!=Selected(*this)) return;
			auto& Pack = *Customer->CharacterExtension->GetCharacterInstance()->Inventory;
			auto* Source = Pack.FindStack(ID);
			Message = Source && Source->GetQuantity()==N && Pack.Split(Source,Count)
				? TEXT("Стопка разделена") : TEXT("Состав изменился");
			Refresh();
		},true);
	},Bag.CanSplit(Item),TEXT("Отделить часть стопки"),9);
	C.Key(306,339,75,23,TEXT("ТАЙМЕР"),[this]{ Navigate(EPage::Timer); },Item!=nullptr);
	C.RedKey(358,315,120,TEXT("ГОТОВО"),[this]{ Back(); });
	Display(C);
}

void UFOLDCharacterScreen::PickUp(APlayerController* Controller, AFOLDCharacter* Actor, FFOLDActionRequest Order)
{
	auto* Root = UPrimaryGameLayout::GetPrimaryGameLayout(Controller);
	auto* Ground = Cast<AFOLDItemActor>(Order.Hit.GetActor());
	auto* Item = Ground ? Ground->GetItem() : nullptr;
	if (!Actor || !Item || !Root || !Actor->GetEntityInstance()) return;
	Order.ItemID = Order.TargetID = Item->GetInstanceID();
	Order.PerformerID = Actor->GetEntityInstance()->GetInstanceID();
	Order.ExpectedQuantity = Item->GetQuantity();
	Order.RequestID = FGuid::NewGuid();
	Root->PushWidgetToLayerStack<UFOLDCharacterScreen>(FOLDTags::LayerMenu, StaticClass(),
		[Actor,Order,Icon=UFOLDRetroTheme::Get()->Art(Item->GetDefinition())](UFOLDCharacterScreen& Screen)
		{
			Screen.Page = EPage::Amount;
			Screen.Customer = Actor;
			Screen.AmountIcon = Icon;
			Screen.AmountStock = Screen.AmountMax = Order.ExpectedQuantity;
			Screen.AmountValue = 1;
			Screen.AcceptAmount = [Weak=TWeakObjectPtr<UFOLDCharacterScreen>(&Screen),Order](int32 Count) mutable
			{
				if (!Weak.IsValid() || !Weak->IsActivated()) return;
				Order.Quantity = Count;
				auto* User = Weak->Customer.Get();
				if (!User || User != Selected(*Weak.Get())) return;
				Weak->DeactivateWidget();
				User->Hero->Submit(Order);
			};
		});
}
