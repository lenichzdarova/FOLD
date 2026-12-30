#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDPerkCatalog.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/GameInstance.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Misc/AutomationTest.h"
#include "Rules/FOLDRuleChanges.h"
#include "Rules/FOLDRuleScope.h"
#include "SaveGame/FOLDSaveGame.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDIndividualTest, "FOLD.Character.Individual",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDIndividualTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Type = NewObject<UFOLDCharacterDefinition>();
	Type->Name = NSLOCTEXT("FOLDTest", "Local", "Житель");
	Type->Age = 42;
	Type->Appearance.Beard = TEXT("Short");
	Type->PerkCatalog = NewObject<UFOLDPerkCatalog>();
	Type->Traits.AddTag(FOLDTags::Inspect);
	Type->PerkCatalog->Traits.Add(FOLDTags::Inspect).Special.Charisma = 1;
	FFOLDCharacterDraft First;
	auto& One = First.Personal;
	One.Identity.Name = TEXT("Лия");
	One.Identity.Age = 21;
	One.Appearance.Beard = TEXT("Bare");
	One.Appearance.Portrait = TEXT("PartyHUD.Medic");
	One.bOverrideTraits = true;
	FFOLDCharacterDraft Second;
	auto& Two = Second.Personal;
	Two.Identity.Name = TEXT("Макар");
	Two.Appearance.Portrait = TEXT("PartyHUD.Courier");
	const auto Skill = GetDefault<UFOLDProgressionSettings>()->Skills[0].Skill;
	Second.Attributes.Agility = 8;
	Second.TaggedSkills.AddTag(Skill);
	auto* B = Registry->ResolveIndividual(FGuid::NewGuid(), Type, Second, true);
	auto* A = Registry->ResolveIndividual(FGuid::NewGuid(), Type, First);
	auto* Original = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
	if (!A || !B || !Original) return false;
	TestTrue(TEXT("Individual NPC allocation with one tagged skill"),
		B->Progression.Attributes.Agility == 8 && A->Progression.Attributes.Agility == Type->Attributes.Agility
		&& B->ReadStats().Skills.FindRef(Skill) > A->ReadStats().Skills.FindRef(Skill));
	TestTrue(TEXT("Independent values"), A->Identity().Age == 21 && B->Identity().Age == 42
		&& A->Appearance().Beard == TEXT("Bare") && B->Appearance().Beard == TEXT("Short")
		&& A->Appearance().Portrait != B->Appearance().Portrait);
	TestTrue(TEXT("Explicit empty vs inherited trait"), A->ReadStats().Attributes.Charisma == 5
		&& B->ReadStats().Attributes.Charisma == 6 && FFOLDRuleScope(A).Snapshot().Hero.Traits.IsEmpty()
		&& FFOLDRuleScope(B).Snapshot().Hero.Traits == Type->Traits);
	A->Snapshot.Individual.Identity.Name = TEXT("Ника");
	TestTrue(TEXT("Resolve existing ignores initialization"), Registry->ResolveIndividual(A->GetInstanceID(), Type, Second, true) == A
		&& A->DisplayName().ToString() == TEXT("Ника") && B->DisplayName().ToString() == TEXT("Макар")
		&& Original->DisplayName().IdenticalTo(Type->Name) && Type->Age == 42 && Type->Appearance.Portrait.IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDStatsTest, "FOLD.Progression.Special",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDStatsTest::RunTest(const FString& Parameters)
{
	auto* Settings = GetDefault<UFOLDProgressionSettings>();
	const auto Guns = FGameplayTag::RequestGameplayTag(TEXT("Character.Skills.Combat.SmallGuns"));
	FFOLDProgression Sheet;
	Sheet.TaggedSkills.AddTag(Guns);
	if (!TestTrue(TEXT("Create tagged skill"), Settings->Initialize(Sheet))) return false;
	const auto Base = Settings->Evaluate(Sheet, Sheet.Attributes);
	TestTrue(TEXT("Baseline"), Base.StartingHealth == 30 && Base.ActionPoints == 7 && Base.Sequence == 10);
	TestTrue(TEXT("Derived values"), Base.CarryWeight == 150 && Base.ArmorClass == 5 && Base.HealingRate == 1
		&& Base.MeleeDamage == 1 && Base.CriticalChance == 5 && Base.CompanionLimit == 2
		&& Base.PoisonResistance == 25 && Base.RadiationResistance == 10);
	TestEqual(TEXT("Tagged bonus"), Base.Skills.FindRef(Guns), 45);
	TestTrue(TEXT("Train tagged skill"), Sheet.GainExperience(1000) && Sheet.Train(Guns));
	auto Buffed = Sheet.Attributes;
	Buffed.Agility = 6;
	const auto Effective = Settings->Evaluate(Sheet, Buffed);
	TestTrue(TEXT("Skill tracks effective agility"), Effective.Skills.FindRef(Guns) == 51 && Effective.ActionPoints == 8);
	TestTrue(TEXT("Removing modifier preserves training"), Sheet.Skills.FindRef(Guns) == 47 && Sheet.SkillPoints == 14 && Sheet.IsValid());
	TestEqual(TEXT("Agility does not affect sequence"), Effective.Sequence, Base.Sequence);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDSkillBudgetTest, "FOLD.Progression.SkillBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDSkillBudgetTest::RunTest(const FString& Parameters)
{
	const auto Skill = FGameplayTag::RequestGameplayTag(TEXT("Character.Skills.Passive.Speech"));
	FFOLDProgression Sheet;
	Sheet.StartingSkills.Add(Skill, 99);
	Sheet.Skills = Sheet.StartingSkills;
	TestTrue(TEXT("Large XP award"), Sheet.GainExperience(4851000) && Sheet.Level() == 99);
	int32 ExpectedCost = 0;
	for (int32 Rank = 99; Rank < 300; ++Rank)
	{
		const int32 Price = Rank < 100 ? 1 : Rank < 125 ? 2 : Rank < 150 ? 3 : Rank < 175 ? 4 : Rank < 200 ? 5 : 6;
		ExpectedCost += Price;
		if (!TestTrue(TEXT("Quote matches debit"), Sheet.TrainingPrice(Skill) == Price && Sheet.Train(Skill)
			&& Sheet.SkillPoints == 98 * 15 - ExpectedCost)) return false;
	}
	TestTrue(TEXT("Cap reached"), !Sheet.Train(Skill) && Sheet.IsValid());
	++Sheet.SkillPoints;
	TestFalse(TEXT("Reject forged budget"), Sheet.IsValid());

	FFOLDProgression Tagged;
	Tagged.StartingSkills.Add(Skill, 299);
	Tagged.Skills = Tagged.StartingSkills;
	Tagged.TaggedSkills.AddTag(Skill);
	TestTrue(TEXT("Partial final rank"), Tagged.GainExperience(1000) && Tagged.Train(Skill)
		&& Tagged.Skills.FindRef(Skill) == 300 && Tagged.SkillPoints == 9 && Tagged.IsValid());
	Tagged.Advancement.SkillCostLimits = {100, 100};
	TestFalse(TEXT("Reject ambiguous price bands"), Tagged.Advancement.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPerkTest, "FOLD.Progression.Perks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPerkTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Type = NewObject<UFOLDCharacterDefinition>();
	Type->PerkCatalog = NewObject<UFOLDPerkCatalog>();
	Type->Traits.AddTag(FOLDTags::Inspect);
	Type->PerkCatalog->Traits.Add(FOLDTags::Inspect).Special.Charisma = 1;
	auto& Rule = Type->PerkCatalog->Perks.Add(FOLDTags::Use);
	Rule.RankLimit = 2;
	Rule.MinimumLevel = 3;
	Rule.PerRank.Special.Perception = 3;
	auto& Check = Rule.Requirements.Rules.Groups.AddDefaulted_GetRef().Checks.AddDefaulted_GetRef();
	Check.Source = EFOLDValue::Charisma;
	Check.Threshold = 7;

	auto* Hero = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
	if (!TestNotNull(TEXT("Created"), Hero)) return false;
	TestTrue(TEXT("Trait applied"), Hero->ReadStats().Attributes.Charisma == 6);
	TestFalse(TEXT("No choices at level one"), Hero->LearnPerk(FOLDTags::Use));
	TestTrue(TEXT("Level nine"), Hero->GainExperience(36000) && Hero->AvailablePerks() == 3);
	TestFalse(TEXT("No arbitrary perk tags"), Hero->LearnPerk(FOLDTags::Talk));
	TestFalse(TEXT("Unmet requirement"), Hero->LearnPerk(FOLDTags::Use));
	Check.Threshold = 6;
	TestTrue(TEXT("Learn two ranks"), Hero->LearnPerk(FOLDTags::Use) && Hero->LearnPerk(FOLDTags::Use));
	TestTrue(TEXT("Rank limit preserves remaining point"), !Hero->LearnPerk(FOLDTags::Use) && Hero->AvailablePerks() == 1);
	FFOLDRuleScope Scope(Hero);
	const auto& Actor = Scope.Snapshot().Hero;
	TestTrue(TEXT("Same effective values for rules and combat"), Actor.Attributes.Perception == 10
		&& Hero->ReadStats().Sequence == 20 && Actor.PerkRanks.FindRef(FOLDTags::Use) == 2);
	TestTrue(TEXT("Base unmodified"), Hero->Progression.Attributes.Perception == 5 && Hero->Progression.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDExperienceTest, "FOLD.Progression.Experience",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDExperienceTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Hero = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	if (!TestNotNull(TEXT("Created"), Hero)) return false;
	Hero->Snapshot.Health = 21;
	Hero->Progression.Advancement.ExperienceStep = 500;
	FFOLDRuleScope Scope(Hero);
	FFOLDRulePlan Plan;
	Plan.State = Scope.Snapshot();
	FFOLDChanges Batch;
	auto& Reward = Batch.Actions.AddDefaulted_GetRef();
	Reward.Kind = EFOLDChange::Experience;
	Reward.Amount = 1500;
	TestTrue(TEXT("Simulate reward"), Plan.Apply(Batch));
	TestTrue(TEXT("No mutation during preview"), Hero->Snapshot.Health == 21 && Hero->Progression.Level() == 1);
	TestTrue(TEXT("Grant two levels"), Hero->GainExperience(Reward.Amount));
	TestTrue(TEXT("Preview matches actual"), Plan.State.Hero.Level == 3 && Hero->Progression.Level() == 3
		&& Plan.State.Hero.Health == 29 && Hero->Snapshot.Health == 29 && Hero->Snapshot.MaxHealth == 38);
	Hero->Snapshot.Health = 0;
	TestTrue(TEXT("No resurrection"), Hero->GainExperience(1500) && Hero->Snapshot.Health == 0);

	auto* Save = NewObject<UFOLDSaveGame>();
	Save->Version = 4;
	const FGuid ID = FGuid::NewGuid();
	auto& Legacy = Save->Characters.Add(ID).Progression;
	Legacy.Experience = 2500;
	Legacy.SkillPoints = 19;
	Legacy.Skills.Add(FOLDTags::Inspect, 1);
	TestTrue(TEXT("Old save migrates"), Save->Migrate() && Legacy.Level() == 3 && Legacy.Experience == 4500
		&& Legacy.SkillPoints == 29 && Legacy.Skills.FindRef(FOLDTags::Inspect) == 1 && Legacy.IsValid());
	TestTrue(TEXT("Migration is idempotent"), Save->Migrate() && Legacy.SkillPoints == 29);
	return true;
}

#endif
