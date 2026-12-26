#pragma once

#include "CoreMinimal.h"

namespace FOLDFoundation
{
	enum class EMode { CreateMissing, ValidateOnly };

	bool NeedsSetup();
	bool Run(EMode Mode, FString& Error);
}
