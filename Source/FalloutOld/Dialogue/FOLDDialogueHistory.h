#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FOLDDialogueHistory.generated.h"

// Keep choices separate even when two dialogue assets were duplicated in the editor.
USTRUCT()
struct FALLOUTOLD_API FFOLDReplyHistory
{
	GENERATED_BODY()

	UPROPERTY()
	TSet<FGuid> Chosen;
};

USTRUCT()
struct FALLOUTOLD_API FFOLDDialogueHistory
{
	GENERATED_BODY()

	UPROPERTY()
	TMap<FPrimaryAssetId, FFOLDReplyHistory> Conversations;
};
