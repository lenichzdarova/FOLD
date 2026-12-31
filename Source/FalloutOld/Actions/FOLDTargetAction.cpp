#include "Actions/FOLDTargetAction.h"
#include "Actions/FOLDTreatment.h"

#include "Actions/FOLDActionComponent.h"
#include "Actions/FOLDUseItem.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/Misc/FOLDStatics.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Engine/World.h"
#include "Entities/FOLDEntitySpawnSubsystem.h"
#include "Character/FOLDCharacterInstance.h"
#include "GameplayActors/FOLDCharacter.h"
#include "World/FOLDWorldObjects.h"

const FFOLDTargetRule* UFOLDTargetSettings::Find(FGameplayTag Tag)
{
	if (Tag == FOLDTags::Drop) return &GetDefault<UFOLDTargetSettings>()->Drop;
	if (Tag == FOLDTags::PickUp) return &GetDefault<UFOLDTargetSettings>()->Pickup;
	if (Tag == FOLDTags::Give) return &GetDefault<UFOLDTargetSettings>()->Give;
	if (Tag == FOLDTags::UseOn) return &GetDefault<UFOLDTargetSettings>()->UseOn;
	return GetDefault<UFOLDTargetSettings>()->Skills.FindByPredicate([Tag](const auto& Rule) { return Rule.Action == Tag; });
}

bool FFOLDTargetRule::Supports(AActor* Target) const
{
	if (Operation == EFOLDTargetOperation::Transfer)
	{
		auto* Other = Cast<AFOLDCharacter>(Target);
		const auto* Party = UFOLDStatics::GetPlayerParty(Target);
		return Party && Other && !Other->Health->bDead && Other->GetEntityInstance()
			&& Party->ContainsMember(Other->GetEntityInstance()->GetInstanceID())
			&& UFOLDStatics::PartyActor(Other, Other->GetEntityInstance()->GetInstanceID()) == Other;
	}
	if (IsMedical())
	{
		auto* Patient = Cast<AFOLDCharacter>(Target);
		return Patient && !Patient->Health->bDead && (Operation == EFOLDTargetOperation::Surgery
			? FOLDTreatment::Injuries(*Patient).Num() > 0 : FOLDTreatment::MissingHP(*Patient) > 0);
	}
	if (Operation == EFOLDTargetOperation::UseOn)
		return Cast<AFOLDCharacter>(Target) || (Cast<AFOLDGate>(Target) && !CastChecked<AFOLDGate>(Target)->IsOpen());
	const auto* Door = Cast<AFOLDGate>(Target);
	return Door && !Door->IsOpen() && Door->BypassSkill == Action;
}

