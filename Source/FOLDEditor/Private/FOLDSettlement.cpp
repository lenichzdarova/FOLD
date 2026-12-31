#include "FOLDRangeAssets.h"
#include "FOLDNightShift.h"

#include "Actions/FOLDActionPresentation.h"
#include "Actions/FOLDTreatment.h"
#include "Animation/AnimInstance.h"
#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Engine/SkeletalMesh.h"
#include "Core/FOLDGameplayTags.h"
#include "Dialogue/FOLDDialogueDefinition.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Items/FOLDLoadout.h"
#include "Story/FOLDStoryDefinition.h"
#include "World/FOLDCommunity.h"

namespace
{
	template<class T>
	T& AddPart(UFOLDEntityDefinition& Asset)
	{
		auto* Part = NewObject<T>(&Asset, NAME_None, RF_Transactional);
		Asset.Fragments.Add(Part);
		return *Part;
	}

	bool CheckResident(UFOLDCharacterDefinition* Type, FString& Error)
	{
		if (!Type) return false;
		const auto* Talks = Cast<UFOLDDialogueFragment>(Type->FindFragment(UFOLDDialogueFragment::StaticClass()));
		if (Talks)
		{
			for (const auto& Offer : Talks->Offers)
			{
				TArray<FString> Errors, Warnings;
				if (!Offer.Dialogue || !Offer.Dialogue->Validate(Errors, Warnings))
				{
					Error = FString::Join(Errors, TEXT("\n"));
					return false;
				}
			}
		}
		auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
		return Registry->ResolveCharacter(FGuid::NewGuid(), Type) != nullptr;
	}
}

