#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FOLDCharacterInstance.h"
#include "Actions/FOLDTargetAction.h"
#include "Core/FOLDGameplayTags.h"
#include "Dialogue/FOLDDialogueDefinition.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Entities/FOLDEntitySpawnSubsystem.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "World/FOLDCommunity.h"
#include "World/FOLDWorldObjects.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDSettlementBindings, "FOLD.Settlement.Bindings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDSettlementBindings::RunTest(const FString& Parameters)
{
	auto* Map = LoadObject<UWorld>(nullptr, TEXT("/Game/Maps/L_FOLDSettlement.L_FOLDSettlement"));
	if (!TestTrue(TEXT("Settlement package"), Map && Map->PersistentLevel)) return false;
	const AFOLDGate* Gate = nullptr;
	UFOLDCharacterDefinition* Leader = nullptr;
	bool bDoctor = false;
	bool bShop = false;
	for (const auto& Placed : Map->PersistentLevel->Actors)
	{
		if (const auto* Candidate = Cast<AFOLDGate>(Placed))
		{
			if (Candidate->Key && Candidate->BypassSkill.IsValid()) Gate = Candidate;
		}
		const auto* Person = Cast<AFOLDCharacter>(Placed);
		auto* Type = Person ? Person->Template.LoadSynchronous() : nullptr;
		if (!Type) continue;
		if (Type->GetFName() == TEXT("DA_SettlerHero")) Leader = Type;
		if (Type->GetFName() == TEXT("DA_Doctor"))
		{
			const auto* Talks = Cast<UFOLDDialogueFragment>(Type->FindFragment(UFOLDDialogueFragment::StaticClass()));
			bDoctor = Talks && !Talks->Offers.IsEmpty() && Talks->Offers[0].Dialogue
				&& Talks->Offers[0].Dialogue->GetFName() == TEXT("DLG_Serum");
		}
		const auto* Profile = Cast<UFOLDCommunityFragment>(Type->FindFragment(UFOLDCommunityFragment::StaticClass()));
		if (!Profile || !Profile->bMerchant) continue;
		auto Open = [Profile](int64 Minute)
		{
			const auto* Shift = Profile->Shift(Minute);
			return Shift && Shift->bTrading;
		};
		bShop = Open(0) && Open(1079) && !Open(1080) && !Open(1439) && Open(1440);
	}
	TestTrue(TEXT("Placed doctor uses campaign dialogue"), bDoctor);
	TestTrue(TEXT("Trading from midnight up to but excluding 18:00"), bShop);
	if (!TestTrue(TEXT("Hero and closed depot gate"), Leader && Gate && !Gate->IsOpen()
		&& Gate->Difficulty == 35 && Gate->Key->GetFName() == TEXT("DA_GateKey"))) return false;

	// Use a disposable avatar. The placed gate and its level remain read-only.
	auto* Game = NewObject<UGameInstance>();
	auto* Registry = NewObject<UFOLDEntitySubsystem>(Game);
	auto* Hero = Registry->ResolveCharacter(FGuid::NewGuid(), Leader);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	World->SetGameInstance(Game);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};
	auto* Spawn = World->GetSubsystem<UFOLDEntitySpawnSubsystem>();
	auto* Avatar = Spawn && Hero ? Spawn->SpawnCharacter(Hero, nullptr, FTransform::Identity) : nullptr;
	if (!TestNotNull(TEXT("Player avatar"), Avatar)) return false;
	FFOLDInteractionQuery Query;
	Query.Interactor = Avatar;
	auto Check = [&](int32 Rank, bool bCanOpen)
	{
		Hero->Progression.Skills.Add(Gate->BypassSkill, Rank);
		const auto Options = Gate->GatherInteractionOptions_Implementation(Query);
		TestEqual(TEXT("Effective lock skill"), Hero->ReadStats().Skills.FindRef(Gate->BypassSkill), Rank);
		TestEqual(TEXT("Gate action count"), Options.Num(), bCanOpen ? 2 : 1);
		TestTrue(TEXT("Inspect always available"), Options.ContainsByPredicate([](const auto& Option)
		{
			return Option.Action == FOLDTags::Inspect && !Option.Label.IsEmpty();
		}));
		TestEqual(TEXT("Open option matches permission"), Options.ContainsByPredicate([](const auto& Option)
		{
			return Option.Action == FOLDTags::OpenDoor && !Option.Label.IsEmpty();
		}), bCanOpen);
	};
	const auto* Rule = UFOLDTargetSettings::Find(Gate->BypassSkill);
	if (!TestTrue(TEXT("Skilldex offers gate action"), Rule && Rule->Supports(const_cast<AFOLDGate*>(Gate)))) return false;
	FFOLDActionRequest Order;
	Order.ActionTag = Rule->Action;
	Order.Hit = FHitResult(const_cast<AFOLDGate*>(Gate), nullptr, FVector::ZeroVector, FVector::UpVector);
	FFOLDActionPreview View;
	Check(34, false);
	TestTrue(TEXT("34 rejected"), Rule->Check(*Avatar, Order, View) == EFOLDActionResult::RequirementsNotMet);
	Check(35, true);
	TestTrue(TEXT("35 admitted"), Rule->Check(*Avatar, Order, View) == EFOLDActionResult::Success);
	if (!TestTrue(TEXT("Pick up gate key"), Hero->AddItem(Registry->CreateItem(Gate->Key)))) return false;
	Check(34, true);
	TestTrue(TEXT("Key does not raise skill"), Rule->Check(*Avatar, Order, View) == EFOLDActionResult::RequirementsNotMet);
	TestTrue(TEXT("Remove key"), Hero->ConsumeItems(Gate->Key, 1));
	Check(34, false);
	return true;
}
#endif
