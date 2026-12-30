#include "UI/FOLDCharacterPreview.h"

#include "Character/FOLDAppearanceCatalog.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Text/STextBlock.h"

FFOLDCharacterPreview::~FFOLDCharacterPreview()
{
	Clear();
}

void FFOLDCharacterPreview::Clear()
{
	Parts.Reset();
	Camera.Reset();
	Mesh.Reset();
	if (Stage.IsValid() && !Stage->IsActorBeingDestroyed()) Stage->Destroy();
	Stage.Reset();
}

void FFOLDCharacterPreview::Turn(float Degrees)
{
	Yaw = FRotator::NormalizeAxis(Yaw + Degrees);
	if (!Mesh.IsValid() || !Camera.IsValid()) return;
	Mesh->SetRelativeRotation(FRotator(0, Yaw - 90.f, 0));
	Camera->CaptureSceneDeferred();
}

TSharedRef<SWidget> FFOLDCharacterPreview::Show(UWorld& World, const UFOLDCharacterDefinition& Type,
	const FFOLDCharacterAppearance& Look)
{
	if (!Stage.IsValid())
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		auto* Model = World.SpawnActor<AActor>(AActor::StaticClass(), FTransform(FVector(0,0,50000)), Params);
		if (!Model) return SNew(STextBlock).Text(NSLOCTEXT("FOLD","NoModel","Предпросмотр недоступен"));
		Stage = Model;
		auto* Root = NewObject<USceneComponent>(Model, NAME_None, RF_Transient);
		Model->SetRootComponent(Root);
		Root->RegisterComponent();
		Root->SetWorldLocation(FVector(0,0,50000));
		auto* Body = NewObject<USkeletalMeshComponent>(Model, NAME_None, RF_Transient);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetCanEverAffectNavigation(false);
		Body->SetVisibleInSceneCaptureOnly(true);
		Body->SetupAttachment(Root);
		Body->RegisterComponent();
		Mesh = Body;

		auto* Light = NewObject<UPointLightComponent>(Model, NAME_None, RF_Transient);
		Light->SetupAttachment(Root);
		Light->SetRelativeLocation(FVector(-180,100,250));
		Light->SetIntensity(3800);
		Light->SetAttenuationRadius(530.f);
		Light->SetCastShadows(false);
		Light->RegisterComponent();

		auto* Capture = NewObject<USceneCaptureComponent2D>(Model, NAME_None, RF_Transient);
		Capture->SetupAttachment(Root);
		Capture->SetRelativeLocationAndRotation(FVector(-390,0,118), FRotator(-3.3,0,0));
		Capture->FOVAngle = 24.f;
		Capture->bCaptureEveryFrame = false;
		Capture->bCaptureOnMovement = false;
		Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
		Capture->CaptureSource = SCS_FinalColorLDR;
		Capture->ShowFlags.SetAtmosphere(false);
		Capture->ShowFlags.SetFog(false);
		Capture->PostProcessSettings.bOverride_AutoExposureMinBrightness = true;
		Capture->PostProcessSettings.bOverride_AutoExposureMaxBrightness = true;
		Capture->PostProcessSettings.AutoExposureMinBrightness = 0.f;
		Capture->PostProcessSettings.AutoExposureMaxBrightness = 0.f;
		auto* Target = NewObject<UTextureRenderTarget2D>(Model);
		Target->ClearColor = FLinearColor(.005f,.018f,.006f,1);
		Target->InitCustomFormat(512, 800, PF_FloatR11G11B10, false);
		Target->UpdateResourceImmediate();
		Capture->TextureTarget = Target;
		Capture->RegisterComponent();
		Camera = Capture;
	}
	UFOLDAppearanceCatalog::Assemble(*Mesh.Get(), Type, Look, nullptr, Parts);
	for (const auto& Part : Parts) Part->SetVisibleInSceneCaptureOnly(true);
	Camera->ClearShowOnlyComponents();
	Camera->ShowOnlyActorComponents(Stage.Get());
	Turn(0);
	auto Brush = MakeShared<FSlateBrush>();
	Brush->SetResourceObject(Camera->TextureTarget);
	Brush->SetImageSize(FVector2f(512,800));
	return SNew(SImage).Visibility(EVisibility::HitTestInvisible)
		.Image_Lambda([Brush]() -> const FSlateBrush* { return &Brush.Get(); });
}