bool FOLDFoundation::PrepareSettlement(EMode Mode, FAssetSetup& Setup, UFOLDExperienceDefinition& Experience, FString& Error)
{
	auto* Base = LoadObject<UFOLDCharacterDefinition>(nullptr, TEXT("/Game/Characters/Definitions/DA_RangeHero.DA_RangeHero"));
	auto* Watch = LoadObject<UFOLDCharacterDefinition>(nullptr, TEXT("/Game/Characters/Definitions/DA_CheckpointGuard.DA_CheckpointGuard"));
	auto* Pistol = LoadObject<UFOLDItemDefinition>(nullptr, TEXT("/Game/Items/DA_ServicePistol.DA_ServicePistol"));
	auto* Aid = LoadObject<UFOLDItemDefinition>(nullptr, TEXT("/Game/Items/DA_FirstAid.DA_FirstAid"));
	auto* Knife = LoadObject<UFOLDItemDefinition>(nullptr, TEXT("/Game/Items/DA_FieldKnife.DA_FieldKnife"));
	auto* Vest = LoadObject<UFOLDItemDefinition>(nullptr, TEXT("/Game/Items/DA_PaddedVest.DA_PaddedVest"));
	if (!Base || !Watch || !Pistol || !Aid || !Knife || !Vest)
	{
		Error = TEXT("Settlement requires the range character templates and starting inventory.");
		return false;
	}
	const auto* Ballistics = Cast<UFOLDWeaponFragment>(Pistol->FindFragment(UFOLDWeaponFragment::StaticClass()));
	if (!Ballistics || !Ballistics->Ammunition || Ballistics->Modes.IsEmpty() || Ballistics->Capacity <= 0)
	{
		Error = TEXT("Check DA_ServicePistol ammunition, magazine capacity and attack modes.");
		return false;
	}
	auto* Sidearm = Setup.Resolve<UFOLDItemDefinition>(TEXT("/Game/Items/DA_TrainingSidearm"), [&](auto& Type)
	{
		Type.Mass = 300;
		Type.DisplayName = NSLOCTEXT("FOLDSettlement", "Sidearm", "Учебный пистолет");
		auto& Mount = AddPart<UFOLDEquipmentFragment>(Type);
		Mount.Slots.AddTag(FOLDTags::MainHand);
		Mount.Slots.AddTag(FOLDTags::OffHand);
		auto& Gun = AddPart<UFOLDWeaponFragment>(Type);
		Gun.Modes = Ballistics->Modes;
		Gun.Ammunition = Ballistics->Ammunition;
		Gun.Capacity = Ballistics->Capacity;
		auto& Model = AddPart<UFOLDActionVisuals>(Type);
		Model.Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		Model.Offset = FTransform(FRotator::ZeroRotator, FVector(8, 0, 0), FVector(0.24, 0.045, 0.08));
		for (const auto& ModeData : Gun.Modes) Model.Actions.Add(ModeData.Action).ImpactSeconds = 0.35f;
		return Model.Mesh != nullptr;
	});
	FRangeCast Actors;
	Actors.Map = Settlement;
	Actors.Exit = Depot;
	Actors.Key = Setup.Resolve<UFOLDItemDefinition>(TEXT("/Game/Items/DA_GateKey"), [](auto& Type)
	{
		FOLDNightShift::ConfigureKey(Type);
		Type.Mass = 5;
		Type.DisplayName = NSLOCTEXT("FOLDSettlement", "Key", "Ключ от ворот");
		return true;
	});
	Actors.Medicine = Setup.Resolve<UFOLDItemDefinition>(TEXT("/Game/Items/DA_Serum"), [](auto& Type)
	{
		Type.Mass = 25;
		Type.DisplayName = NSLOCTEXT("FOLDSettlement", "Medicine", "Сыворотка");
		Type.bProtectedCargo = true;
		Type.UnitPrice = 24;
		return true;
	});
	auto* Quest = Setup.Resolve<UFOLDStoryDefinition>(TEXT("/Game/Data/Q_Serum"), [](auto& Definition)
	{
		FOLDNightShift::ConfigureQuest(Definition);
		return Definition.IsPlayable();
	});
	if (!Sidearm || !Actors.Medicine || !Actors.Key || !Quest || !Quest->IsPlayable()) return false;
	auto* Talk = Setup.Resolve<UFOLDDialogueDefinition>(TEXT("/Game/Dialogues/DLG_Serum"), [&](auto& Program)
	{
		FOLDNightShift::Doctor(Program, *Quest, *Actors.Medicine);
		return true;
	});
	auto* WatchTalk = Setup.Resolve<UFOLDDialogueDefinition>(TEXT("/Game/Dialogues/DLG_Warden"), [&](auto& Program)
	{
		FOLDNightShift::Warden(Program, *Quest, *Actors.Medicine, *Aid);
		return true;
	});
	if (!Talk || !WatchTalk) return false;

	Actors.Hero = Setup.Resolve<UFOLDCharacterDefinition>(TEXT("/Game/Characters/Definitions/DA_SettlerHero"), [&](auto& Type)
	{
		Type.Name = NSLOCTEXT("FOLDSettlement", "Hero", "Путник");
		Type.Mesh = Base->Mesh;
		Type.Animation = Base->Animation;
		Type.Faction = FOLDTags::Travellers;
		Type.Creation = LoadObject<UFOLDPlayerDefaults>(nullptr, TEXT("/Game/Characters/Definitions/DA_PlayerDefault.DA_PlayerDefault"));
		auto& Items = AddPart<UFOLDLoadoutFragment>(Type).Items;
		Items.Add({Sidearm, 1, FOLDTags::MainHand, Ballistics->Capacity});
		Items.Add({Knife, 1, {}, 0});
		Items.Add({Vest, 1, {}, 0});
		Items.Add({Aid, 3, {}, 0});
		Items.Add({Ballistics->Ammunition, 24, {}, 0});
		return true;
	});
	Actors.Medic = Setup.Resolve<UFOLDCharacterDefinition>(TEXT("/Game/Characters/Definitions/DA_Doctor"), [&](auto& Type)
	{
		Type.Name = NSLOCTEXT("FOLDSettlement", "Doctor", "Врач");
		Type.Mesh = Base->Mesh;
		Type.Animation = Base->Animation;
		Type.Faction = FOLDTags::Settlers;
		AddPart<UFOLDDialogueFragment>(Type).Offers.AddDefaulted_GetRef().Dialogue = Talk;
		AddPart<UFOLDCommunityFragment>(Type).bRecruitable = true;
		auto& Clinic = AddPart<UFOLDClinicFragment>(Type);
		Clinic.Payment = Aid;
		for (const auto& Skill : GetDefault<UFOLDTargetSettings>()->Skills)
			if (Skill.IsMedical()) Clinic.Fees.Add(Skill.Action, 1);
		return FOLDNightShift::ConfigureResident(Type, FOLDNightShift::EResident::Doctor, Talk);
	});
	Actors.Trader = Setup.Resolve<UFOLDCharacterDefinition>(TEXT("/Game/Characters/Definitions/DA_Merchant"), [&](auto& Type)
	{
		Type.Name = NSLOCTEXT("FOLDSettlement", "Merchant", "Торговец");
		AddPart<UFOLDCharacterFeaturesFragment>(Type).Components = {UFOLDBarterComponent::StaticClass()};
		Type.Mesh = Watch->Mesh;
		Type.Animation = Watch->Animation;
		Type.Faction = FOLDTags::Settlers;
		auto& Citizen = AddPart<UFOLDCommunityFragment>(Type);
		Citizen.bMerchant = true;
		Citizen.Schedule.Add({0, 18, FVector::ZeroVector, true});
		Citizen.Schedule.Add({18, 24, FVector(-200, 150, 0), false});
		auto& Stock = AddPart<UFOLDLoadoutFragment>(Type).Items;
		Stock.Add({Actors.Medicine, 1, {}, 0});
		Stock.Add({Aid, 2, {}, 0});
		return FOLDNightShift::ConfigureResident(Type, FOLDNightShift::EResident::Merchant, nullptr);
	});
	Actors.Guard = Setup.Resolve<UFOLDCharacterDefinition>(TEXT("/Game/Characters/Definitions/DA_Warden"), [&](auto& Type)
	{
		Type.Name = NSLOCTEXT("FOLDSettlement", "Warden", "Смотритель");
		Type.Mesh = Watch->Mesh;
		Type.Animation = Watch->Animation;
		Type.Faction = FOLDTags::Settlers;
		for (const auto& Part : Watch->Fragments)
			if (Part && !Part->IsA<UFOLDLoadoutFragment>() && !Part->IsA<UFOLDCommunityFragment>())
				Type.Fragments.Add(DuplicateObject<UFOLDEntityFragment>(Part.Get(), &Type));
		auto& Patrol = AddPart<UFOLDCommunityFragment>(Type);
		Patrol.bGuard = true;
		Type.StartingRanks = Watch->StartingRanks;
		AddPart<UFOLDLoadoutFragment>(Type).Items.Add({Sidearm, 1, FOLDTags::MainHand, FMath::Min(6, Ballistics->Capacity)});
		return FOLDNightShift::ConfigureResident(Type, FOLDNightShift::EResident::Warden, WatchTalk);
	});
	for (auto* Type : {Actors.Hero, Actors.Guard, Actors.Medic, Actors.Trader})
	{
		if (!CheckResident(Type, Error))
		{
			if (Error.IsEmpty()) Error = FString::Printf(TEXT("Invalid settlement template %s"), *GetNameSafe(Type));
			return false;
		}
	}
	FRangeCast Storage;
	Storage.Map = Depot;
	Storage.Exit = Settlement;
	Storage.Medicine = Actors.Medicine;
	return PrepareRangeMap(Mode, Storage, Experience, Error) && PrepareRangeMap(Mode, Actors, Experience, Error);
}
