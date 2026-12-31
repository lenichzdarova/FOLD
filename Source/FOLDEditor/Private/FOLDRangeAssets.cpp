#include "FOLDRangeAssets.h"

#include "AI/FOLDTactics.h"
#include "Animation/AnimInstance.h"
#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/FOLDGameplayTags.h"
#include "Dialogue/FOLDDialogueDefinition.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Items/FOLDEconomy.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Items/FOLDLoadout.h"

namespace
{
	template<class T>
	T& Fragment(UFOLDEntityDefinition& Asset)
	{
		auto* Part = NewObject<T>(&Asset, NAME_None, RF_Transactional);
		Asset.Fragments.Add(Part);
		return *Part;
	}

	void HandSlots(UFOLDItemDefinition& Item)
	{
		auto& Equipment = Fragment<UFOLDEquipmentFragment>(Item);
		Equipment.Slots.AddTag(FOLDTags::MainHand);
		Equipment.Slots.AddTag(FOLDTags::OffHand);
	}

	void Attack(UFOLDWeaponFragment& Weapon, EFOLDCombatAction Action, const TCHAR* Skill,
		int32 Cost, float Range, int32 Minimum, int32 Maximum, int32 Shots = 1, int32 Accuracy = 0)
	{
		auto& Mode = Weapon.Modes.AddDefaulted_GetRef();
		Mode.Action = Action;
		Mode.Skill = FGameplayTag::RequestGameplayTag(FName(Skill));
		Mode.DamageType = FOLDTags::Physical;
		Mode.Cost = Cost;
		Mode.RangeInCells = Range;
		Mode.MinDamage = Minimum;
		Mode.MaxDamage = Maximum;
		Mode.Projectiles = Shots;
		Mode.Accuracy = Accuracy;
	}

	struct FRangeItems
	{
		UFOLDItemDefinition* Ammo = nullptr;
		UFOLDItemDefinition* Pistol = nullptr;
		UFOLDItemDefinition* Knife = nullptr;
		UFOLDItemDefinition* Vest = nullptr;
		UFOLDItemDefinition* Aid = nullptr;
		UFOLDItemDefinition* Antidote = nullptr;
		UFOLDLootTable* Loot = nullptr;

