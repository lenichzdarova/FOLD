#include "Items/FOLDItem.h"

#include "Components/SceneComponent.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FOLDLog.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "Entities/FOLDEntityExtensionComponent.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "Rules/FOLDRuleScope.h"

bool UFOLDItemDefinition::Allows(EFOLDItemOperation Operation, FFOLDRuleScope& Scope) const
{
	const auto* Rules = Cast<UFOLDItemRulesFragment>(FindFragment(UFOLDItemRulesFragment::StaticClass()));
	const auto* Condition = Rules ? Rules->Conditions.Find(Operation) : nullptr;
	return !Condition || Scope.Meets(*Condition);
}

bool UFOLDItemInstance::SetQuantity(int32 NewQuantity)
{
	const auto* ItemDefinition = Cast<UFOLDItemDefinition>(GetDefinition());
	if (Holder.IsValid() || bTransferring || (Rounds > 0 && NewQuantity != 1) || Quantity == 0 || !ItemDefinition || NewQuantity < 1 || NewQuantity > ItemDefinition->MaxStackSize)
		return false;
	Quantity = NewQuantity;
	return true;
}

AFOLDItemActor::AFOLDItemActor()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	DisplayMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DisplayMesh"));
	DisplayMesh->SetupAttachment(GetRootComponent());
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Parcel(TEXT("/Engine/BasicShapes/Cube.Cube"));
	DropMesh = Parcel.Object;
	DisplayMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	DisplayMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	DisplayMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	DisplayMesh->SetCanEverAffectNavigation(false);
	IDComponent = CreateDefaultSubobject<UFOLDIdentityComponent>(TEXT("IDComponent"));
	EntityExtension = CreateDefaultSubobject<UFOLDEntityExtensionComponent>(TEXT("EntityExtension"));
}

UFOLDEntityInstance* AFOLDItemActor::GetEntityInstance() const
{
	return EntityExtension->GetEntityInstance();
}

UFOLDItemInstance* AFOLDItemActor::GetItem() const
{
	return Cast<UFOLDItemInstance>(GetEntityInstance());
}

bool AFOLDItemActor::AssignItem(UFOLDItemInstance* Candidate)
{
	if (!IsValid(Candidate) || GetItem()) return false;
	const FName Map = UFOLDStatics::GetMapPackage(*GetWorld());
	if (!Candidate->GroundMap.IsNone() && Candidate->GroundMap != Map) return false;
	IDComponent->SetID(Candidate->GetInstanceID());
	if (!EntityExtension->Bind(Candidate)) return false;
	ItemDefinition = Cast<UFOLDItemDefinition>(Candidate->GetDefinition());
	Candidate->GroundMap = Map;
	if (!DisplayMesh->GetStaticMesh() && DropMesh)
	{
		DisplayMesh->SetStaticMesh(DropMesh);
		DisplayMesh->SetRelativeScale3D(FVector(.38,.28,.18));
	}
	return true;
}

void AFOLDItemActor::BeginPlay()
{
	if (!GetItem())
	{
		auto* GI = GetGameInstance();
		auto* Registry = GI ? GI->GetSubsystem<UFOLDEntitySubsystem>() : nullptr;
		auto* Candidate = Registry ? Registry->ResolveItem(IDComponent->GetID(), ItemDefinition, InitialQuantity) : nullptr;
		if (Candidate && !Candidate->bTransferring) AssignItem(Candidate);
	}
	const bool bAssigned = GetItem() && GetItem()->GetInstanceID() == IDComponent->GetID();
	Super::BeginPlay();
	if (!IsValid(this) || IsActorBeingDestroyed()) return;
	if (!bAssigned)
	{
		UE_LOG(LogFOLDEntity, Error, TEXT("Cannot bind item %s to %s"), *IDComponent->GetID().ToString(), *GetName());
		Destroy();
		return;
	}
	OnItemAssigned();
}

void AFOLDItemActor::Destroyed()
{
	// A deferred spawn can be destroyed before components have entered BeginPlay.
	if (auto* Bound = GetItem())
	{
		Bound->GroundMap = NAME_None;
		Bound->DroppedBy.Invalidate();
	}
	EntityExtension->Unbind();
	Super::Destroyed();
}

#if WITH_EDITOR
EDataValidationResult UFOLDItemDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const auto Result = Super::IsDataValid(Context);
	if (Mass < 0 || UnitPrice < 0 || MaxStackSize <= 0)
	{
		Context.AddError(FText::FromString(TEXT("Проверьте массу, цену и ёмкость стопки.")));
		return EDataValidationResult::Invalid;
	}
	return Result;
}
#endif
