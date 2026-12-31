#pragma once

#include "CoreMinimal.h"
#include "FOLDActionResult.generated.h"

UENUM(BlueprintType)
enum class EFOLDActionResult : uint8
{
	Success, Cancelled, NotReady, InvalidTarget, OutOfRange, NotEnoughActionPoints,
	RequirementsNotMet, PathNotFound, Failed, AttemptFailed
};
