#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Character/FOLDCharacterInstance.h"
#include "CharacterTemplate.h"
#include "Engine/GameInstance.h"
#include "Misc/PlayerParty.h"
#include "FOLDGameplayTags.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDRegistryTest, "FOLD.Character.Registry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDRegistryTest::RunTest(const FString& Parameters)
{
	auto* GI = NewObject<UGameInstance>();
	auto* Registry = NewObject<UFOLDCharacterRegistry>(GI);
	auto* Definition = NewObject<UCharacterTemplate>();
	Definition->InitialHealth = 47;
	Definition->InitialActionPoints = 6;
	const FGuid ID = FGuid::NewGuid();
	auto* First = Registry->Resolve(ID, Definition);
	if (!TestNotNull(TEXT("Created"), First)) return false;
	TestEqual(TEXT("Template HP"), First->Snapshot.Health, 47.f);
	TestEqual(TEXT("Template AP"), First->Snapshot.ActionPoints, 6.f);
	First->Snapshot.Health = 12.f;
	TestTrue(TEXT("Rebinding preserves identity"), First == Registry->Resolve(ID, Definition));
	TestEqual(TEXT("Rebinding preserves HP"), First->Snapshot.Health, 12.f);
	auto* Other = Registry->Resolve(FGuid::NewGuid(), Definition);
	if (!TestNotNull(TEXT("Second instance"), Other)) return false;
	TestEqual(TEXT("Same template, independent state"), Other->Snapshot.Health, 47.f);
	TestNull(TEXT("Invalid GUID rejected"), Registry->Resolve(FGuid(), Definition));
	Registry->ResetForNewGame();
	TestNull(TEXT("A new campaign starts empty"), Registry->FindCharacter(ID));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPartyTest, "FOLD.Character.PartyIdentity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPartyTest::RunTest(const FString& Parameters)
{
	auto* Party = NewObject<UPlayerParty>();
	const FGuid A = FGuid::NewGuid(), B = FGuid::NewGuid();
	Party->AddMember(B);
	Party->BindPlayer(A);
	Party->AddMember(B);
	TestTrue(TEXT("Leader first, no duplicates"), Party->GetMembers() == TArray<FGuid>{A, B});
	Party->RemoveMember(A);
	TestTrue(TEXT("Cannot dismiss leader"), Party->ContainsMember(A));
	Party->RemoveMember(B);
	TestFalse(TEXT("Companion stays on map"), Party->ContainsMember(B));
	return true;
}
#endif
