#pragma once

#include "CoreMinimal.h"
#include "Character/FOLDCharacterIdentity.h"

class UFOLDCharacterDefinition;
class USceneCaptureComponent2D;
class UStaticMeshComponent;
class SWidget;

// A transient model, never registered as a gameplay character.
class FFOLDCharacterPreview
{
public:
	~FFOLDCharacterPreview();
	TSharedRef<SWidget> Show(UWorld& World, const UFOLDCharacterDefinition& Type, const FFOLDCharacterAppearance& Look);
	void Turn(float Degrees);
	void Clear();

private:
	TWeakObjectPtr<AActor> Stage;
	TWeakObjectPtr<USkeletalMeshComponent> Mesh;
	TWeakObjectPtr<USceneCaptureComponent2D> Camera;
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	float Yaw = 155.f;
};