		bool Build(FOLDFoundation::FAssetSetup& Setup)
		{
			Ammo = Setup.Resolve<UFOLDItemDefinition>(TEXT("/Game/Items/DA_RangeRounds"), [](auto& Item)
			{
				Item.Mass = 2;
				Item.DisplayName = NSLOCTEXT("FOLDRange", "Ammo", "Пистолетные патроны");
				Item.MaxStackSize = 100;
				Item.bAmmunition = true;
				Fragment<UFOLDAmmunitionFragment>(Item).ResistanceAdjustment = -5;
				return true;
			});
			if (!Ammo || !Ammo->bAmmunition) return false;
			Pistol = Setup.Resolve<UFOLDItemDefinition>(TEXT("/Game/Items/DA_ServicePistol"), [this](auto& Item)
			{
				Item.Mass = 400;
				Item.DisplayName = NSLOCTEXT("FOLDRange", "Pistol", "Служебный пистолет");
				HandSlots(Item);
				auto& Gun = Fragment<UFOLDWeaponFragment>(Item);
				Gun.Ammunition = Ammo;
				Gun.Capacity = 12;
				const TCHAR* Skill = TEXT("Character.Skills.Combat.SmallGuns");
				Attack(Gun, EFOLDCombatAction::Shot, Skill, 3, 12.f, 4, 8);
				Attack(Gun, EFOLDCombatAction::Aimed, Skill, 4, 12.f, 4, 8);
				Attack(Gun, EFOLDCombatAction::Burst, Skill, 5, 8.f, 4, 8, 3, -15);
				return true;
			});
			Knife = Setup.Resolve<UFOLDItemDefinition>(TEXT("/Game/Items/DA_FieldKnife"), [](auto& Item)
			{
				Item.Mass = 100;
				Item.DisplayName = NSLOCTEXT("FOLDRange", "Knife", "Полевой нож");
				HandSlots(Item);
				auto& Blade = Fragment<UFOLDWeaponFragment>(Item);
				Attack(Blade, EFOLDCombatAction::Melee, TEXT("Character.Skills.Combat.MeleeWeapon"), 2, 1.5f, 3, 6);
				Attack(Blade, EFOLDCombatAction::Throw, TEXT("Character.Skills.Combat.Throwing"), 3, 6.f, 4, 9);
				return true;
			});
			Vest = Setup.Resolve<UFOLDItemDefinition>(TEXT("/Game/Items/DA_PaddedVest"), [](auto& Item)
			{
				Item.Mass = 900;
				Item.DisplayName = NSLOCTEXT("FOLDRange", "Vest", "Стёганый жилет");
				Fragment<UFOLDEquipmentFragment>(Item).Slots.AddTag(FOLDTags::BodyArmor);
				auto& Armor = Fragment<UFOLDArmorFragment>(Item);
				Armor.ArmorClass = 4;
				auto& Defense = Armor.Protection.Add(FOLDTags::Physical);
				Defense.Threshold = 1;
				Defense.Resistance = 15;
				return true;
			});
			Aid = Setup.Resolve<UFOLDItemDefinition>(TEXT("/Game/Items/DA_FirstAid"), [](auto& Item)
			{
				Item.Mass = 100;
				Item.DisplayName = NSLOCTEXT("FOLDRange", "Aid", "Перевязочный пакет");
				Item.MaxStackSize = 10;
				auto& AidUse = Fragment<UFOLDConsumableFragment>(Item);
				Item.UnitPrice = 10;
				AidUse.Healing = 10;
				AidUse.bTreatOthers = true;
				return true;
			});
			Antidote = Setup.Resolve<UFOLDItemDefinition>(TEXT("/Game/Items/DA_Antidote"), [](auto& Item)
			{
				Item.Mass = 15;
				Item.DisplayName = NSLOCTEXT("FOLDRange", "Antidote", "Противоядие");
				Item.MaxStackSize = 10;
				Fragment<UFOLDConsumableFragment>(Item).Cures.Add(EFOLDConditionType::Poison);
				return true;
			});
			if (!Pistol || !Knife || !Vest || !Aid || !Antidote) return false;
			Loot = Setup.Resolve<UFOLDLootTable>(TEXT("/Game/Items/LT_Checkpoint"), [this](auto& Table)
			{
				Table.Entries.AddDefaulted_GetRef().Item = Aid;
				auto& Rounds = Table.Entries.AddDefaulted_GetRef();
				Rounds.Item = Ammo;
				Rounds.Maximum = 8;
				return true;
			});
			return Loot && !Loot->Entries.IsEmpty();
		}
	};

	void Reply(FFOLDDialogueNode& Speech, const TCHAR* Text, FGuid Next)
	{
		auto& Option = Speech.Replies.AddDefaulted_GetRef();
		Option.ID = FGuid::NewGuid();
		Option.Text = FText::FromString(Text);
		Option.Next = Next;
	}

	bool Checkpoint(UFOLDDialogueDefinition& Program, UFOLDItemDefinition* Aid)
	{
		Program.Entry = FGuid::NewGuid();
		const auto Check = FGuid::NewGuid();
		const auto End = FGuid::NewGuid();
		const auto Fight = FGuid::NewGuid();
		const auto Reward = FGuid::NewGuid();
		auto& Intro = Program.Nodes.Add(Program.Entry);
		Intro.Speaker = NSLOCTEXT("FOLDRange", "Guard", "Часовой");
		Intro.Text = NSLOCTEXT("FOLDRange", "Challenge", "Склад закрыт. Кто разрешил вам пройти?");
		Reply(Intro, TEXT("[Речь] У меня распоряжение от врача. Нужны бинты."), Check);
		Reply(Intro, TEXT("Отойди от ворот. [Бой]"), Fight);
		Reply(Intro, TEXT("Я вернусь позже."), End);
		auto& Roll = Program.Nodes.Add(Check);
		Roll.Kind = EFOLDDialogueKind::Check;
		Roll.Chance.Source = EFOLDValue::Skill;
		Roll.Chance.Tag = FGameplayTag::RequestGameplayTag(TEXT("Character.Skills.Passive.Speech"));
		Roll.Next = Reward;
		Roll.Alternate = Fight;
		auto& Granted = Program.Nodes.Add(Reward);
		Granted.Kind = EFOLDDialogueKind::Effect;
		Granted.Effects.OncePerCampaign = FOLDTags::CheckpointReward;
		auto& XP = Granted.Effects.Actions.AddDefaulted_GetRef();
		XP.Kind = EFOLDChange::Experience;
		XP.Amount = 75;
		auto& Goods = Granted.Effects.Actions.AddDefaulted_GetRef();
		Goods.Kind = EFOLDChange::GiveItem;
		Goods.Item = Aid;
		Granted.Next = End;
		Program.Nodes.Add(End).Kind = EFOLDDialogueKind::End;
		auto& Combat = Program.Nodes.Add(Fight);
		Combat.Kind = EFOLDDialogueKind::End;
		Combat.Exit = EFOLDDialogueExit::Combat;
		return true;
	}

