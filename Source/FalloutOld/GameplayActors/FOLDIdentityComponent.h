#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "FOLDIdentityComponent.generated.h"

UCLASS(BlueprintType, ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class FALLOUTOLD_API UFOLDIdentityComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UFOLDIdentityComponent();

	const FGuid& GetID() const {return Guid;}
	void SetID(const FGuid& NewID) {Guid = NewID;}
	const FGameplayTag& GetTag() const {return Tag;}
	void SetTag(const FGameplayTag& NewTag) {Tag = NewTag;}
	virtual void OnRegister() override;
	void RegisterActor();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	//Используется для идентификации и при хранениии даных актора
	UPROPERTY(EditAnywhere, SaveGame, NonPIEDuplicateTransient)
	FGuid Guid;
	//именование значимых геймплейных акторов.  Является ключом для получения ссылки на такого актора.
	UPROPERTY(EditAnywhere, SaveGame, meta=(Categories = "Actors"))
	FGameplayTag Tag;
};
