#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FOLDRetroTheme.generated.h"

class UTexture2D;
class UFOLDCharacterInstance;

USTRUCT()
struct FFOLDRetroLayer
{
	GENERATED_BODY()

	UPROPERTY()
	FName Image;

	UPROPERTY()
	FVector4 Rect = FVector4(0,0,0,0);

	UPROPERTY()
	FVector2D Edge = FVector2D::ZeroVector;

	UPROPERTY()
	FColor Tint = FColor::White;
};

USTRUCT()
struct FFOLDRetroView
{
	GENERATED_BODY()

	UPROPERTY()
	FVector2D Size = FVector2D::ZeroVector;

	UPROPERTY()
	TArray<FFOLDRetroLayer> Decor;

	UPROPERTY()
	bool bOverHUD = false;
};

USTRUCT()
struct FFOLDRetroZone
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Target")
	FString Label;

	UPROPERTY(EditAnywhere, Category="Target")
	FVector2D Point = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, Category="Target")
	FVector2D HitSize = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, Category="Target")
	FVector2D Caption = FVector2D::ZeroVector;
};

// Only presentation data. No demonstration stats, inventory, dialogue or slot contents.
UCLASS()
class FALLOUTOLD_API UFOLDRetroTheme : public UDataAsset
{
	GENERATED_BODY()

public:
	static UFOLDRetroTheme* Get();
	UTexture2D* Texture(FName Key) const;
	FName Portrait(const UFOLDCharacterInstance* Instance, bool bParty = false) const;
	FName Art(const UObject* Definition, FName Fallback = TEXT("Unknown")) const;
	bool IsComplete(FString& Error) const;

	UPROPERTY(EditAnywhere, Category="Retro")
	TMap<FName, TObjectPtr<UTexture2D>> Textures;

	UPROPERTY()
	TMap<FName, FVector2D> PartySizes;

	// Portrait art is independent of the icon used in trade and inventory.
	UPROPERTY(EditAnywhere, Category="Retro")
	TMap<FSoftObjectPath, FName> PartyPortraits;

	UPROPERTY(EditAnywhere, Category="Retro")
	TMap<FSoftObjectPath, FName> Artwork;

	UPROPERTY(EditAnywhere, Category="Retro")
	TMap<FName, FName> Bodies;

	UPROPERTY(EditAnywhere, Category="Retro")
	TMap<FName, FFOLDRetroZone> Zones;

	UPROPERTY(EditAnywhere, Category="Retro")
	TMap<FName, FString> Labels;

	UPROPERTY()
	TMap<FName, FFOLDRetroView> Views;

	UPROPERTY()
	FVector2D Slice = FVector2D(0.18, 0.23);

	UPROPERTY()
	float ExportScale = 0.f;
};