	bool Clinic(UFOLDDialogueDefinition& Program)
	{
		Program.Entry = FGuid::NewGuid();
		const auto End = FGuid::NewGuid();
		auto& Intro = Program.Nodes.Add(Program.Entry);
		Intro.Speaker = NSLOCTEXT("FOLDRange", "Medic", "Фельдшер");
		Intro.Text = NSLOCTEXT("FOLDRange", "Hint", "Попробуйте договориться с часовым. При ранении откройте «Вещи» и примените перевязочный пакет.");
		Reply(Intro, TEXT("Спасибо."), End);
		Program.Nodes.Add(End).Kind = EFOLDDialogueKind::End;
		return true;
	}

	bool Appearance(UFOLDCharacterDefinition& Type, const TCHAR* Rig)
	{
		const FString Root = TEXT("/Game/ControlRig/Characters/Mannequins/");
		const FString Mesh = Root + FString::Printf(TEXT("Meshes/SKM_%s.SKM_%s"), Rig, Rig);
		const FString Anim = Root + FString::Printf(TEXT("Animations/ABP_%s.ABP_%s_C"), Rig, Rig);
		Type.Mesh = LoadObject<USkeletalMesh>(nullptr, *Mesh);
		Type.Animation = LoadClass<UAnimInstance>(nullptr, *Anim);
		return !Type.Mesh.IsNull() && Type.Animation;
	}

	bool ValidateCharacter(UFOLDCharacterDefinition* Type, bool bSpeaker, FString& Error)
	{
		if (!Type) return false;
		FFOLDProgression Sheet;
		if (!Type->Mesh.LoadSynchronous() || !Type->Animation || !Type->BuildProgression(Sheet))
		{
			Error = FString::Printf(TEXT("Invalid mannequin or progression in %s"), *Type->GetName());
			return false;
		}
		if (bSpeaker)
		{
			const auto* Source = Cast<UFOLDDialogueFragment>(Type->FindFragment(UFOLDDialogueFragment::StaticClass()));
			if (!Source || Source->Offers.IsEmpty() || !Source->Offers[0].Dialogue) return false;
			TArray<FString> Errors, Warnings;
			if (!Source->Offers[0].Dialogue->Validate(Errors, Warnings))
			{
				Error = FString::Join(Errors, TEXT("\n"));
				return false;
			}
		}
		auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
		auto* Instance = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
		return Instance && !Instance->Inventory->Items().IsEmpty();
	}
}