EFOLDActionResult FFOLDTargetRule::Check(AFOLDCharacter& Actor, const FFOLDActionRequest& Request, FFOLDActionPreview& View) const
{
	auto* Target = Request.Hit.GetActor();
	const auto* User = Actor.CharacterExtension->GetCharacterInstance();
	if (User && Operation == EFOLDTargetOperation::Drop)
	{
		FVector Point;
		auto* Spawns = Actor.GetWorld()->GetSubsystem<UFOLDEntitySpawnSubsystem>();
		auto* Item = User->Inventory->FindStack(Request.ItemID);
		if (Spawns && Target == &Actor && User->GetInstanceID() == Request.OwnerID
			&& Spawns->CanDrop(Actor, Item, Request.Quantity, Request.ExpectedQuantity, Point)) return EFOLDActionResult::Success;
		View.Reason = TEXT("Предмет защищён, надет или рядом нет места");
		return EFOLDActionResult::RequirementsNotMet;
	}
	if (User && Operation == EFOLDTargetOperation::Pickup)
	{
		auto* Ground = Cast<AFOLDItemActor>(Target);
		const auto* Item = Ground ? Ground->GetItem() : nullptr;
		auto* Spawns = Actor.GetWorld()->GetSubsystem<UFOLDEntitySpawnSubsystem>();
		if (Item)
		{
			const auto Load = User->Inventory->Adding(Cast<UFOLDItemDefinition>(Item->GetDefinition()),Request.Quantity,Item->GetRounds());
			if (!Load.Allowed())
			{
				View.Reason = Actor.CharacterName() + TEXT("  ·  ") + Load.Summary();
				return EFOLDActionResult::RequirementsNotMet;
			}
		}
		return Item && Item->GetInstanceID()==Request.ItemID
			&& FFOLDStackAmount{Request.Quantity,Request.ExpectedQuantity}.Matches(Item->GetQuantity())
			&& Spawns && Spawns->CanPickUpItem(Ground, Actor.CharacterExtension->GetCharacterInstance())
			? EFOLDActionResult::Success : EFOLDActionResult::InvalidTarget;
	}
	if (IsMedical()) return FOLDTreatment::Check(Actor, Request, *this, View);
	if (!User || !Supports(Target)) return EFOLDActionResult::InvalidTarget;
	if (Operation == EFOLDTargetOperation::Transfer)
	{
		auto* Recipient = CastChecked<AFOLDCharacter>(Target);
		const auto* Party = UFOLDStatics::GetPlayerParty(&Actor);
		if (!Party || !Party->CanHandOver(Request.OwnerID, Recipient->GetEntityInstance()->GetInstanceID())
			|| User->GetInstanceID() != Request.OwnerID
			|| UFOLDStatics::PartyActor(&Actor, Request.OwnerID) != &Actor) return EFOLDActionResult::InvalidTarget;
		const auto* Other = Recipient->CharacterExtension->GetCharacterInstance();
		FFOLDStackSelection Offer;
		Offer.Add(Request.ItemID, FFOLDStackAmount{Request.Quantity, Request.ExpectedQuantity});
		auto* Stack = User->Inventory->FindStack(Request.ItemID);
		if (Other && Stack)
		{
			const auto Load = Other->Inventory->Load(User->Inventory, {}, Offer);
			if (!Load.Allowed())
			{
				View.Reason = Recipient->CharacterName() + TEXT("  ·  ") + Load.Summary();
				return EFOLDActionResult::RequirementsNotMet;
			}
		}
		if (!Other || !Stack || CastChecked<UFOLDItemDefinition>(Stack->GetDefinition())->bProtectedCargo
			|| !User->Inventory->CanTransfer(Other->Inventory, Offer, {}))
		{
			View.Reason = TEXT("Предмет изменился, надет или защищён");
			return EFOLDActionResult::RequirementsNotMet;
		}
		return EFOLDActionResult::Success;
	}
	if (Operation == EFOLDTargetOperation::UseOn)
	{
		auto* Item = User->Inventory->FindStack(Request.ItemID);
		if (Request.OwnerID != User->GetInstanceID() || Request.Quantity != 1 || !User->Inventory->CanUse(Item))
		{
			View.Reason = TEXT("Предмет больше не доступен");
			return EFOLDActionResult::RequirementsNotMet;
		}
		if (const auto* Gate = Cast<AFOLDGate>(Target))
		{
			return Item->Fragment<UFOLDKeyFragment>() && Gate->Key == Item->GetDefinition() && Gate->CanOpen(&Actor)
				? EFOLDActionResult::Success : EFOLDActionResult::InvalidTarget;
		}
		const auto* Use = Item->Fragment<UFOLDConsumableFragment>();
		if (!Use || !FOLDUseItem::CanTreat(Actor, *CastChecked<AFOLDCharacter>(Target), Item))
		{
			View.Reason = TEXT("Этому персонажу предмет не поможет");
			return EFOLDActionResult::InvalidTarget;
		}
		View.UnitsConsumed = 1;
		if (Actor.GetWorld()->GetSubsystem<UFOLDCombatSubsystem>()->HasEncounter()) View.ActionAP = Use->Cost;
		return EFOLDActionResult::Success;
	}
	const auto* Door = CastChecked<AFOLDGate>(Target);
	const int32 Rank = User->ReadStats().Skills.FindRef(Action);
	if (Rank < Door->Difficulty)
	{
		View.Reason = FString::Printf(TEXT("Нужен навык %d%%  ·  у вас %d%%"), Door->Difficulty, Rank);
		return EFOLDActionResult::RequirementsNotMet;
	}
	return Door->CanOpen(&Actor) ? EFOLDActionResult::Success : EFOLDActionResult::RequirementsNotMet;
}

EFOLDActionResult FFOLDTargetRule::Apply(AFOLDCharacter& Actor, const FFOLDActionRequest& Request, const FFOLDActionPreview& View) const
{
	if (Operation == EFOLDTargetOperation::Drop || Operation == EFOLDTargetOperation::Pickup)
	{
		auto* Spawns = Actor.GetWorld()->GetSubsystem<UFOLDEntitySpawnSubsystem>();
		auto* User = Actor.CharacterExtension->GetCharacterInstance();
		const bool bDone = Operation == EFOLDTargetOperation::Drop
			? Spawns->Drop(Actor,User->Inventory->FindStack(Request.ItemID),Request.Quantity,Request.ExpectedQuantity)
			: Spawns->TakeUnits(Cast<AFOLDItemActor>(Request.Hit.GetActor()),User,Request.Quantity,Request.ExpectedQuantity);
		return bDone ? EFOLDActionResult::Success : EFOLDActionResult::RequirementsNotMet;
	}
	if (Operation == EFOLDTargetOperation::Transfer)
	{
		auto* Recipient = CastChecked<AFOLDCharacter>(Request.Hit.GetActor());
		auto* Other = Recipient->CharacterExtension->GetCharacterInstance();
		FFOLDStackSelection Offer;
		Offer.Add(Request.ItemID, FFOLDStackAmount{Request.Quantity, Request.ExpectedQuantity});
		return Other && Actor.CharacterExtension->GetCharacterInstance()->Inventory->Transfer(Other->Inventory, Offer, {})
			? EFOLDActionResult::Success : EFOLDActionResult::RequirementsNotMet;
	}
	if (IsMedical()) return FOLDTreatment::Apply(Actor, Request, *this, View);
	if (Operation == EFOLDTargetOperation::UseOn)
	{
		if (auto* Person = Cast<AFOLDCharacter>(Request.Hit.GetActor()))
		{
			auto* Bag = Actor.CharacterExtension->GetCharacterInstance()->Inventory.Get();
			return FOLDUseItem::Treat(Actor, *Person, Bag->FindStack(Request.ItemID))
				? EFOLDActionResult::Success : EFOLDActionResult::RequirementsNotMet;
		}
	}
	auto* Door = CastChecked<AFOLDGate>(Request.Hit.GetActor());
	Door->SetDoorState(true);
	return EFOLDActionResult::Success;
}
