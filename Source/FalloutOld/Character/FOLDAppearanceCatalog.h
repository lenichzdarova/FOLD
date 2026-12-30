#pragma once

#include "CoreMinimal.h"
#include "Character/FOLDCharacterIdentity.h"
#include "Engine/DataAsset.h"
#include "FOLDAppearanceCatalog.generated.h"

class UFOLDCharacterDefinition;
class UFOLDInventory;
class UStaticMeshComponent;
class UAnimInstance;
class UMaterialInterface;

UENUM(BlueprintType)
enum class EFOLDPart : uint8 { Body, Head, Hair, HairColor, Beard, Skin, Portrait };

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDPartOption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Option")
	EFOLDPart Part = EFOLDPart::Body;

	UPROPERTY(EditAnywhere, Category="Option")
	FName Key;

	UPROPERTY(EditAnywhere, Category="Option")
	FText Label;

	UPROPERTY(EditAnywhere, Category="Option")
	TArray<FName> Bodies;

	UPROPERTY(EditAnywhere, Category="Model")
	TSoftObjectPtr<USkeletalMesh> BodyMesh;

	UPROPERTY(EditAnywhere, Category="Model")
	TSubclassOf<UAnimInstance> Animation;

	UPROPERTY(EditAnywhere, Category="Model")
	TSoftObjectPtr<UStaticMesh> Geometry;

	UPROPERTY(EditAnywhere, Category="Model")
	FName Socket = TEXT("head");

	UPROPERTY(EditAnywhere, Category="Model")
	FTransform Offset;

	UPROPERTY(EditAnywhere, Category="Model")
	FLinearColor Tint = FLinearColor::White;
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDAppearanceCatalog : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Appearance")
	TArray<FFOLDPartOption> Options;

	UPROPERTY(EditDefaultsOnly, Category="Appearance")
	FFOLDCharacterAppearance Initial;

	UPROPERTY(EditDefaultsOnly, Category="Appearance")
	TObjectPtr<UMaterialInterface> TintMaterial;

	static FName& Field(FFOLDCharacterAppearance& Look, EFOLDPart Part);
	TArray<const FFOLDPartOption*> Choices(EFOLDPart Part, FName Body) const;
	const FFOLDPartOption* Find(EFOLDPart Part, FName Key, FName Body) const;
	bool Normalize(FFOLDCharacterAppearance& Look) const;

	// Same geometry and material path for the menu and the live actor. No campaign write.
	static void Assemble(USkeletalMeshComponent& Mesh, const UFOLDCharacterDefinition& Type,
		FFOLDCharacterAppearance Look, const UFOLDInventory* Bag, TArray<TObjectPtr<UStaticMeshComponent>>& Parts);
};
