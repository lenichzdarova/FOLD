#include "GameplayActors/FOLDHumanoid.h"

#include "AI/FOLDAIController.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

AFOLDHumanoid::AFOLDHumanoid(const FObjectInitializer& Initializer) : Super(Initializer)
{
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AFOLDAIController::StaticClass();
	GetCapsuleComponent()->InitCapsuleSize(40.f, 96.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -96), FRotator(0, -90, 0));
}

void AFOLDHumanoid::ApplyAppearance(const UFOLDCharacterDefinition& Definition)
{
	if (auto* MeshAsset = Definition.Mesh.LoadSynchronous()) GetMesh()->SetSkeletalMeshAsset(MeshAsset);
	if (Definition.Animation) GetMesh()->SetAnimInstanceClass(Definition.Animation);
}

#if WITH_EDITOR
void AFOLDHumanoid::ConfigurePlacement(UFOLDCharacterDefinition& Definition, FGameplayTag Role)
{
	Template = &Definition;
	IDComponent->Tag = Role;
	ApplyAppearance(Definition);
}
#endif

void AFOLDHumanoid::BeginPlay()
{
	Super::BeginPlay();
	if (const auto* Instance = GetEntityInstance())
		if (const auto* Definition = Cast<UFOLDCharacterDefinition>(Instance->GetDefinition())) ApplyAppearance(*Definition);
}
