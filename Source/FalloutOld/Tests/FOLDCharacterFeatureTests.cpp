#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FOLDCharacterFeatures.h"
#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDUnarmedAttack.h"
#include "Combat/FOLDAttackOptions.h"
#include "Combat/FOLDCombatPlan.h"
#include "Combat/FOLDCombatRules.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Core/FOLDActorsDataStorage.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Entities/FOLDEntitySpawnSubsystem.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityCombat.h"
#include "GameplayAbilities/Abilities/FOLDInteractionAbilities.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "GameplayAbilitySpec.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDEconomy.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Items/FOLDLoadout.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

namespace
{
	UFOLDCharacterFeaturesFragment* AddFeatures(UFOLDCharacterDefinition& Type)
	{
		auto* Features = NewObject<UFOLDCharacterFeaturesFragment>(&Type);
		Type.Fragments.Add(Features);
		return Features;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDFeatureAssemblyTest, "FOLD.Character.FeatureAssembly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDFeatureAssemblyTest::RunTest(const FString& Parameters)
{
	auto* GI = NewObject<UGameInstance>();
	auto* Registry = NewObject<UFOLDEntitySubsystem>(GI);
	auto* Type = NewObject<UFOLDCharacterDefinition>();
	AddFeatures(*Type)->Components = {UFOLDDialogueParticipantComponent::StaticClass(), UFOLDEquipmentUserComponent::StaticClass()};
	auto* Empty = NewObject<UFOLDCharacterDefinition>();
	AddFeatures(*Empty);
	auto* Speaker = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
	auto* Silent = Registry->ResolveCharacter(FGuid::NewGuid(), Empty);
	auto* Legacy = Registry->ResolveCharacter(FGuid::NewGuid(), NewObject<UFOLDCharacterDefinition>());
	if (!TestTrue(TEXT("Three valid definitions"), Speaker && Silent && Legacy)) return false;
	auto* Storage = NewObject<UFOLDActorsDataStorage>(GI);
	for (int32 Visit = 0; Visit < 2; ++Visit)
	{
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("World"), World)) return false;
		World->SetGameInstance(GI);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		ON_SCOPE_EXIT
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		};
		auto* Spawn = World->GetSubsystem<UFOLDEntitySpawnSubsystem>();
		auto* Combat = World->GetSubsystem<UFOLDCombatSubsystem>();
		if (!TestTrue(TEXT("World services"), Spawn && Combat)) return false;
		auto* First = Spawn->SpawnCharacter(Speaker, nullptr, FTransform::Identity);
		auto* Second = Spawn->SpawnCharacter(Silent, nullptr, FTransform(FVector(300, 0, 0)));
		auto* Third = Spawn->SpawnCharacter(Legacy, nullptr, FTransform(FVector(600, 0, 0)));
		if (!TestTrue(TEXT("Three avatars"), First && Second && Third)) return false;
		TestTrue(TEXT("Repeated installation"), UFOLDCharacterFeaturesFragment::Install(*First));
		TestTrue(TEXT("One class with different components"), First->GetClass() == Second->GetClass()
			&& First->FindComponentByClass<UFOLDDialogueParticipantComponent>()
			&& First->FindComponentByClass<UFOLDEquipmentUserComponent>()
			&& !First->FindComponentByClass<UFOLDWeaponUserComponent>() && !First->FindComponentByClass<UFOLDBarterComponent>());
		TestEqual(TEXT("No duplicate after binding twice"), TInlineComponentArray<UFOLDCharacterFeatureComponent*>(First).Num(), 2);
		TestNull(TEXT("An explicit empty list has no optional components"), Second->FindComponentByClass<UFOLDCharacterFeatureComponent>());
		TestEqual(TEXT("Old assets use the configured set"), TInlineComponentArray<UFOLDCharacterFeatureComponent*>(Third).Num(),
			GetDefault<UFOLDCharacterFeatureSettings>()->DefaultComponents.Num());
		TestTrue(TEXT("No implicit attack for empty or partial definitions"),
			FFOLDAttackOptions(*First).Modes().IsEmpty() && FFOLDAttackOptions(*Second).Modes().IsEmpty());
		TestTrue(TEXT("Legacy unarmed mode"), FFOLDAttackOptions(*Third).Find(EFOLDCombatAction::Default)
			== &GetDefault<UFOLDCombatRules>()->Unarmed);
		TestTrue(TEXT("Live equipment policy matches the installed components"), Speaker->Inventory->SupportsEquipment()
			&& !Speaker->Inventory->SupportsWeapons() && !Silent->Inventory->SupportsEquipment() && Legacy->Inventory->SupportsWeapons());
		FFOLDCombatChoice Choice;
		Choice.Action = EFOLDCombatAction::SwitchHand;
		FFOLDCombatPlan Plan;
		TestTrue(TEXT("Command preview denies missing feature"),
			Plan.Build(*Combat, *Second, nullptr, Choice) == EFOLDActionResult::RequirementsNotMet);
		TMap<FGuid, TWeakObjectPtr<AActor>> Actors;
		Actors.Add(Speaker->GetInstanceID(), First);
		if (!TestTrue(TEXT("Capture avatar"), Storage->StoreActors(Actors))) return false;
		const auto Saved = Storage->GetActorData(Speaker->GetInstanceID());
		TestTrue(TEXT("Snapshot stays restorable"), Saved.IsRestorable());
		for (const auto& Entry : Saved.Components)
			TestFalse(TEXT("Definition-owned features are not serialized"), Entry.ComponentSubtype->IsChildOf(UFOLDCharacterFeatureComponent::StaticClass()));
		if (auto* Gear = First->FindComponentByClass<UFOLDEquipmentUserComponent>()) Gear->DestroyComponent();
		TestFalse(TEXT("Removed component no longer offers the operation"), Speaker->Inventory->SwitchHand());
		First->Destroy();
		TestTrue(TEXT("Without an avatar the definition applies"), Speaker->Inventory->SupportsEquipment());
		Second->Destroy();
		Third->Destroy();
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDFeatureRulesTest, "FOLD.Character.FeatureRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDFeatureRulesTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Empty = NewObject<UFOLDCharacterDefinition>();
	AddFeatures(*Empty);
	auto* Limited = NewObject<UFOLDCharacterDefinition>();
	AddFeatures(*Limited)->Components = {UFOLDEquipmentUserComponent::StaticClass(), UFOLDBarterComponent::StaticClass()};
	auto* Carrier = Registry->ResolveCharacter(FGuid::NewGuid(), Empty);
	auto* Buyer = Registry->ResolveCharacter(FGuid::NewGuid(), Limited);
	auto* Seller = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	if (!TestTrue(TEXT("Instances without avatars"), Carrier && Buyer && Seller)) return false;
	auto* Suit = NewObject<UFOLDItemDefinition>();
	Suit->Slot = FOLDTags::BodyArmor;
	auto* Pistol = NewObject<UFOLDItemDefinition>();
	Pistol->Slot = FOLDTags::MainHand;
	Pistol->Fragments.Add(NewObject<UFOLDWeaponFragment>(Pistol));
	auto* Armor = Registry->CreateItem(Suit, 1);
	auto* Gun = Registry->CreateItem(Pistol, 1);
	if (!TestTrue(TEXT("Backpacks still work"), Carrier->AddItem(Armor) && Buyer->AddItem(Gun))) return false;
	TestFalse(TEXT("Cannot switch hands"), Carrier->Inventory->SwitchHand());
	TestFalse(TEXT("Cannot equip armor"), Carrier->Inventory->Equip(Armor));
	TestFalse(TEXT("Reject weapon in preview"), Buyer->Inventory->CanEquip(Gun));
	TestFalse(TEXT("Reject weapon on commit"), Buyer->Inventory->EquipIn(Gun, FOLDTags::MainHand));
	TestTrue(TEXT("No weapon consumed or equipped"), !Buyer->Inventory->Gear().Weapon() && Buyer->CountItems(Pistol) == 1);
	TestFalse(TEXT("Barter requires seller feature"), UFOLDEconomy::Trade(Buyer->Inventory, Carrier->Inventory, {Gun}, {Armor}));
	TestFalse(TEXT("Barter requires buyer feature"), UFOLDEconomy::Trade(Carrier->Inventory, Buyer->Inventory, {Armor}, {Gun}));
	TestTrue(TEXT("Denied trade preserves ownership"), Carrier->CountItems(Suit) == 1 && Buyer->CountItems(Pistol) == 1);
	TestTrue(TEXT("Loot does not require barter"), Seller->Inventory->Exchange(Carrier->Inventory, {}, {Armor}));
	TestTrue(TEXT("Can trade a weapon without wielding it"), UFOLDEconomy::Trade(Buyer->Inventory, Seller->Inventory, {Gun}, {Armor}));
	TestTrue(TEXT("Equipment without weapons"), Buyer->Inventory->Equip(Armor) && Seller->Inventory->Equip(Gun));

