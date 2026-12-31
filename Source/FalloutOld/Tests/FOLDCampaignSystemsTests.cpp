#include "CoreMinimal.h"
#include "Core/FOLDPlayModeSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "SaveGame/FOLDSlotStorage.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Character/FOLDProgressionSettings.h"
#include "Dialogue/FOLDDialogueMemory.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDEconomy.h"
#include "Items/FOLDItem.h"
#include "Misc/AutomationTest.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "SaveGame/FOLDSaveGame.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "Story/FOLDJournal.h"
#include "Travel/FOLDWorldMap.h"
#include "Travel/LevelTransitionSubsystem.h"
#include "World/FOLDWorldState.h"
#include "UI/FOLDPresentation.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDProgressionTest, "FOLD.Progression.Training",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDProgressionTest::RunTest(const FString& Parameters)
{
	FFOLDProgression Sheet;
	const auto Speech = FGameplayTag::RequestGameplayTag(TEXT("Character.Skills.Passive.Speech"));
	if (!TestTrue(TEXT("Create sheet"), GetDefault<UFOLDProgressionSettings>()->Initialize(Sheet))) return false;
	TestTrue(TEXT("Valid defaults"), Sheet.IsValid() && Sheet.Skills.Num() == 18);
	TestFalse(TEXT("No points"), Sheet.Train(Speech));
	TestTrue(TEXT("Level two"), Sheet.GainExperience(2999) && Sheet.Level() == 2 && Sheet.SkillPoints == 15);
	TestTrue(TEXT("Level three"), Sheet.GainExperience(1) && Sheet.Level() == 3 && Sheet.SkillPoints == 30);
	TestTrue(TEXT("Spend one point"), Sheet.Train(Speech) && Sheet.SkillPoints == 29);
	TestFalse(TEXT("Reject unrelated tag"), Sheet.Train(FOLDTags::Use));
	TestTrue(TEXT("One perk choice"), Sheet.AvailablePerks() == 1);
	TestFalse(TEXT("Overflow"), Sheet.GainExperience(MAX_int32));
	TestTrue(TEXT("Consistent budget"), Sheet.IsValid());
	Sheet.Attributes.Agility = 11;
	TestFalse(TEXT("Bad creation data"), Sheet.IsValid());

	auto* Template = NewObject<UFOLDCharacterDefinition>();
	Template->Attributes.Strength = 8;
	Template->StartingRanks.Add(Speech, 12);
	TestTrue(TEXT("NPC starts with authored SPECIAL and rank"), Template->BuildProgression(Sheet)
		&& Sheet.Attributes.Strength == 8 && Sheet.Skills.FindRef(Speech) == 12
		&& Sheet.StartingSkills.FindRef(Speech) == 12 && Sheet.IsValid());
	Template->Attributes.Strength = 11;
	TestFalse(TEXT("Reject invalid SPECIAL"), Template->BuildProgression(Sheet));
	Template->Attributes.Strength = 5;
	Template->StartingRanks.Add(Speech, -1);
	TestFalse(TEXT("Reject negative starting rank"), Template->BuildProgression(Sheet));
	Template->StartingRanks.Reset();
	Template->StartingRanks.Add(FOLDTags::Use, 12);
	TestFalse(TEXT("Reject unknown skill"), Template->BuildProgression(Sheet));
	TestEqual(TEXT("Keep valid sheet"), Sheet.Attributes.Strength, 8);
	TestEqual(TEXT("Keep valid rank"), Sheet.Skills.FindRef(Speech), 12);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDUseStackTest, "FOLD.Inventory.SelectedDose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDUseStackTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* User = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto& Bag = *User->Inventory;
	auto* Type = NewObject<UFOLDItemDefinition>();
	Type->MaxStackSize = 10;
	auto* First = Registry->CreateItem(Type, 1);
	auto* Second = Registry->CreateItem(Type, 2);
	if (!TestTrue(TEXT("Two stacks"), Bag.Add(First) && Bag.Add(Second))) return false;
	const auto ID = First->GetInstanceID();
	int32 Effects = 0;
	auto Apply = [&] { ++Effects; return true; };
	TestFalse(TEXT("Refusal leaves dose"), Bag.UseOne(First, [] { return false; }));
	TestTrue(TEXT("Selected last dose"), Bag.UseOne(Bag.FindStack(ID), Apply));
	TestFalse(TEXT("Retry after loss"), Bag.UseOne(Bag.FindStack(ID), Apply));
	TestFalse(TEXT("Refused service is free"), Bag.PayFor(Type, 2, [] { return false; }));
	TestFalse(TEXT("Insufficient funds"), Bag.PayFor(Type, 3, Apply));
	TestTrue(TEXT("No substitution or duplication"), Effects == 1 && Second->GetQuantity() == 2 && Bag.Count(Type) == 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPartialTest, "FOLD.Inventory.Partial",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPartialTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto& A = *Registry->ResolveCharacter(FGuid::NewGuid(), nullptr)->Inventory;
	auto& B = *Registry->ResolveCharacter(FGuid::NewGuid(), nullptr)->Inventory;
	auto* Type = NewObject<UFOLDItemDefinition>();
	Type->MaxStackSize = 3;
	auto* Stack = Registry->CreateItem(Type, 3);
	if (!A.Add(Stack)) return false;
	const auto ID = Stack->GetInstanceID();
	TestFalse(TEXT("Duplicate item within a batch"), A.Exchange(&B, {Stack, Stack}, {}));
	FFOLDStackSelection Lines;
	for (int32 N : {-1,0,4})
	{
		Lines.Add(ID, FFOLDStackAmount{N,3});
		TestFalse(TEXT("Invalid quantity"), A.Transfer(&B, Lines, {}));
	}
	Lines.Add(ID, FFOLDStackAmount{1,3});
	TestTrue(TEXT("One out of three"), A.Transfer(&B, Lines, {}));
	TestFalse(TEXT("Reject stale remainder"), A.Transfer(&B, Lines, {}));
	if (!TestTrue(TEXT("Source identity"), A.FindStack(ID) == Stack && A.Count(Type) == 2 && B.Count(Type) == 1)) return false;
	auto* Part = B.Items()[0].Get();
	TestTrue(TEXT("Fresh guid"), Part->GetInstanceID() != ID);
	TestTrue(TEXT("Return intact"), B.Exchange(&A, {Part}, {}) && A.Items().Num() == 2);
	TestTrue(TEXT("Explicit merge keeps target guid"), A.Merge(Stack, Part) && !Registry->Owns(Part)
		&& A.FindStack(ID) == Stack && A.Items().Num() == 1 && Stack->GetQuantity() == 3);
	Lines.Add(ID, FFOLDStackAmount{3,3});
	TestTrue(TEXT("All three retain identity"), A.Transfer(&B, Lines, {}) && B.FindStack(ID) == Stack && A.Items().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDMassTest, "FOLD.Inventory.Mass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDMassTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Hero = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto& Bag = *Hero->Inventory;
	auto& Other = *Registry->ResolveCharacter(FGuid::NewGuid(), nullptr)->Inventory;
	auto* Heavy = NewObject<UFOLDItemDefinition>();
	auto* Light = NewObject<UFOLDItemDefinition>();
	Light->Mass = 1;
	Heavy->Mass = Hero->ReadStats().CarryWeight * 100;
	Heavy->Slot = FOLDTags::Use;
	auto* Full = Registry->CreateItem(Heavy);
	auto* Unit = Registry->CreateItem(Light);
	TestTrue(TEXT("At capacity"), Bag.Add(Full) && Other.Add(Unit) && Bag.Load().Current == Bag.Load().Limit);
	TestTrue(TEXT("Equipped once"), Bag.Equip(Full) && Bag.Load().Current == Heavy->Mass && Bag.Unequip(Heavy->Slot));
	TestFalse(TEXT("Reject one hundredth over"), Bag.Exchange(&Other, {}, {Unit}));
	TestTrue(TEXT("Both bags unchanged"), Bag.Items().Contains(Full) && Other.Items().Contains(Unit));
	TestTrue(TEXT("Reward above limit retained"), Bag.Add(Registry->CreateItem(Light)) && Bag.Load().After > Bag.Load().Limit);
	Hero->Progression.Attributes.Strength = 1;
	TestTrue(TEXT("Loss of strength does not delete cargo"), Bag.Load().Current == int64(Heavy->Mass)+1);
	TestTrue(TEXT("Unloading while over capacity"), Bag.Exchange(&Other, {Bag.Items().Last().Get()}, {}));
	Heavy->Mass = -1;
	TestFalse(TEXT("Invalid content"), Bag.Load().bValid);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDQuoteTest, "FOLD.Inventory.Quote",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDQuoteTest::RunTest(const FString& Parameters)
{
	const auto& Rules = *GetDefault<UFOLDTradeSettings>();
	const auto Quote = [&](int32 Skill, int32 Rep)
	{
		FFOLDTradeQuote Q;
		Q.Skill = Skill;
		Q.Reputation = Rep;
		Q.Rates(Rules);
		return Q;
	};
	for (int32 Skill : {0,20,50,100,300})
	{
		for (int32 Rep : {-100,0,10,100})
		{
			const auto Low = Quote(Skill,Rep);
			const auto Skilled = Quote(Skill+20,Rep);
			const auto Known = Quote(Skill,Rep+20);
			TestTrue(TEXT("No arbitrage"), Low.SellRate <= 100 && Low.BuyRate >= 100 && Low.SellRate > 0);
			TestTrue(TEXT("Skill monotone"), Skilled.BuyRate <= Low.BuyRate && Skilled.SellRate >= Low.SellRate);
			TestTrue(TEXT("Reputation monotone"), Known.BuyRate <= Low.BuyRate && Known.SellRate >= Low.SellRate);
			TestFalse(TEXT("Renew consent"), Low.SameTerms(Known));
		}
	}
	const auto Base = Quote(20,0);
	TestEqual(TEXT("Three packages cover the ampoule"), 30*Base.SellRate, 24*Base.BuyRate);
	TestTrue(TEXT("Two insufficient"), 20*Base.SellRate < 24*Base.BuyRate);
	TestTrue(TEXT("Four overpay"), 40*Base.SellRate > 24*Base.BuyRate);
	TestEqual(TEXT("No split profit"), 10*Base.SellRate + 20*Base.SellRate, 30*Base.SellRate);
	TestTrue(TEXT("Different prices"), Quote(0,-50).BuyRate > Quote(100,50).BuyRate);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDTradeTest, "FOLD.Inventory.Exchange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDTradeTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Buyer = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto* Seller = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto* Type = NewObject<UFOLDItemDefinition>();
	Type->MaxStackSize = 10;
	Type->Slot = FOLDTags::Use;
	auto* Coins = Registry->CreateItem(Type, 5);
	auto* Goods = Registry->CreateItem(Type, 2);
	if (!TestTrue(TEXT("Stock"), Buyer->AddItem(Coins) && Seller->AddItem(Goods))) return false;
	auto* Part = Buyer->Inventory->Split(Coins, 1);
	if (!TestNotNull(TEXT("Split"), Part)) return false;
	TestTrue(TEXT("Only the item slot is available"), Buyer->Inventory->CanEquipIn(Part,Type->Slot)
		&& !Buyer->Inventory->CanEquipIn(Part,FOLDTags::MainHand)
		&& !Buyer->Inventory->CanEquipIn(Part,FOLDTags::BodyArmor));
	TestTrue(TEXT("Equip"), Buyer->Inventory->Equip(Part));
	TestFalse(TEXT("Occupied slot is no longer an offer"), Buyer->Inventory->CanEquipIn(Part,Type->Slot));
	TestFalse(TEXT("Equipped items cannot be traded"), Buyer->Inventory->Exchange(Seller->Inventory, { Part }, {}));
	TestFalse(TEXT("Equipped items cannot be consumed"), Buyer->ConsumeItems(Type, 5));
	TestTrue(TEXT("Unequip"), Buyer->Inventory->Unequip(Type->Slot));
	TestFalse(TEXT("Duplicate payment"), Buyer->Inventory->Exchange(Seller->Inventory, { Coins, Coins }, { Goods }));
	TestFalse(TEXT("Reject underpayment"), UFOLDEconomy::Trade(Buyer->Inventory, Seller->Inventory, { Part }, { Goods }));
	TestTrue(TEXT("No partial transfer"), Buyer->CountItems(Type) == 5 && Seller->CountItems(Type) == 2);
	FFOLDExchangeSelection Selection;
	Selection.Goods.Add(Goods->GetInstanceID(), FFOLDStackAmount{Goods->GetQuantity(), Goods->GetQuantity()});
	Selection.Payment.Add(Part->GetInstanceID(), FFOLDStackAmount{Part->GetQuantity(), Part->GetQuantity()});
	TestFalse(TEXT("Refuse an insufficient offer"), Selection.CommitTrade(*Buyer->Inventory, *Seller->Inventory));
	TestTrue(TEXT("A refused offer keeps both selections"),
		Selection.Goods.Contains(Goods->GetInstanceID()) && Selection.Payment.Contains(Part->GetInstanceID()));
	Selection.Payment.Remove(Part->GetInstanceID());
	Selection.Payment.Add(Coins->GetInstanceID(), FFOLDStackAmount{Coins->GetQuantity(), Coins->GetQuantity()});
	TestFalse(TEXT("Cannot collect a paid selection as loot"), Selection.CollectLoot(*Buyer->Inventory, *Seller->Inventory));
	const auto Missing = FGuid::NewGuid();
	Selection.Goods.Add(Missing, FFOLDStackAmount{1,1});
	TestFalse(TEXT("Stale selection rejected in full"), Selection.CommitTrade(*Buyer->Inventory, *Seller->Inventory));
	Selection.Goods.Remove(Missing);
	const auto Signed = Selection.Quote(*Buyer->Inventory, *Seller->Inventory);
	++Type->UnitPrice;
	TestFalse(TEXT("New price needs new consent"), Selection.CommitTrade(*Buyer->Inventory, *Seller->Inventory, &Signed));
	TestTrue(TEXT("No debit on stale consent"), Buyer->CountItems(Type)==5 && Seller->CountItems(Type)==2);
	TestTrue(TEXT("Barter"), Selection.CommitTrade(*Buyer->Inventory, *Seller->Inventory));
	TestFalse(TEXT("Replaying a trade cannot reverse it"), Selection.CommitTrade(*Buyer->Inventory, *Seller->Inventory));
	TestTrue(TEXT("New holders"), Buyer->CountItems(Type) == 3 && Seller->CountItems(Type) == 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDLootTest, "FOLD.Inventory.Loot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDLootTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Owner = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto* Table = NewObject<UFOLDLootTable>();
	auto& Entry = Table->Entries.AddDefaulted_GetRef();
	Entry.Item = NewObject<UFOLDItemDefinition>();
	Entry.Maximum = 5;
	TestNull(TEXT("Oversized roll"), Table->Roll(Owner->Inventory, 7));
	Entry.Item->MaxStackSize = 5;
	auto* A = Table->Roll(Owner->Inventory, 7);
	auto* B = Table->Roll(Owner->Inventory, 7);
	TestTrue(TEXT("Deterministic quantity, independent identity"), A && B && A != B && A->GetQuantity() == B->GetQuantity());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDWorldTimeTest, "FOLD.World.Schedule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDWorldTimeTest::RunTest(const FString& Parameters)
{
	FFOLDWorldState State;
	FFOLDConsequence Open;
	Open.Add.AddTag(FOLDTags::OpenDoor);
	Open.Faction = FOLDTags::Player;
	Open.ReputationDelta = 10;
	FFOLDConsequence Close;
	Close.Remove = Open.Add;
	FFOLDCondition Gate;
	auto& Check = Gate.Rules.Groups.AddDefaulted_GetRef().Checks.AddDefaulted_GetRef();
	Check.Source = EFOLDValue::Fact;
	Check.Tag = FOLDTags::OpenDoor;
	TestTrue(TEXT("Schedule out of order"), State.Schedule(60, Close).IsValid() && State.Schedule(30, Open).IsValid());
	TestTrue(TEXT("Pending"), State.Advance(29) && !State.Meets(Gate, nullptr));
	TestTrue(TEXT("Unloaded location changes"), State.Advance(1) && State.Meets(Gate, nullptr));
	FFOLDWorldState Reloaded = State;
	TestTrue(TEXT("Process once"), Reloaded.Advance(50) && !Reloaded.Meets(Gate, nullptr)
		&& Reloaded.Reputation.FindRef(FOLDTags::Player) == 10 && Reloaded.Events.IsEmpty());
	TestFalse(TEXT("No overflow"), Reloaded.Advance(MAX_int64));
	TestTrue(TEXT("Still valid"), Reloaded.IsValid() && Reloaded.Minutes == 80);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDStoryTest, "FOLD.Story.Branch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDStoryTest::RunTest(const FString& Parameters)
{
	auto* WorldState = NewObject<UFOLDWorldStateSubsystem>(NewObject<UGameInstance>());
	auto* Story = NewObject<UFOLDStoryDefinition>();
	Story->Entry = TEXT("Start");
	auto& Choice = Story->Nodes.Add(Story->Entry).Choices.Add(TEXT("Unlock"));
	auto& Check = Choice.Condition.Rules.Groups.AddDefaulted_GetRef().Checks.AddDefaulted_GetRef();
	Check.Source = EFOLDValue::Fact;
	Check.Tag = FOLDTags::Use;
	Choice.Effect.Add.AddTag(FOLDTags::OpenDoor);
	FFOLDStoryInstance Entry;
	Entry.Definition = Story;
	Entry.Current = Story->Entry;
	TestTrue(TEXT("Complete definition"), Story->IsPlayable());
	TestFalse(TEXT("Gate closed"), Entry.Choose(Story->Entry, TEXT("Unlock"), nullptr, *WorldState));
	FFOLDConsequence GiveKey;
	GiveKey.Add.AddTag(FOLDTags::Use);
	WorldState->Apply(GiveKey);
	TestTrue(TEXT("Gate open"), Entry.Choose(Story->Entry, TEXT("Unlock"), nullptr, *WorldState));
	TestFalse(TEXT("Stale response"), Entry.Choose(Story->Entry, TEXT("Unlock"), nullptr, *WorldState));
	auto* Save = NewObject<UFOLDSaveGame>();
	WorldState->CaptureSave(*Save);
	TestTrue(TEXT("Consequence saved"), Save->Simulation.Facts.HasTagExact(FOLDTags::OpenDoor) && Entry.Current.IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDLegacyActorTest, "FOLD.Save.ActorRedirect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDLegacyActorTest::RunTest(const FString& Parameters)
{
	// Serialize the former class path with normal UE property sizes and a genuine slot header.
	class FLegacyWriter final : public FObjectAndNameAsStringProxyArchive
	{
	public:
		explicit FLegacyWriter(FMemoryWriter& Writer) : FObjectAndNameAsStringProxyArchive(Writer, false) {}
		bool bWroteLegacyClass = false;
		using FObjectAndNameAsStringProxyArchive::operator<<;
		virtual FArchive& operator<<(UObject*& Object) override
		{
			if (Object != AFOLDCharacter::StaticClass()) return FObjectAndNameAsStringProxyArchive::operator<<(Object);
			FString Path(TEXT("/Script/FalloutOld.FOLDHumanoid"));
			InnerArchive << Path;
			bWroteLegacyClass = true;
			return *this;
		}
	};

	auto* Save = NewObject<UFOLDSaveGame>();
	const FGuid ID = FGuid::NewGuid();
	Save->Actors.Add(ID).ActorSubtype = AFOLDCharacter::StaticClass();
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Create UE header"), UGameplayStatics::SaveGameToMemory(Save, Bytes))) return false;
	const int64 HeaderEnd = UGameplayStatics::StripSaveGameHeader(Bytes).Tell();
	Bytes.SetNum(static_cast<int32>(HeaderEnd));
	{
		FMemoryWriter Writer(Bytes, true);
		Writer.Seek(HeaderEnd);
		FLegacyWriter Archive(Writer);
		Save->Serialize(Archive);
		if (!TestTrue(TEXT("Serialized old native class"), Archive.bWroteLegacyClass && !Archive.IsError())) return false;
	}
	const uint32 Checksum = FCrc::MemCrc32(Bytes.GetData(), Bytes.Num());
	Bytes.Append(reinterpret_cast<const uint8*>(&Checksum), sizeof(Checksum));
	auto* Loaded = UFOLDSaveGame::Decode(Bytes);
	const auto* Actor = Loaded ? Loaded->Actors.Find(ID) : nullptr;
	TestTrue(TEXT("Old slot restores the same ID with the common class"), Actor && Actor->ActorSubtype == AFOLDCharacter::StaticClass());
	return true;
}

static UFOLDSaveGame* MakeVersionOneSave()
{
	auto* Save = NewObject<UFOLDSaveGame>();
	Save->Version = 1;
	Save->CurrentLevel = TEXT("/Game/Maps/L_FOLDSettlement");
	Save->CampaignID = FGuid::NewGuid();
	const FGuid Hero = FGuid::NewGuid();
	const FGuid Stack = FGuid::NewGuid();
	Save->Party.Add(Hero);
	Save->Maps.Add(Save->CurrentLevel).GameplayActorsID.Add(Hero);
	Save->Maps.Add(FName(TEXT("/Game/Maps/L_FOLDDepot")));
	Save->Characters.Add(Hero).Resources.Health = 12.f;
	Save->Characters[Hero].Items.Add(Stack);
	auto& Item = Save->Items.Add(Stack);
	Item.Quantity = 4;
	Item.Definition.ID = FPrimaryAssetId(FPrimaryAssetType(TEXT("FOLDItemDefinition")), FName(TEXT("TestItem")));
	auto& Avatar = Save->Actors.Add(Hero);
	Avatar.ActorSubtype = AFOLDCharacter::StaticClass();
	Avatar.Transform = FTransform::Identity;
	Avatar.ControlRotator = FRotator::ZeroRotator;
	Save->Characters[Hero].Resources.bCreated = true;
	Save->Characters[Hero].Resources.bHasHome = true;
	Save->Characters[Hero].Resources.Home = FVector(100, 50, 20);
	Save->Simulation.Karma = -15;
	FFOLDConsequence Recovery;
	Recovery.KarmaDelta = 5;
	Save->Simulation.Schedule(7, Recovery);
	return Save;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDIndividualSaveTest, "FOLD.Save.Individual",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDIndividualSaveTest::RunTest(const FString& Parameters)
{
	auto* Save = MakeVersionOneSave();
	if (!Save->Migrate()) return false;
	const auto A = Save->Party[0];
	const auto B = FGuid::NewGuid();
	auto* Template = LoadObject<UFOLDCharacterDefinition>(nullptr, TEXT("/Game/Characters/Definitions/DA_FieldMedic.DA_FieldMedic"));
	if (!Template) return false;
	auto& First = Save->Characters[A];
	First.Definition.ID = Template->GetPrimaryAssetId();
	First.Definition.Asset = Template;
	First.Resources.bCreated = false;
	auto& One = First.Resources.Individual;
	One.Identity.Name = TEXT("Дина");
	One.Identity.Age = 37;
	One.Identity.Gender = TEXT("Female");
	One.Appearance.Beard = TEXT("Bare");
	One.Appearance.Portrait = TEXT("PartyHUD.Medic");
	One.bOverrideTraits = true;
	One.Traits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Character.Trait.Heart")));
	const auto Avatar = Save->Actors[A];
	Save->Actors.Add(B,Avatar);
	Save->Maps[Save->CurrentLevel].GameplayActorsID.Add(B);
	const auto Definition = First.Definition;
	auto& Second = Save->Characters.Add(B);
	if (!GetDefault<UFOLDProgressionSettings>()->Initialize(Second.Progression)) return false;
	Second.Definition = Definition;
	Second.Resources.Individual.Identity.Name = TEXT("Борис");
	Second.Resources.Individual.Appearance.Portrait = TEXT("RemovedFace");
	Second.Resources.Individual.bOverrideTraits = true;
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Encode two instances"),Save->ValidateReferences() && UFOLDSaveGame::Encode(Save,Bytes))) return false;
	auto* Copy = UFOLDSaveGame::Decode(Bytes);
	if (!Copy || !Copy->Migrate() || !Copy->ValidateReferences()) return false;
	const auto& Saved = Copy->Characters[A].Resources.Individual;
	TestTrue(TEXT("Same template distinct records"), Copy->Characters[A].Definition.Resolve()==Template
		&& Copy->Characters[B].Definition.Resolve()==Template && Saved.Identity.Name==TEXT("Дина")
		&& Saved.Identity.Age==37 && Saved.Identity.Gender==TEXT("Female") && Saved.Appearance.Beard==TEXT("Bare")
		&& Saved.Traits.HasTagExact(FGameplayTag::RequestGameplayTag(TEXT("Character.Trait.Heart"))) && Copy->Characters[A].Items.Num()==1);
	auto& Other = Copy->Characters[B].Resources.Individual;
	TestTrue(TEXT("Missing cosmetic retained"), Other.Identity.Name==TEXT("Борис") && Other.bOverrideTraits
		&& Other.Traits.IsEmpty() && Other.Appearance.Portrait==TEXT("RemovedFace"));
	Other.Identity.Age = -1;
	TestFalse(TEXT("Reject damaged identity"), Copy->ValidateReferences());
	Other.Identity.Age = 21;
	Other.bOverrideTraits = false;
	Other.Traits = Saved.Traits;
	TestFalse(TEXT("Reject ambiguous inheritance"), Copy->ValidateReferences());
	Save->Version = 7;
	Save->Characters[A].Resources.Individual = {};
	TestTrue(TEXT("Old record inherits without redistributing"), Save->Migrate() && Save->ValidateReferences()
		&& Save->Characters[A].Resources.Individual.Identity.Name.IsEmpty()
		&& !Save->Characters[A].Resources.Individual.bOverrideTraits && Save->Characters[A].Resources.Health==12
		&& Save->Characters[A].Progression.TaggedSkills.IsEmpty() && Save->Characters[A].Items.Num()==1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPartySaveTest, "FOLD.Save.Party",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPartySaveTest::RunTest(const FString& Parameters)
{
	auto* Save = MakeVersionOneSave();
	if (!TestTrue(TEXT("Migrate baseline"), Save->Migrate() && Save->ValidateReferences())) return false;
	const auto Hero = Save->Party[0];
	Save->Version = 6;
	Save->PartyOrder = {};
	if (!TestTrue(TEXT("v6 binds the original hero"), Save->Migrate() && Save->ValidateReferences()
		&& Save->PartyOrder.Active == Hero && Save->PartyOrder.Groups.Num() == 1)) return false;
	const auto Original = Save->PartyOrder;
	auto& Order = Save->PartyOrder;
	Order.Groups.AddDefaulted();
	TestFalse(TEXT("No empty chain"), Save->ValidateReferences());
	Order = Original;
	Order.Groups[0].Members.Add(Hero);
	TestFalse(TEXT("No duplicate traveller"), Save->ValidateReferences());
	Order = Original;
	Order.Groups[0].Members.Add(FGuid::NewGuid());
	TestFalse(TEXT("No unknown traveller"), Save->ValidateReferences());
	Order = Original;
	Order.Groups[0].Formation = static_cast<EFOLDFormation>(255);
	TestFalse(TEXT("No unknown formation"), Save->ValidateReferences());
	Order = Original;
	Order.Active.Invalidate();
	TestFalse(TEXT("Missing selection"), Save->ValidateReferences());
	Order = Original;
	Save->Characters[Hero].Resources.Health = 0.f;
	TestFalse(TEXT("No dead leader"), Save->ValidateReferences());
	Save->Characters[Hero].Resources.Health = 12.f;
	FFOLDConditionState Knockout;
	Knockout.Type = EFOLDConditionType::Unconscious;
	Knockout.RemainingTurns = 2;
	Save->Characters[Hero].Resources.Conditions.Add(Knockout);
	TestFalse(TEXT("No unconscious leader"), Save->ValidateReferences());
	Save->Version = 6;
	TestTrue(TEXT("Do not revive incapacitated heroes"), Save->Migrate() && !Order.Active.IsValid()
		&& !Order.Groups[0].Leader.IsValid() && Save->ValidateReferences());
	auto* Live = NewObject<UFOLDParty>();
	Live->BindPlayer(Hero);
	TestFalse(TEXT("Reject before publishing"), Live->RestoreOrder(Order,{}));
	TestTrue(TEXT("Old order intact"), Live->GetOrder() == Original);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDRecoveryTest, "FOLD.Save.Recovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDRecoveryTest::RunTest(const FString& Parameters)
{
	const FString Slot = TEXT("FOLDTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const FString Backup = Slot + TEXT(".previous");
	if (!TestFalse(TEXT("New isolated slot"), FOLDSlotStorage::Exists(Slot))) return false;
	ON_SCOPE_EXIT
	{
		for (const auto& Key : {Slot, Backup})
			if (UGameplayStatics::DoesSaveGameExist(Key,0)) UGameplayStatics::DeleteGameInSlot(Key,0);
	};
	bool bRecovered = false;
	TestNull(TEXT("Missing slot"), FOLDSlotStorage::Read(Slot,bRecovered));
	auto* Original = MakeVersionOneSave();
	const FGuid Campaign = Original->CampaignID;
	TArray<uint8> Bytes;
	if (!UFOLDSaveGame::Encode(Original,Bytes)
		|| !TestTrue(TEXT("First write"), FOLDSlotStorage::Replace(Slot,Bytes,&UGameplayStatics::SaveDataToSlot))) return false;
	Original->CampaignID = FGuid::NewGuid();
	if (!UFOLDSaveGame::Encode(Original,Bytes)) return false;
	auto Truncate = [](const TArray<uint8>& Data,const FString& Name,int32 User)
	{
		return UGameplayStatics::SaveDataToSlot(TArray<uint8>{1,2},Name,User);
	};
	TestFalse(TEXT("Short backup aborts before overwrite"), FOLDSlotStorage::Replace(Slot,Bytes,Truncate));
	auto* Old = FOLDSlotStorage::Read(Slot,bRecovered);
	TestTrue(TEXT("Primary preserved"), Old && !bRecovered && Old->CampaignID == Campaign);
	auto FailPrimary = [&](const TArray<uint8>& Data,const FString& Name,int32 User)
	{
		if (Name != Slot) return UGameplayStatics::SaveDataToSlot(Data,Name,User);
		Truncate(Data,Name,User);
		return false;
	};
	TestFalse(TEXT("Interrupted overwrite"), FOLDSlotStorage::Replace(Slot,Bytes,FailPrimary));
	auto* Restored = FOLDSlotStorage::Read(Slot,bRecovered);
	TestTrue(TEXT("Recover and migrate previous schema"), Restored && bRecovered && Restored->CampaignID == Campaign
		&& Restored->Migrate() && Restored->ValidateReferences());
	TestTrue(TEXT("Retry after interruption"), FOLDSlotStorage::Replace(Slot,Bytes,&UGameplayStatics::SaveDataToSlot));
	auto* Latest = FOLDSlotStorage::Read(Slot,bRecovered);
	TestTrue(TEXT("Valid primary wins"), Latest && !bRecovered && Latest->CampaignID == Original->CampaignID);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDSlotTest, "FOLD.Save.RoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDSlotTest::RunTest(const FString& Parameters)
{
	auto* Save = MakeVersionOneSave();
	const auto Hero = Save->Party[0];
	const auto Stack = Save->Characters[Hero].Items[0];
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Encode"), UFOLDSaveGame::Encode(Save, Bytes))) return false;
	const auto Before = Bytes;
	TestFalse(TEXT("Reject empty save"), UFOLDSaveGame::Encode(nullptr, Bytes));
	TestTrue(TEXT("Failed write leaves slot buffer intact"), Bytes == Before);
	TestNotNull(TEXT("Read without consuming checksum"), UFOLDSaveGame::Decode(Bytes));
	TestTrue(TEXT("Decoding leaves bytes intact"), Bytes == Before);
	auto Damaged = Bytes;
	Damaged[0] ^= 1;
	TestNull(TEXT("Damaged input rejected before deserializing"), UFOLDSaveGame::Decode(Damaged));
	auto* Loaded = UFOLDSaveGame::Decode(Bytes);
	if (!TestTrue(TEXT("Migrate and validate"), Loaded && Loaded->Migrate() && Loaded->ValidateReferences())) return false;
	TestTrue(TEXT("Round trip"), Loaded->Maps.Num() == 2 && Loaded->Characters[Hero].Resources.Health == 12.f
		&& Loaded->Items[Stack].Quantity == 4 && Loaded->Simulation.Events.Num() == 1);
	const auto& Snapshot = Loaded->Characters[Hero].Resources;
	TestTrue(TEXT("Creation and resident origin survive serialization"), Snapshot.bCreated && Snapshot.bHasHome
		&& Snapshot.Home.Equals(FVector(100, 50, 20)));
	TestTrue(TEXT("Scheduled karma survives serialization"), Loaded->Simulation.Karma == -15
		&& Loaded->Simulation.Advance(7) && Loaded->Simulation.Advance(7) && Loaded->Simulation.Karma == -10);
	Loaded->Characters[Hero].Items.Add(Stack);
	TestFalse(TEXT("Duplicate stack"), Loaded->ValidateReferences());
	Loaded->Characters[Hero].Items.Pop();
	Loaded->Version = 2;
	Loaded->DialogueRewards.AddTag(FOLDTags::Inspect);
	TestTrue(TEXT("No inferred rewards for old saves"), Loaded->Migrate() && Loaded->DialogueRewards.IsEmpty());
	Loaded->DialogueMemory.Add(Loaded->Party[0]).AddTag(FOLDTags::Inspect);
	Loaded->DialogueRewards.AddTag(FOLDTags::Use);
	const FPrimaryAssetId Conversation(FPrimaryAssetType(TEXT("FOLDDialogueDefinition")), FName(TEXT("Greeting")));
	const FGuid Choice = FGuid::NewGuid();
	Loaded->Version = 3;
	Loaded->DialogueHistory.Add(Hero);
	TestTrue(TEXT("Migrate explicit memory without inferring choices"), Loaded->Migrate() && Loaded->DialogueHistory.IsEmpty());
	Loaded->DialogueHistory.Add(Hero).Conversations.Add(Conversation).Chosen.Add(Choice);
	Bytes.Reset();
	if (!TestTrue(TEXT("Encode memory"), UFOLDSaveGame::Encode(Loaded, Bytes))) return false;
	auto* Restored = UFOLDSaveGame::Decode(Bytes);
	TestTrue(TEXT("Memory survives serialization"), Restored && Restored->ValidateReferences() && Restored->DialogueRewards.HasTagExact(FOLDTags::Use)
		&& Restored->DialogueMemory.FindRef(Loaded->Party[0]).HasTagExact(FOLDTags::Inspect));
	auto* Memory = NewObject<UFOLDDialogueMemory>(NewObject<UGameInstance>());
	if (!TestTrue(TEXT("History validated"), Restored && Memory->ValidateSave(*Restored))) return false;
	Memory->RestoreSave(*Restored);
	TestTrue(TEXT("Remember selected reply"), Memory->RecallReplies(Hero, Conversation).Contains(Choice));
	TestTrue(TEXT("Other NPC has a separate history"), Memory->RecallReplies(FGuid::NewGuid(), Conversation).IsEmpty());
	TestTrue(TEXT("Other dialogue has a separate history"), Memory->RecallReplies(Hero,
		FPrimaryAssetId(Conversation.PrimaryAssetType, FName(TEXT("Other")))).IsEmpty());
	Restored->DialogueHistory[Hero].Conversations[Conversation].Chosen.Add(FGuid());
	TestFalse(TEXT("Invalid reply identity"), Memory->ValidateSave(*Restored));
	Loaded->Version = 999;
	TestFalse(TEXT("No unknown migrations"), Loaded->Migrate());
	auto* Slots = NewObject<UPersistentDataSubsystem>(NewObject<UGameInstance>());
	TestTrue(TEXT("Reject path"), Slots->LoadGame(TEXT("../test")) == EFOLDSlotResult::InvalidName);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDRouteTest, "FOLD.Travel.Route",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDRouteTest::RunTest(const FString& Parameters)
{
	FFOLDRoute Route;
	Route.Origin = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/L_FOLDSettlement.L_FOLDSettlement")));
	Route.Destination = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/L_FOLDDepot.L_FOLDDepot")));
	Route.EncounterChance = 25;
	Route.EncounterMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/L_FOLDRange.L_FOLDRange")));
	TSoftObjectPtr<UWorld> Result;
	FGameplayTag Arrival;
	const FName Start(TEXT("/Game/Maps/L_FOLDSettlement"));
	TestFalse(TEXT("Invalid origin"), Route.PickDestination(NAME_None, 25, Result, Arrival));
	TestTrue(TEXT("Encounter boundary"), Route.PickDestination(Start, 25, Result, Arrival) && Result == Route.EncounterMap);
	TestTrue(TEXT("Normal arrival"), Route.PickDestination(Start, 26, Result, Arrival) && Result == Route.Destination);
	Route.Origin = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/UEDPIE_2_L_FOLDSettlement.L_FOLDSettlement")));
	Route.Destination = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/UEDPIE_2_L_FOLDDepot.L_FOLDDepot")));
	TestTrue(TEXT("PIE return trip uses the original packages"), Route.PickDestination(Start, 26, Result, Arrival)
		&& UFOLDStatics::GetMapPackage(Result) == FName(TEXT("/Game/Maps/L_FOLDDepot")));
	Route.Destination.Reset();
	TestTrue(TEXT("Missing destination stays invalid"), UFOLDStatics::GetMapPackage(Route.Destination).IsNone());
	TestFalse(TEXT("Reject empty return trip"), Route.PickDestination(Start, 26, Result, Arrival));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDTravelArrivalTest, "FOLD.Travel.Arrival",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDTravelArrivalTest::RunTest(const FString& Parameters)
{
	auto* State = NewObject<UFOLDWorldStateSubsystem>(NewObject<UGameInstance>());
	FFOLDConsequence Event;
	Event.Add.AddTag(FOLDTags::OpenDoor);
	TestTrue(TEXT("Scheduled event"), State->Schedule(10, Event).IsValid());
	const FName Map(TEXT("/Game/Maps/L_FOLDDepot"));
	const FName Other(TEXT("/Game/Maps/L_FOLDSettlement"));
	FFOLDPendingTravel Request;
	FGameplayTag Spawn;

	TestTrue(TEXT("Reserve trip"), Request.Begin(Map, FOLDTags::Player, 10));
	TestFalse(TEXT("Reject overlapping travel"), Request.Begin(Other, FOLDTags::Use, 60));
	Request.Cancel();
	TestTrue(TEXT("Failed restore cannot consume time"), Request.Commit(Map, State, Spawn)
		&& !Spawn.IsValid() && State->GetMinutes() == 0);
	TestTrue(TEXT("A different map discards the pending trip"), Request.Begin(Map, FOLDTags::Player, 10)
		&& Request.Commit(Other, State, Spawn) && !Spawn.IsValid() && !Request.IsPending() && State->GetMinutes() == 0);

	TestTrue(TEXT("Restored destination"), Request.Begin(Map, FOLDTags::Player, 10)
		&& Request.Commit(Map, State, Spawn) && Spawn == FOLDTags::Player && State->GetMinutes() == 10);
	auto* Save = NewObject<UFOLDSaveGame>();
	State->CaptureSave(*Save);
	TestTrue(TEXT("Due event applied"), Save->Simulation.Events.IsEmpty()
		&& Save->Simulation.Facts.HasTagExact(FOLDTags::OpenDoor));
	TestTrue(TEXT("No repeated spawn or charge"), Request.Commit(Map, State, Spawn)
		&& !Spawn.IsValid() && State->GetMinutes() == 10);
	auto* RouteState = NewObject<UFOLDWorldStateSubsystem>(NewObject<UGameInstance>());
	FFOLDConsequence Recovery;
	Recovery.Add.AddTag(FOLDTags::Cleared);
	Recovery.KarmaDelta = 5;
	TestTrue(TEXT("Recovery starts at handoff"), RouteState->Advance(457) && RouteState->Schedule(60, Recovery).IsValid());
	TestTrue(TEXT("Outward trip before deadline"), Request.Begin(Map, FOLDTags::Arrival, 30)
		&& Request.Commit(Map, RouteState, Spawn) && Spawn == FOLDTags::Arrival && RouteState->Karma() == 0);
	TestTrue(TEXT("Return crosses deadline"), Request.Begin(Other, FOLDTags::Arrival, 30)
		&& Request.Commit(Other, RouteState, Spawn) && RouteState->GetMinutes() == 517
		&& RouteState->HasFact(FOLDTags::Cleared) && RouteState->Karma() == 5);
	TestTrue(TEXT("Delayed effect is consumed"), RouteState->Advance(360) && RouteState->Karma() == 5);
	TestTrue(TEXT("Prepare overflow"), State->Advance(MAX_int64 - 10) && Request.Begin(Map, FOLDTags::Player, 1));
	TestFalse(TEXT("Reject overflow"), Request.Commit(Map, State, Spawn));
	TestTrue(TEXT("Failure clears request"), !Spawn.IsValid() && !Request.IsPending() && State->GetMinutes() == MAX_int64);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDEncounterTest, "FOLD.Combat.Guards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDEncounterTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World"), World)) return false;
	auto* Fight = World->GetSubsystem<UFOLDCombatSubsystem>();
	if (TestNotNull(TEXT("Combat subsystem"), Fight))
	{
		TestFalse(TEXT("No commands from a missing actor"), Fight->CanAct(nullptr));
		TestFalse(TEXT("No empty encounter"), Fight->Start({}, {}));
		TestFalse(TEXT("Missing actors cannot start hostilities"), Fight->StartHostilities(nullptr, nullptr, nullptr));
		bool bCommitted = false;
		const auto Result = Fight->TryStart({nullptr}, {nullptr}, [&bCommitted]() { bCommitted = true; return true; });
		TestTrue(TEXT("Invalid allies reported"), Result == EFOLDEncounterStart::InvalidAllies);
		TestFalse(TEXT("No dialogue effects for an invalid team"), bCommitted);
		auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>();
		if (TestNotNull(TEXT("Modes"), Modes))
		{
			TestFalse(TEXT("Failed encounter leaves exploration intact"), Modes->IsInCombat());
			TestTrue(TEXT("Enter manual grid mode"), Modes->ToggleCombatMode());
			TestFalse(TEXT("Grid movement does not create an encounter"), Fight->HasEncounter());
			TestFalse(TEXT("Failure preserves manual grid mode"), Fight->Start({}, {}));
			TestTrue(TEXT("Still in grid mode"), Modes->IsInCombat());
			Modes->ToggleCombatMode();
		}
		TestFalse(TEXT("No turn without participant"), Fight->EndTurn(nullptr));
		TestTrue(TEXT("No implicit attack"), Fight->Preview(nullptr, nullptr, {}).Result == EFOLDActionResult::NotReady);
	}
	auto* View = NewObject<UFOLDPresentation>();
	TestFalse(TEXT("Gameplay enabled"), View->BlocksGameplay());
	World->DestroyWorld(false);
	return true;
}
#endif
