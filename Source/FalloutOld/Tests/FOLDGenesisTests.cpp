#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDPerkCatalog.h"
#include "Engine/GameInstance.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Misc/AutomationTest.h"
#include "Rules/FOLDRuleScope.h"
#include "UI/FOLDRetroTheme.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDGenesisTest, "FOLD.Progression.Genesis",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDGenesisTest::RunTest(const FString& Parameters)
{
	auto* Type = LoadObject<UFOLDCharacterDefinition>(nullptr, TEXT("/Game/Characters/Definitions/DA_SettlerHero.DA_SettlerHero"));
	const auto* Rules = Type ? Type->Creation.Get() : nullptr;
	auto* Theme = UFOLDRetroTheme::Get();
	if (!Rules || !Theme || !Type->PerkCatalog) return false;
	const auto& Cards = Rules->Cards;
	const auto& Skills = GetDefault<UFOLDProgressionSettings>()->Skills;
	if (!TestTrue(TEXT("Catalog"), Rules->Profiles.Num()==3 && Cards.Num()==16 && Skills.Num()==18)) return false;
	FFOLDProgression Sheet;
	auto Valid = [&](const FFOLDCharacterDraft& Draft){ return Type->BuildPlayerProgression(Draft,Sheet); };
	auto Draft = Type->NewDraft();
	TestTrue(TEXT("Clean draft"), Draft.Attributes.Total()==35 && Draft.TaggedSkills.IsEmpty()
		&& Draft.Personal.Traits.IsEmpty() && Type->CheckDraft(Draft,Sheet,false).IsEmpty());
	for (const auto& Profile : Rules->Profiles)
		TestTrue(*Profile.Role.ToString(), !Profile.Biography.IsEmpty() && Valid(Profile.Draft));
	Draft = Rules->Profiles[0].Draft;
	const auto Name = Draft.Personal.Identity.Name;
	auto& Who = Draft.Personal.Identity;
	Who.Name = TEXT("   ");
	TestFalse(TEXT("Reject empty"), Valid(Draft));
	Who.Name = FString::ChrN(Rules->NameLimit+1,TCHAR('A'));
	TestFalse(TEXT("Reject long"), Valid(Draft));
	Who.Name = FString::ChrN(Rules->NameLimit,TCHAR('A'));
	TestTrue(TEXT("Allow limit"), Valid(Draft));
	Who.Name = TEXT("  Серафима  ");
	Who.Gender = NAME_None;
	TestFalse(TEXT("Unknown gender"), Valid(Draft));
	Who.Gender = Rules->Profiles[0].Draft.Personal.Identity.Gender;
	for (const auto Age : {Rules->MinimumAge-1,Rules->MaximumAge+1})
	{
		Who.Age = Age;
		TestFalse(TEXT("Reject age"), Valid(Draft));
	}
	for (const auto Age : {Rules->MinimumAge,Rules->MaximumAge})
	{
		Who.Age = Age;
		TestTrue(TEXT("Allow boundary"), Valid(Draft));
	}
	Draft.TaggedSkills.Reset();
	for (int32 I=0; I<4; ++I)
	{
		Draft.TaggedSkills.AddTag(Skills[I].Skill);
		TestEqual(TEXT("Exactly three different skills"), Valid(Draft), I==2);
	}
	Draft.TaggedSkills.RemoveTag(Skills[3].Skill);
	auto& Traits = Draft.Personal.Traits;
	TestTrue(TEXT("Zero traits allowed"), Valid(Draft));
	const auto Baseline = UFOLDCharacterInstance::Calculate(Sheet,Type->PerkCatalog,Traits);
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	TSet<FGameplayTag> Seen;
	bool bConflict = false;
	for (const auto& Card : Cards)
	{
		TestTrue(TEXT("Distinct and illustrated"), Card.Trait.IsValid() && !Seen.Contains(Card.Trait)
			&& !Card.Description.IsEmpty() && !Card.Title.IsEmpty() && Theme->Texture(Card.Art));
		Seen.Add(Card.Trait);
		Traits.Reset();
		Traits.AddTag(Card.Trait);
		if (!TestTrue(*Card.Title.ToString(),Valid(Draft))) continue;
		auto* Hero = Registry->ResolveCharacter(FGuid::NewGuid(),Type);
		if (!Hero || !Hero->FinalizeCreation(Draft)) return false;
		const auto Preview = UFOLDCharacterInstance::Calculate(Sheet,Type->PerkCatalog,Traits);
		const auto Actual = Hero->ReadStats();
		bool bBonus = false, bCost = false;
		for (const auto& Rank : Actual.Skills)
		{
			const int32 Original = Baseline.Skills.FindRef(Rank.Key);
			bBonus |= Original < Rank.Value;
			bCost |= Original > Rank.Value;
		}
		TestTrue(*FString::Printf(TEXT("%s has trade-offs"),*Card.Title.ToString()), bBonus && bCost);
		TestTrue(TEXT("Preview matches permanent stats and rules"), Draft.Attributes.Total()==40
			&& Preview.Skills.OrderIndependentCompareEqual(Actual.Skills) && Preview.ActionPoints==Hero->Snapshot.MaxActionPoints
			&& Preview.StartingHealth==Hero->Snapshot.MaxHealth && FFOLDRuleScope(Hero).Snapshot().Hero.Traits == Traits);
		for (auto Conflict : Card.Conflicts)
		{
			Traits.AddTag(Conflict);
			TestFalse(TEXT("Reject conflicting traits"), Valid(Draft));
			Traits.RemoveTag(Conflict);
			bConflict = true;
		}
	}
	TestTrue(TEXT("At least one mutual exclusion"),bConflict);
	const auto& Profile = Rules->Profiles[0].Draft;
	auto* Full = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
	auto* Spent = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
	if (!Full || !Spent) return false;
	Spent->Snapshot.ActionPoints = 3.f;
	TestTrue(TEXT("Entire initial AP budget for a new hero"), Full->FinalizeCreation(Profile)
		&& Full->Snapshot.ActionPoints == Full->ReadStats().ActionPoints
		&& Full->Snapshot.MaxActionPoints == Full->Snapshot.ActionPoints);
	TestTrue(TEXT("Direct creation does not refund a partially spent turn"), Spent->FinalizeCreation(Profile)
		&& Spent->Snapshot.ActionPoints == 3.f);
	Full->Snapshot.Individual.Appearance.Portrait = TEXT("RemovedFace");
	TestTrue(TEXT("Missing portrait uses placeholder with original key intact"),
		Theme->Portrait(Full, true) == TEXT("PartyHUD.Unknown")
		&& Theme->Texture(Theme->Portrait(Full)) && Full->Appearance().Portrait == TEXT("RemovedFace"));
	Traits.Reset();
	Traits.AddTag(Cards[0].Trait);
	Traits.AddTag(Cards[1].Trait);
	TestTrue(TEXT("Allow two"),Valid(Draft));
	Traits.AddTag(Cards[3].Trait);
	TestFalse(TEXT("Reject third"),Valid(Draft));
	auto* Fresh = Registry->ResolveCharacter(FGuid::NewGuid(),Type);
	TestTrue(TEXT("Reject without partial initialization"), Fresh && !Fresh->FinalizeCreation(Draft)
		&& !Fresh->Snapshot.bCreated && Fresh->Traits().IsEmpty());
	Traits.RemoveTag(Cards[3].Trait);
	TestTrue(TEXT("New hero once"), Fresh && Fresh->FinalizeCreation(Draft) && !Fresh->FinalizeCreation(Draft)
		&& Fresh->Identity().Name == TEXT("Серафима") && Rules->Profiles[0].Draft.Personal.Identity.Name == Name);
	return true;
}

#endif
