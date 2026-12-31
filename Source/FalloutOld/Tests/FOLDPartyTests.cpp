#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Core/Misc/FOLDParty.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPartyHandoverTest, "FOLD.Character.Handover",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPartyHandoverTest::RunTest(const FString& Parameters)
{
	auto* Party = NewObject<UFOLDParty>();
	const FGuid Player = FGuid::NewGuid(), First = FGuid::NewGuid(), Second = FGuid::NewGuid();
	Party->BindPlayer(Player);
	TestFalse(TEXT("Not in the party"), Party->CanHandOver(Player, First));
	Party->AddMember(First);
	Party->AddMember(Second);
	Party->Detach(Second);
	const auto Revision = Party->GetRevision();
	TestFalse(TEXT("Self"), Party->CanHandOver(Player, Player));
	TestTrue(TEXT("Across groups"), Party->CanHandOver(First, Second));
	TestTrue(TEXT("No selection or group change"), Party->GetRevision() == Revision && Party->GetOrder().Active == Player);
	Party->UpdateUnavailable({Second});
	TestFalse(TEXT("Unavailable"), Party->CanHandOver(First, Second));
	Party->UpdateUnavailable({});
	TestTrue(TEXT("Back"), Party->CanHandOver(First, Second));
	Party->RemoveMember(Second);
	TestFalse(TEXT("Recipient left"), Party->CanHandOver(First, Second));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPartyGroupsTest, "FOLD.Character.PartyGroups",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPartyGroupsTest::RunTest(const FString& Parameters)
{
	auto* Party = NewObject<UFOLDParty>();
	const FGuid A = FGuid::NewGuid(), B = FGuid::NewGuid(), C = FGuid::NewGuid();
	const FGuid D = FGuid::NewGuid(), E = FGuid::NewGuid(), F = FGuid::NewGuid(), Other = FGuid::NewGuid();
	const TArray<FGuid> Roster{A,B,C,D,E,F};
	const auto& Order = Party->GetOrder();
	int32 Changes = 0;
	auto Handle = Party->Changed.AddLambda([&]()
	{
		++Changes;
		TestTrue(TEXT("No observer sees duplicates or a dangling leader"), Order.Matches(Party->GetMembers()));
	});
	Party->BindPlayer(A);
	TestTrue(TEXT("One"), Order.Active == A && !Party->Detach(A) && !Party->ToggleLinks());
	Party->AddMember(B);
	TestTrue(TEXT("Two"), Party->Select(B) && Order.Active == B && Party->GetPlayerID() == A
		&& Party->Detach(A) && Party->ToggleLinks() && Party->Insert(A,B,false));
	for (FGuid ID : Roster) Party->AddMember(ID);
	TestTrue(TEXT("Roster stable"), Party->GetMembers() == Roster && Party->Select(A));
	TestTrue(TEXT("Break and rejoin"), Party->Detach(D) && Party->Insert(E,D,true) && Party->Detach(F));
	if (!TestTrue(TEXT("3+2+1"), Order.Groups.Num() == 3 && Order.Portraits() == Roster
		&& Order.Groups[0].Members.Num() == 3 && Order.Groups[1].Members.Num() == 2)) return false;
	TestFalse(TEXT("No extra capacity"), Party->CanChangeCompanion(Other, true, 5));
	for (FGuid ID : Roster)
	{
		TestTrue(TEXT("Every member can lead"), Party->Select(ID) && Order.Find(ID)->Leader == ID);
	}
	TestTrue(TEXT("Other leaders retained"), Order.Find(A)->Leader == C && Order.Find(D)->Leader == E);
	const int32 Before = Changes;
	TestTrue(TEXT("Repeated selection"), Party->Select(F));
	TestFalse(TEXT("No stranger"), Party->Select(Other) || Party->Insert(A,Other,true) || Party->Detach(Other)
		|| Party->SetFormation(static_cast<EFOLDFormation>(255)) || Party->Insert(A,A,true));
	TestEqual(TEXT("No change notifications"), Changes, Before);
	TestTrue(TEXT("Extract middle"), Party->Detach(B) && Order.Find(A)->Members == TArray<FGuid>{A,C});
	TestTrue(TEXT("Join as follower"), Party->Insert(B,C,false) && Order.Find(B)->Leader == C);
	TestTrue(TEXT("Moving selection takes command"), Party->Select(B) && Party->Insert(B,D,true)
		&& Order.Find(D)->Leader == B && Order.Find(A)->Leader == A
		&& Order.Find(A)->Members == TArray<FGuid>{A,C});
	Party->UpdateUnavailable({B,D});
	TestTrue(TEXT("Next available"), !Party->Select(B) && Order.Active == E && Order.Find(D)->Leader == E);
	Party->UpdateUnavailable({B,D,E});
	TestTrue(TEXT("Group waits"), !Order.Find(D)->Leader.IsValid() && Order.Active == A);
	Party->UpdateUnavailable({A,B,C,D,E,F});
	TestFalse(TEXT("All wait"), Order.Active.IsValid());
	Party->UpdateUnavailable({});
	TestTrue(TEXT("Recovery"), Order.Active == A && Order.Find(E)->Leader == D);
	TestTrue(TEXT("Choose group and formation"), Party->Select(E) && Party->SetFormation(EFOLDFormation::Line));
	Party->RemoveMember(E);
	TestTrue(TEXT("Dismiss leader"), Order.Active == D && !Order.Find(E));
	Party->AddMember(E);
	TestTrue(TEXT("Recruit to active group"), Order.Find(E)->Leader == D);
	TestTrue(TEXT("Merge split merge"), Party->ToggleLinks() && Order.Groups.Num() == 1
		&& Party->ToggleLinks() && Order.Groups.Num() == 6 && Party->ToggleLinks() && Order.Active == D
		&& Order.Find(E)->Formation == EFOLDFormation::Line && Party->GetMembers() == TArray<FGuid>{A,B,C,D,F,E}
		&& Order.Portraits() == TArray<FGuid>{A,C,D,B,E,F} && Order.Matches(Roster));
	Party->Changed.Remove(Handle);
	return true;
}
#endif
