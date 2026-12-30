#include "Character/FOLDAppearanceCatalog.h"

#include "Actions/FOLDActionPresentation.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Items/FOLDInventory.h"
#include "Items/FOLDItem.h"
#include "Materials/MaterialInstanceDynamic.h"

using EPart = EFOLDPart;

FName& UFOLDAppearanceCatalog::Field(FFOLDCharacterAppearance& Look, EPart Part)
{
	switch (Part)
	{
	case EPart::Body: return Look.Body;
	case EPart::Head: return Look.Head;
	case EPart::Hair: return Look.Hair;
	case EPart::HairColor: return Look.HairColor;
	case EPart::Beard: return Look.Beard;
	case EPart::Skin: return Look.Skin;
	default: return Look.Portrait;
	}
}

TArray<const FFOLDPartOption*> UFOLDAppearanceCatalog::Choices(EPart Part, FName Body) const
{
	TArray<const FFOLDPartOption*> Result;
	for (const auto& Entry : Options)
		if (Entry.Part == Part && !Entry.Key.IsNone() && (Entry.Bodies.IsEmpty() || Entry.Bodies.Contains(Body)))
			Result.Add(&Entry);
	return Result;
}

const FFOLDPartOption* UFOLDAppearanceCatalog::Find(EPart Part, FName Key, FName Body) const
{
	return Options.FindByPredicate([=](const FFOLDPartOption& Entry)
	{
		return Entry.Part == Part && !Key.IsNone() && Entry.Key == Key
			&& (Entry.Bodies.IsEmpty() || Entry.Bodies.Contains(Body));
	});
}

bool UFOLDAppearanceCatalog::Normalize(FFOLDCharacterAppearance& Look) const
{
	bool bUnchanged = true;
	for (int32 Index = 0; Index <= int32(EPart::Portrait); ++Index)
	{
		const auto Part = EPart(Index);
		auto& Value = Field(Look, Part);
		if (Find(Part, Value, Look.Body)) continue;
		bUnchanged = false;
		const auto Available = Choices(Part, Look.Body);
		Value = Available.IsEmpty() ? NAME_None : Available[0]->Key;
	}
	return bUnchanged;
}

void UFOLDAppearanceCatalog::Assemble(USkeletalMeshComponent& Mesh, const UFOLDCharacterDefinition& Type,
	FFOLDCharacterAppearance Look, const UFOLDInventory* Bag, TArray<TObjectPtr<UStaticMeshComponent>>& Parts)
{
	for (const auto& Part : Parts) if (IsValid(Part)) Part->DestroyComponent();
	Parts.Reset();

	const auto* Catalog = Type.Looks.Get();
	auto Option = [&](EPart Part)
	{
		return Catalog ? Catalog->Find(Part, Field(Look, Part), Look.Body) : nullptr;
	};
	const auto* Body = Option(EPart::Body);
	auto* Asset = Body ? Body->BodyMesh.LoadSynchronous() : nullptr;
	auto* Authored = Type.Mesh.LoadSynchronous();
	if (Asset && Authored && Asset->GetSkeleton() != Authored->GetSkeleton()) Asset = nullptr;
	auto* Chosen = Asset ? Asset : Authored;
	if (Chosen && Mesh.GetSkeletalMeshAsset() != Chosen) Mesh.SetSkeletalMeshAsset(Chosen);
	const auto Animation = Asset && Body->Animation ? Body->Animation : Type.Animation;
	if (Bag && Animation && Mesh.GetAnimClass() != Animation.Get()) Mesh.SetAnimInstanceClass(Animation);
	if (!Mesh.GetSkeletalMeshAsset()) return;

	auto Attach = [&](UStaticMesh* Geometry, FName Socket, const FTransform& Offset, const FLinearColor* Color)
	{
		if (!Geometry || !Mesh.DoesSocketExist(Socket) || Offset.ContainsNaN()) return false;
		auto* Part = NewObject<UStaticMeshComponent>(Mesh.GetOwner(), NAME_None, RF_Transient);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetStaticMesh(Geometry);
		Part->SetupAttachment(&Mesh, Socket);
		Part->SetRelativeTransform(Offset);
		Part->RegisterComponent();
		if (Color)
			if (auto* Material = Part->CreateDynamicMaterialInstance(0, Catalog ? Catalog->TintMaterial.Get() : nullptr))
				Material->SetVectorParameterValue(TEXT("Color"), *Color);
		Parts.Add(Part);
		return true;
	};

	bool bHideHair = false;
	bool bHideBeard = false;
	if (Bag)
	{
		const auto& Gear = Bag->Gear();
		for (const auto& Item : Bag->Items())
		{
			const auto Slot = Gear.SlotOf(Item);
			if (!Slot.IsValid() || Slot == Gear.OtherHand()) continue;
			const auto* Visuals = Item->Fragment<UFOLDActionVisuals>();
			if (!Visuals) continue;
			const auto Socket = Slot == Gear.ActiveHand() && !Visuals->OffSocket.IsNone()
				&& Gear.ActiveHand() == FOLDTags::OffHand ? Visuals->OffSocket : Visuals->Socket;
			if (!Attach(Visuals->Mesh, Socket, Visuals->Offset, Visuals->bUseTint ? &Visuals->Tint : nullptr)) continue;
			bHideHair |= Visuals->bHideHair;
			bHideBeard |= Visuals->bHideBeard;
		}
	}
	auto Add = [&](EPart Part, EPart Color)
	{
		const auto* Entry = Option(Part);
		const auto* Tint = Option(Color);
		if (Entry) Attach(Entry->Geometry.LoadSynchronous(), Entry->Socket, Entry->Offset,
			Tint ? &Tint->Tint : &Entry->Tint);
	};
	Add(EPart::Head, EPart::Skin);
	if (!bHideHair) Add(EPart::Hair, EPart::HairColor);
	if (!bHideBeard) Add(EPart::Beard, EPart::HairColor);
}