	auto* Bad = NewObject<UFOLDCharacterDefinition>();
	auto* Features = AddFeatures(*Bad);
	Features->Components.Add(UFOLDWeaponUserComponent::StaticClass());
	const FGuid ID = FGuid::NewGuid();
	TestNull(TEXT("Weapons require equipment"), Registry->ResolveCharacter(ID, Bad));
	Features->Components = {UFOLDEquipmentUserComponent::StaticClass(), UFOLDEquipmentUserComponent::StaticClass()};
	TestNull(TEXT("Duplicate feature"), Registry->ResolveCharacter(ID, Bad));
	Features->Components.Pop();
	AddFeatures(*Bad);
	TestNull(TEXT("Duplicate list"), Registry->ResolveCharacter(ID, Bad));
	Bad->Fragments.Pop();
	Features->Components.Add(nullptr);
	TestNull(TEXT("Empty list entry"), Registry->ResolveCharacter(ID, Bad));
	Features->Components.Pop();
	auto* Starting = NewObject<UFOLDLoadoutFragment>(Bad);
	Bad->Fragments.Add(Starting);
	Starting->Items.Add({Pistol, 1, FOLDTags::MainHand, 0});
	TestNull(TEXT("Cannot start with a prohibited weapon equipped"), Registry->ResolveCharacter(ID, Bad));
	TestNull(TEXT("No partial character"), Registry->FindCharacter(ID));
#if WITH_EDITOR
	FDataValidationContext Invalid;
	TestTrue(TEXT("Editor catches incompatible loadout"), Bad->IsDataValid(Invalid) == EDataValidationResult::Invalid);
#endif
	Starting->Items[0].Slot = {};
	const auto* Corrected = Registry->ResolveCharacter(ID, Bad);
	TestTrue(TEXT("Same item is legal in the backpack"), Corrected && Corrected->CountItems(Pistol) == 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDFeatureDependencyTest, "FOLD.Character.FeatureDependencies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDFeatureDependencyTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Legacy = NewObject<UFOLDCharacterDefinition>();
	auto* Explicit = NewObject<UFOLDCharacterDefinition>();
	AddFeatures(*Explicit);
	auto& Defaults = GetMutableDefault<UFOLDCharacterFeatureSettings>()->DefaultComponents;
	auto& Requires = GetMutableDefault<UFOLDEquipmentUserComponent>()->RequiredFeatures;
	const auto Original = Defaults;
	const auto OriginalRequirements = Requires;
	ON_SCOPE_EXIT
	{
		Defaults = Original;
		Requires = OriginalRequirements;
	};
	Defaults = {UFOLDWeaponUserComponent::StaticClass()};
	const FGuid ID = FGuid::NewGuid();
	TestNull(TEXT("Missing dependency in defaults"), Registry->ResolveCharacter(ID, nullptr));
	TestNull(TEXT("A definition without a fragment uses the same validation"), Registry->ResolveCharacter(ID, Legacy));
	TestNull(TEXT("Failure leaves registry untouched"), Registry->FindCharacter(ID));
	TestNotNull(TEXT("Explicit empty overrides broken defaults"), Registry->ResolveCharacter(FGuid::NewGuid(), Explicit));
	Defaults.Add(UFOLDEquipmentUserComponent::StaticClass());
	Requires.Add(UFOLDWeaponUserComponent::StaticClass());
	FString Error;
	TestTrue(TEXT("Indirect cycle reported"), !UFOLDCharacterFeaturesFragment::Validate(Legacy, Error)
		&& Error.Contains(TEXT("Cyclic")));
	Requires = {UFOLDBarterComponent::StaticClass()};
	TestNull(TEXT("Transitive requirement missing"), Registry->ResolveCharacter(ID, Legacy));
	Defaults.Add(UFOLDBarterComponent::StaticClass());
	const auto* Restored = Registry->ResolveCharacter(ID, Legacy);
	TestTrue(TEXT("Reverse dependency order accepted"), Restored && Restored->Inventory->SupportsWeapons()
		&& !UFOLDCharacterFeaturesFragment::Supports(*Restored, UFOLDUnarmedAttackComponent::StaticClass()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDAttackOptionsTest, "FOLD.Combat.AttackOptions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDAttackOptionsTest::RunTest(const FString& Parameters)
{
	auto* GI = NewObject<UGameInstance>();
	auto* Registry = NewObject<UFOLDEntitySubsystem>(GI);
	auto* Type = NewObject<UFOLDCharacterDefinition>();
	auto* Features = AddFeatures(*Type);
	auto* Attack = NewObject<UFOLDUnarmedAttackFragment>(Type);
	Type->Fragments.Add(Attack);
	Attack->Mode = GetDefault<UFOLDCombatRules>()->Unarmed;
	const FGuid ID = FGuid::NewGuid();
	TestNull(TEXT("Override needs a provider"), Registry->ResolveCharacter(ID, Type));
	Features->Components = {UFOLDUnarmedAttackComponent::StaticClass()};
	Attack->Mode.Cost = 0;
	TestNull(TEXT("Invalid cost"), Registry->ResolveCharacter(ID, Type));
	Attack->Mode.Cost = 4;
	Attack->Mode.RangeInCells = 2.5f;
	Attack->Mode.Action = EFOLDCombatAction::Shot;
	TestNull(TEXT("Cannot replace intrinsic attack with a shot"), Registry->ResolveCharacter(ID, Type));
	Attack->Mode.Action = EFOLDCombatAction::Unarmed;
	Type->Fragments.Add(NewObject<UFOLDUnarmedAttackFragment>(Type));
	TestNull(TEXT("Duplicate override"), Registry->ResolveCharacter(ID, Type));
	Type->Fragments.Pop();
	auto* Brawler = Registry->ResolveCharacter(ID, Type);
	auto* ArmedType = NewObject<UFOLDCharacterDefinition>();
	AddFeatures(*ArmedType)->Components = {UFOLDWeaponUserComponent::StaticClass(), UFOLDEquipmentUserComponent::StaticClass()};
	auto* Armed = Registry->ResolveCharacter(FGuid::NewGuid(), ArmedType);
	if (!TestTrue(TEXT("Valid definitions"), Brawler && Armed)) return false;
	auto* Knife = NewObject<UFOLDItemDefinition>();
	Knife->Slot = FOLDTags::MainHand;
	auto* Weapon = NewObject<UFOLDWeaponFragment>(Knife);
	Knife->Fragments.Add(Weapon);
	Weapon->Modes.Add(Attack->Mode);
	auto Melee = Attack->Mode;
	Melee.Action = EFOLDCombatAction::Melee;
	Weapon->Modes.Add(Melee);
	Weapon->Modes.Add(Melee);
	auto* Held = Registry->CreateItem(Knife);
	if (!TestTrue(TEXT("Equip weapon"), Armed->AddItem(Held) && Armed->Inventory->Equip(Held))) return false;

	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World"), World)) return false;
	World->SetGameInstance(GI);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};
	auto* Spawn = World->GetSubsystem<UFOLDEntitySpawnSubsystem>();
	if (!TestNotNull(TEXT("Spawn service"), Spawn)) return false;
	auto* First = Spawn->SpawnCharacter(Brawler, nullptr, FTransform::Identity);
	auto* Second = Spawn->SpawnCharacter(Armed, nullptr, FTransform(FVector(300, 0, 0)));
	if (!TestTrue(TEXT("Both avatars"), First && Second)) return false;
	const FFOLDAttackOptions Natural(*First);
	TestTrue(TEXT("Per-character mode is also the default"), Natural.Modes().Num() == 1
		&& Natural.Find(EFOLDCombatAction::Unarmed) == &Attack->Mode && Natural.Find(EFOLDCombatAction::Default) == &Attack->Mode);
	const FFOLDAttackOptions Equipped(*Second);
	TestTrue(TEXT("Weapon cannot supply unarmed or duplicate a choice"), Equipped.Modes().Num() == 1
		&& !Equipped.Find(EFOLDCombatAction::Unarmed) && Equipped.Find(EFOLDCombatAction::Default) == &Weapon->Modes[1]);
	auto* Equipment = Second->FindComponentByClass<UFOLDEquipmentUserComponent>();
	auto* Unarmed = First->FindComponentByClass<UFOLDUnarmedAttackComponent>();
	if (!TestTrue(TEXT("Installed components"), Equipment && Unarmed)) return false;
	Equipment->DestroyComponent();
	Unarmed->DestroyComponent();
	TestTrue(TEXT("Removed prerequisite blocks dependent action"), !Armed->Inventory->SupportsWeapons()
		&& FFOLDAttackOptions(*Second).Modes().IsEmpty() && Armed->Inventory->Gear().Weapon() == Held);
	TestFalse(TEXT("Removed intrinsic attack has no fallback"), FFOLDAttackOptions(*First).Find(EFOLDCombatAction::Default) != nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDActiveAttackTest, "FOLD.Abilities.ActiveHand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDActiveAttackTest::RunTest(const FString& Parameters)
{
	auto* GI = NewObject<UGameInstance>();
	auto* Registry = NewObject<UFOLDEntitySubsystem>(GI);
	auto* Type = NewObject<UFOLDCharacterDefinition>();
	AddFeatures(*Type)->Components = {UFOLDUnarmedAttackComponent::StaticClass(), UFOLDWeaponUserComponent::StaticClass(),
		UFOLDEquipmentUserComponent::StaticClass()};
	auto* Hero = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World"), World)) return false;
	World->SetGameInstance(GI);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};
	auto* Spawn = World->GetSubsystem<UFOLDEntitySpawnSubsystem>();
	auto* Actor = Spawn && Hero ? Spawn->SpawnCharacter(Hero, nullptr, FTransform::Identity) : nullptr;
	if (!TestNotNull(TEXT("Avatar"), Actor)) return false;
	auto* ASC = CastChecked<UFOLDAbilitySystemComponent>(Actor->GetAbilitySystemComponent());
	ASC->InitializeCharacter(*Actor);
	auto& Inventory = *Hero->Inventory;
	Inventory.BindAbilities(ASC);
	const auto Utility = ASC->GiveAbility(FGameplayAbilitySpec(UFOLDGameplayAbilityCombat::StaticClass(), 1));
	auto Find = [ASC](EFOLDCombatAction Action)
	{
		FFOLDCombatChoice Choice;
		Choice.Action = Action;
		return ASC->FindCombatSpec(Choice);
	};
	auto Matches = [&](EFOLDCombatAction Action, const UObject* Source, FGameplayTag Tag)
	{
		const auto* Spec = Find(Action);
		const auto* Default = Find(EFOLDCombatAction::Default);
		return Spec && Default && Spec->Handle == Default->Handle && Spec->SourceObject.Get() == Source
			&& Spec->Ability->GetAssetTags().HasTagExact(Tag);
	};
	auto CountAttacks = [ASC]()
	{
		int32 Count = 0;
		for (const auto& Spec : ASC->GetActivatableAbilities())
			if (Spec.Ability && Spec.Ability->IsA<UFOLDGameplayAbilityAttack>()) ++Count;
		return Count;
	};
	TestNull(TEXT("Utility commands cannot perform attacks"), Find(EFOLDCombatAction::Unarmed));
	ASC->BindAttacks(&Inventory);
	if (!TestTrue(TEXT("Bare hand uses the hero"), Matches(EFOLDCombatAction::Unarmed, Hero, FOLDTags::UnarmedAttack))) return false;
	const auto Bare = Find(EFOLDCombatAction::Unarmed)->Handle;
	ASC->BindAttacks(&Inventory);
	TestTrue(TEXT("Rebinding is idempotent"), CountAttacks() == 1 && ASC->FindAbilitySpecFromHandle(Bare));
	auto* Knife = NewObject<UFOLDItemDefinition>();
	auto* Slots = NewObject<UFOLDEquipmentFragment>(Knife);
	Slots->Slots.AddTag(FOLDTags::MainHand);
	Slots->Slots.AddTag(FOLDTags::OffHand);
	Knife->Fragments.Add(Slots);
	auto* Blade = NewObject<UFOLDWeaponFragment>(Knife);
	Knife->Fragments.Add(Blade);
	auto Mode = GetDefault<UFOLDCombatRules>()->Unarmed;
	Mode.Action = EFOLDCombatAction::Melee;
	Blade->Modes.Add(Mode);
	Mode.Action = EFOLDCombatAction::Throw;
	Blade->Modes.Add(Mode);
	Knife->Abilities = NewObject<UFOLDAbilitySet>();
	Knife->Abilities->Abilities = {UFOLDGameplayAbilityWeaponAttack::StaticClass()};
	FString Error;
	TestFalse(TEXT("An attack cannot be a passive grant"), Knife->Abilities->ValidateConfiguration(Error));
	Knife->Abilities->Abilities = {UFOLDInspectInteraction::StaticClass()};
	auto* First = Registry->CreateItem(Knife);
	auto* Second = Registry->CreateItem(Knife);
	if (!TestTrue(TEXT("Place both items in backpack"), Hero->AddItem(First) && Hero->AddItem(Second))) return false;
	TestTrue(TEXT("Inactive weapon does not replace fist"), Inventory.EquipIn(Second, FOLDTags::OffHand)
		&& ASC->FindAbilitySpecFromHandle(Bare) && !Find(EFOLDCombatAction::Melee));
	const auto* Passive = ASC->FindAbilitySpecFromClass(UFOLDInspectInteraction::StaticClass());
	if (!TestNotNull(TEXT("Passive equipment ability"), Passive)) return false;
	const auto PassiveHandle = Passive->Handle;
	if (!TestTrue(TEXT("Active weapon replaces fist"), Inventory.EquipIn(First, FOLDTags::MainHand)
		&& !ASC->FindAbilitySpecFromHandle(Bare) && !Find(EFOLDCombatAction::Unarmed)
		&& !FFOLDAttackOptions(*Actor).Find(EFOLDCombatAction::Unarmed)
		&& Matches(EFOLDCombatAction::Melee, First, FOLDTags::WeaponAttack)
		&& Matches(EFOLDCombatAction::Throw, First, FOLDTags::WeaponAttack))) return false;
	const auto OldWeapon = Find(EFOLDCombatAction::Melee)->Handle;
	TestTrue(TEXT("Switch between two instances of the same type"), Inventory.SwitchHand()
		&& Matches(EFOLDCombatAction::Melee, Second, FOLDTags::WeaponAttack) && !ASC->FindAbilitySpecFromHandle(OldWeapon));
	TestTrue(TEXT("Passive stays equipped"), ASC->FindAbilitySpecFromHandle(PassiveHandle) && CountAttacks() == 1);
	{
		FScopedAbilityListLock Lock(*ASC);
		TestTrue(TEXT("Changes during GAS activation"), Inventory.SwitchHand() && Inventory.SwitchHand());
	}
	TestTrue(TEXT("Queued grants converge on the final source"), CountAttacks() == 1
		&& Matches(EFOLDCombatAction::Melee, Second, FOLDTags::WeaponAttack));
	TestTrue(TEXT("Throw leaves a bare hand"), Inventory.ThrowWeapon(Second) && !Find(EFOLDCombatAction::Throw)
		&& Matches(EFOLDCombatAction::Unarmed, Hero, FOLDTags::UnarmedAttack) && Inventory.Gear().OtherHand() == FOLDTags::MainHand);
	TestTrue(TEXT("Original weapon still usable"), Inventory.SwitchHand()
		&& Matches(EFOLDCombatAction::Melee, First, FOLDTags::WeaponAttack));
	ASC->BindAttacks(nullptr);
	TestTrue(TEXT("Unbind revokes only the active attack"), CountAttacks() == 0 && ASC->FindAbilitySpecFromHandle(Utility)
		&& ASC->FindAbilitySpecFromHandle(PassiveHandle));
	ASC->BindAttacks(&Inventory);
	TestTrue(TEXT("Recreate from equipment"), Matches(EFOLDCombatAction::Melee, First, FOLDTags::WeaponAttack));
	TestTrue(TEXT("Unequip restores the fist"), Inventory.Unequip(FOLDTags::MainHand)
		&& Matches(EFOLDCombatAction::Unarmed, Hero, FOLDTags::UnarmedAttack) && CountAttacks() == 1);
	auto* Unarmed = Actor->FindComponentByClass<UFOLDUnarmedAttackComponent>();
	if (!TestNotNull(TEXT("Innate component"), Unarmed)) return false;
	Unarmed->DestroyComponent();
	TestTrue(TEXT("No component means no implicit attack"), !Find(EFOLDCombatAction::Default) && CountAttacks() == 0);
	TestTrue(TEXT("Utility command survives"), Find(EFOLDCombatAction::SwitchHand) != nullptr);
	ASC->BindAttacks(nullptr);
	Inventory.BindAbilities(nullptr);
	return true;
}
#endif
