#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/FOLDCombatRules.h"
#include "Misc/AutomationTest.h"
#include "UI/FOLDRetroCanvas.h"
#include "UI/FOLDStartMenu.h"
#include "UI/FOLDInteractionPopup.h"
#include "Engine/UserInterfaceSettings.h"
#include "Engine/Texture2D.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#endif
#include "Layout/ArrangedChildren.h"
#include "SaveGame/PersistentDataSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDRetroThemeTest, "FOLD.UI.Retro.Theme",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDRetroThemeTest::RunTest(const FString& Parameters)
{
	auto* Theme = UFOLDRetroTheme::Get();
	if (!TestNotNull(TEXT("Load the game theme"),Theme)) return false;
	FString Error;
	if (!Theme->IsComplete(Error)) AddError(Error);
	TestEqual(TEXT("Separate PartyHUD textures"),Theme->PartySizes.Num(),45);
#if WITH_EDITOR
	TArray<UTexture*> Pending;
	for (const auto& Pair : Theme->PartySizes)
		if (auto* Image = Theme->Texture(Pair.Key)) Pending.Add(Image);
	FTextureCompilingManager::Get().FinishCompilation(Pending);
#endif
	for (const auto& Pair : Theme->PartySizes)
	{
		auto* Art = Theme->Texture(Pair.Key);
		const FString Label = Pair.Key.ToString();
		if (!TestNotNull(Label,Art)) continue;
		const int32 W = int32(2*Pair.Value.X), H = int32(2*Pair.Value.Y);
#if WITH_EDITOR
		TestEqual(Label+TEXT(" source width"),Art->Source.GetSizeX(),W);
		TestEqual(Label+TEXT(" source height"),Art->Source.GetSizeY(),H);
#endif
		if (FApp::CanEverRender())
		{
			TestEqual(Label+TEXT(" platform width"),Art->GetSizeX(),W);
			TestEqual(Label+TEXT(" platform height"),Art->GetSizeY(),H);
		}
		TestTrue(Label+TEXT(" SRGB"),Art->SRGB != 0);
		TestTrue(Label+TEXT(" resident"),Art->NeverStream != 0);
		TestFalse(Label+TEXT(" discard alpha"),Art->CompressionNoAlpha != 0);
	}
	TSet<FName> Portraits;
	for (const auto& Pair : Theme->PartyPortraits)
	{
		TestNotNull(Pair.Key.ToString(), Pair.Key.TryLoad());
		TestTrue(TEXT("Party uses its own portrait"), Theme->PartySizes.Contains(Pair.Value)
			&& Pair.Value.ToString().StartsWith(TEXT("PartyHUD.")) && Theme->Texture(Pair.Value));
		Portraits.Add(Pair.Value);
	}
	TestTrue(TEXT("Six distinct squad portraits"), Portraits.Num() >= 6);
	for (const auto* Name : {TEXT("Courier"), TEXT("Medic")})
	{
		auto* Base = Theme->Texture(Name);
		auto* Portrait = Theme->Texture(FName(*(FString(TEXT("PartyHUD.")) + Name)));
		TestTrue(TEXT("Party portrait keeps the original artwork"), Base && Portrait && Base != Portrait);
	}
	const TCHAR* Pages[] = { TEXT("HUD"), TEXT("Inventory"), TEXT("UseOn"), TEXT("Loot"), TEXT("Dialogue"),
		TEXT("SceneTalk"), TEXT("Barter"), TEXT("Review"), TEXT("Sheet"), TEXT("Creation"), TEXT("Perks"),
		TEXT("Select"), TEXT("Target"), TEXT("Skilldex"), TEXT("Status"), TEXT("Journal"), TEXT("CombatLog"),
		TEXT("Rest"), TEXT("Archive"), TEXT("World"), TEXT("Town"), TEXT("Automap"), TEXT("Menu"), TEXT("Save"),
		TEXT("Load"), TEXT("Options"), TEXT("Preferences"), TEXT("Amount"), TEXT("Timer"), TEXT("Confirm"),
		TEXT("Party"), TEXT("Context"), TEXT("Quick"), TEXT("Name"), TEXT("Age"), TEXT("Gender"), TEXT("Tactics") };
	for (auto* Page : Pages)
	{
		auto* View = Theme->Views.Find(Page);
		if (TestNotNull(Page,View)) TestTrue(Page,View->Size.X>0 && View->Size.Y>0 && !View->Decor.IsEmpty());
	}
	for (const auto& Pair : GetDefault<UFOLDCombatRules>()->Zones)
	{
		const auto Name = StaticEnum<EFOLDBodyPart>()->GetNameStringByValue(int64(Pair.Key));
		const auto* Zone = Theme->Zones.Find(FName(*Name));
		if (TestNotNull(*Name,Zone)) TestTrue(*Name,Zone->HitSize.X>0 && Zone->HitSize.Y>0 && !Zone->Label.IsEmpty());
	}
	const auto* Left = Theme->Zones.Find(TEXT("LeftArm"));
	const auto* Right = Theme->Zones.Find(TEXT("RightArm"));
	TestTrue(TEXT("Facing the target reverses screen sides"),Left && Right && Left->Point.X>Right->Point.X);
	TestEqual(TEXT("Missing icon uses fallback"),Theme->Art(nullptr),FName(TEXT("Unknown")));
	TestTrue(TEXT("Missing portrait keeps the scene"),Theme->Art(nullptr,NAME_None).IsNone());
	TestTrue(TEXT("Slot failures are distinguishable"),FOLDRetro::SlotMessage(EFOLDSlotResult::ReadFailed)
		!= FOLDRetro::SlotMessage(EFOLDSlotResult::WriteFailed));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDRetroLayoutTest, "FOLD.UI.Retro.Layout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDRetroLayoutTest::RunTest(const FString& Parameters)
{
	const auto* Theme = UFOLDRetroTheme::Get();
	if (!TestNotNull(TEXT("Theme"), Theme)) return false;
	const auto* HUD = Theme->Views.Find(TEXT("HUD"));
	if (!TestNotNull(TEXT("HUD"), HUD)) return false;
	TestTrue(TEXT("HUD design size"), HUD->Size == FVector2D(640,100));
	const FIntPoint Sizes[] = {{1024,768},{1280,720},{1280,800},{1366,768},{1920,1080},
		{1920,1200},{2560,1440},{3440,1440},{3840,2160}};
	for (const auto& View : Sizes)
	{
		const float Scale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(View);
		TestTrue(TEXT("Single engine scale"), FMath::IsNearlyEqual(Scale, FMath::Min(View.X/1920.f,View.Y/1080.f)));
		for (const auto& Pair : Theme->Views)
		{
			const auto& Panel = Pair.Value;
			TestTrue(*Pair.Key.ToString(), Panel.Size.X*2*Scale <= View.X+.01
				&& (Panel.Size.Y*2+(Panel.bOverHUD ? 200 : 0))*Scale <= View.Y+.01);
			if (!Panel.bOverHUD || Pair.Key == TEXT("Context")) continue;
			auto Window = FOLDRetro::FFOLDRetroCanvas(Pair.Key).Finish(Theme);
			Window->SlatePrepass(Scale);
			const FVector2f Space(View.X/Scale, View.Y/Scale);
			const auto Root = FGeometry::MakeRoot(Space,FSlateLayoutTransform(1.f));
			FArrangedChildren Area(EVisibility::Visible);
			Window->ArrangeChildren(Root,Area);
			if (!TestEqual(TEXT("Available area"),Area.Num(),1)) return false;
			FArrangedChildren Frames(EVisibility::Visible);
			Area[0].Widget->ArrangeChildren(Area[0].Geometry,Frames);
			if (!TestEqual(TEXT("One frame"),Frames.Num(),1)) return false;
			const auto& Frame = Frames[0].Geometry;
			const bool bSkill = Pair.Key == TEXT("Skilldex");
			const FVector2D Expected(bSkill ? Space.X/2.+640.-Panel.Size.X*2. : Space.X/2.-Panel.Size.X,
				bSkill ? Space.Y-200.-Panel.Size.Y*2. : (Space.Y-200.)/2.-Panel.Size.Y);
			TestTrue(*Pair.Key.ToString(), FVector2D(Frame.GetAbsolutePosition()).Equals(Expected,.05)
				&& FVector2D(Frame.GetLocalSize()).Equals(Panel.Size*2.,.05));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPopupTest, "FOLD.UI.Context",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPopupTest::RunTest(const FString& Parameters)
{
	auto* Menu = NewObject<UFOLDInteractionPopup>();
	auto Measure = [Menu](int32 Count, const FString& Label)
	{
		TArray<FText> Labels;
		Labels.Init(FText::FromString(Label), Count);
		Menu->Configure(MoveTemp(Labels), {});
		auto Widget = Menu->BuildMenu();
		Widget->SlatePrepass(1.f);
		return FVector2D(Widget->GetDesiredSize());
	};
	for (int32 Pass=0; Pass<20; ++Pass)
	{
		const auto Many = Measure(4,TEXT("Осмотреть"));
		const auto One = Measure(1,TEXT("Осмотреть"));
		TestEqual(TEXT("One button only"),One,FVector2D(292,76));
		TestEqual(TEXT("Four buttons"),Many.Y,4.*One.Y);
		TestEqual(TEXT("No spare slots"),Measure(0,TEXT("")).Y,0.);
	}
	const auto Long = Measure(1,FString::ChrN(300,TCHAR('W')));
	TestTrue(TEXT("Long labels wrap"),Long.Y>76 && Long.Y<=760);
	for (double X : {-8.,1928.}) for (double Y : {-8.,1088.})
	{
		const auto P = UFOLDInteractionPopup::Placement({X,Y},Long,{1920,1080});
		TestTrue(TEXT("Clamped in both axes"), P.Left>=0 && P.Top>=0 && P.Left+Long.X<=1920 && P.Top+Long.Y<=1080);
	}
	return true;
}
#endif
