#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Actions/FOLDActionPresentation.h"
#include "Character/FOLDAppearanceCatalog.h"
#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Items/FOLDItem.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDAppearanceTest, "FOLD.Character.Appearance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDAppearanceTest::RunTest(const FString& Parameters)
{
	auto* Type = LoadObject<UFOLDCharacterDefinition>(nullptr, TEXT("/Game/Characters/Definitions/DA_SettlerHero.DA_SettlerHero"));
	const auto* Catalog = Type ? Type->Looks.Get() : nullptr;
	if (!TestNotNull(TEXT("Appearance catalog"), Catalog)) return false;
	TestTrue(TEXT("Material for per-instance tint"), Catalog->TintMaterial != nullptr);
	auto Look = Catalog->Initial;
	TestTrue(TEXT("Valid defaults"), Catalog->Normalize(Look));
	const auto Bodies = Catalog->Choices(EFOLDPart::Body, {});
	TestTrue(TEXT("Two rigs"), Bodies.Num() >= 2);
	for (const auto* Body : Bodies)
	{
		TestNotNull(TEXT("Skeletal mesh"), Body->BodyMesh.LoadSynchronous());
		for (int32 I = 1; I <= int32(EFOLDPart::Portrait); ++I)
			TestTrue(TEXT("Each field can be changed"), Catalog->Choices(EFOLDPart(I), Body->Key).Num() >= 2);
	}
	Look.Hair = TEXT("Bob");
	Look.Body = TEXT("Quinn");
	TestTrue(TEXT("Allowed cut"), Catalog->Normalize(Look));
	Look.Body = TEXT("Manny");
	TestFalse(TEXT("Reject incompatible cut"), Catalog->Normalize(Look));
	TestTrue(TEXT("Recover compatible cut"), Look.Hair != TEXT("Bob") && Catalog->Normalize(Look));
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Hero = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
	auto* Helmet = LoadObject<UFOLDItemDefinition>(nullptr, TEXT("/Game/Items/DA_FieldHelmet.DA_FieldHelmet"));
	if (!Hero || !Helmet) return false;
	auto* Item = Registry->CreateItem(Helmet);
	if (!Item || !Hero->AddItem(Item)) return false;
	const auto* Visuals = Item->Fragment<UFOLDActionVisuals>();
	TestTrue(TEXT("Helmet masks hair"), Visuals && Visuals->Mesh && Visuals->bHideHair);
	int32 Changes = 0;
	auto& Bag = *Hero->Inventory;
	const auto Handle = Bag.OnEquipmentChanged().AddLambda([&Changes](){ ++Changes; });
	TestTrue(TEXT("Equip, reject duplicate, change hand and remove"), Bag.Equip(Item) && !Bag.Equip(Item)
		&& Bag.SwitchHand() && Bag.Unequip(FOLDTags::Headwear) && !Bag.Unequip(FOLDTags::Headwear));
	Bag.OnEquipmentChanged().Remove(Handle);
	TestEqual(TEXT("Only actual changes refresh"), Changes, 3);
	return true;
}

#endif
