#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "FOLDFoundationCommandlet.generated.h"

UCLASS()
class UFOLDFoundationCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