bool FOLDFoundation::PrepareSandbox(EMode Mode, FString& Error)
{
	FAssetSetup Setup(Mode, Error);
	FRangeItems Items;
	if (!Items.Build(Setup))
	{
		if (Error.IsEmpty()) Error = TEXT("Check the range inventory and loot definitions");
		return false;
	}
	auto* GuardTalk = Setup.Resolve<UFOLDDialogueDefinition>(TEXT("/Game/Dialogues/DLG_Checkpoint"),
		[&Items](auto& Program) { return Checkpoint(Program, Items.Aid); });
	auto* MedicTalk = Setup.Resolve<UFOLDDialogueDefinition>(TEXT("/Game/Dialogues/DLG_Clinic"), Clinic);
	if (!GuardTalk || !MedicTalk) return false;
	FRangeCast Characters;
	const auto Guns = FGameplayTag::RequestGameplayTag(TEXT("Character.Skills.Combat.SmallGuns"));
	Characters.Hero = Setup.Resolve<UFOLDCharacterDefinition>(TEXT("/Game/Characters/Definitions/DA_RangeHero"),
		[&](UFOLDCharacterDefinition& Type)
	{
		Type.Name = NSLOCTEXT("FOLDRange", "Hero", "Курьер");
		Type.StartingRanks.Add(Guns, 75);
		Type.StartingRanks.Add(FGameplayTag::RequestGameplayTag(TEXT("Character.Skills.Passive.Speech")), 60);
		auto& Gear = Fragment<UFOLDLoadoutFragment>(Type);
		Gear.Items.Add({Items.Pistol, 1, FOLDTags::MainHand, 12});
		Gear.Items.Add({Items.Knife, 1, FOLDTags::OffHand, 0});
		Gear.Items.Add({Items.Vest, 1, FOLDTags::BodyArmor, 0});
		Gear.Items.Add({Items.Ammo, 24, {}, 0});
		Gear.Items.Add({Items.Aid, 3, {}, 0});
		Gear.Items.Add({Items.Antidote, 1, {}, 0});
		return Appearance(Type, TEXT("Manny"));
	});
	Characters.Guard = Setup.Resolve<UFOLDCharacterDefinition>(TEXT("/Game/Characters/Definitions/DA_CheckpointGuard"),
		[&](UFOLDCharacterDefinition& Type)
	{
		Type.Name = NSLOCTEXT("FOLDRange", "Guard", "Часовой");
		Type.StartingRanks.Add(Guns, 55);
		Fragment<UFOLDDialogueFragment>(Type).Offers.AddDefaulted_GetRef().Dialogue = GuardTalk;
		Fragment<UFOLDTacticsFragment>(Type).Aggression = 0.9f;
		auto& Gear = Fragment<UFOLDLoadoutFragment>(Type);
		Gear.Items.Add({Items.Pistol, 1, FOLDTags::MainHand, 6});
		Gear.Items.Add({Items.Ammo, 12, {}, 0});
		auto& Prize = Fragment<UFOLDDefeatRewardFragment>(Type);
		Prize.Experience = 100;
		Prize.Loot = Items.Loot;
		return Appearance(Type, TEXT("Quinn"));
	});
	Characters.Medic = Setup.Resolve<UFOLDCharacterDefinition>(TEXT("/Game/Characters/Definitions/DA_FieldMedic"),
		[&](UFOLDCharacterDefinition& Type)
	{
		Type.Name = NSLOCTEXT("FOLDRange", "Medic", "Фельдшер");
		Fragment<UFOLDCharacterFeaturesFragment>(Type).Components = {UFOLDDialogueParticipantComponent::StaticClass()};
		Fragment<UFOLDDialogueFragment>(Type).Offers.AddDefaulted_GetRef().Dialogue = MedicTalk;
		Fragment<UFOLDLoadoutFragment>(Type).Items.Add({Items.Aid, 5, {}, 0});
		return Appearance(Type, TEXT("Manny"));
	});
	if (!ValidateCharacter(Characters.Hero, false, Error) || !ValidateCharacter(Characters.Guard, true, Error)
		|| !ValidateCharacter(Characters.Medic, true, Error))
	{
		if (Error.IsEmpty()) Error = TEXT("Check character loadouts, dialogues and mannequin asset paths");
		return false;
	}
	auto* Experience = LoadObject<UFOLDExperienceDefinition>(nullptr,
		TEXT("/Game/Core/Experiences/EXP_TestGameplay.EXP_TestGameplay"));
	if (!Experience || !Experience->bEnableCombatCommands)
	{
		Error = TEXT("EXP_TestGameplay must enable combat commands");
		return false;
	}
	return PrepareRangeMap(Mode, Characters, *Experience, Error)
		&& PrepareSettlement(Mode, Setup, *Experience, Error);
}
