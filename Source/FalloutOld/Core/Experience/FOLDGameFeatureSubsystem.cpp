#include "Core/Experience/FOLDGameFeatureSubsystem.h"

#include "GameFeaturesSubsystem.h"
#include "GameFeaturePluginOperationResult.h"

void UFOLDGameFeatureSubsystem::Acquire(const FString& URL, FOnActivated Completion)
{
	auto& Features = UGameFeaturesSubsystem::Get();
	auto& Entry = Activations.FindOrAdd(URL);
	if (Entry.Users == 0 && !Entry.bPending)
	{
		Entry.bBorrowed = Features.IsGameFeaturePluginActive(URL, true);
	}
	++Entry.Users;
	if (!Entry.bPending && Features.IsGameFeaturePluginActive(URL, false))
	{
		Completion.ExecuteIfBound(true);
		return;
	}

	Entry.Waiting.Add(MoveTemp(Completion));
	if (Entry.bPending) return;
	Entry.bPending = true;
	// Completion may run synchronously and remove this entry.
	Features.LoadAndActivateGameFeaturePlugin(URL,
		FGameFeaturePluginLoadComplete::CreateUObject(this, &ThisClass::OnActivated, URL));
}

void UFOLDGameFeatureSubsystem::OnActivated(const UE::GameFeatures::FResult& Result, FString URL)
{
	auto* Entry = Activations.Find(URL);
	if (!Entry) return;
	Entry->bPending = false;
	auto Waiting = MoveTemp(Entry->Waiting);
	const bool bActive = Result.HasValue() && UGameFeaturesSubsystem::Get().IsGameFeaturePluginActive(URL, false);
	ReleaseIfUnused(URL);
	for (auto& Callback : Waiting) Callback.ExecuteIfBound(bActive);
}

void UFOLDGameFeatureSubsystem::Release(const FString& URL)
{
	auto* Entry = Activations.Find(URL);
	if (!ensure(Entry && Entry->Users > 0)) return;
	--Entry->Users;
	ReleaseIfUnused(URL);
}

void UFOLDGameFeatureSubsystem::ReleaseIfUnused(const FString& URL)
{
	const auto* Entry = Activations.Find(URL);
	if (!Entry || Entry->Users || Entry->bPending) return;
	const bool bOwned = !Entry->bBorrowed;
	Activations.Remove(URL);

	auto& Features = UGameFeaturesSubsystem::Get();
	if (bOwned && Features.IsGameFeaturePluginActive(URL, false))
	{
		Features.DeactivateGameFeaturePlugin(URL);
	}
}
