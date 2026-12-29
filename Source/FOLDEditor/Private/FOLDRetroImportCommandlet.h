#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "FOLDRetroImportCommandlet.generated.h"

UCLASS()
class UFOLDRetroImportCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
