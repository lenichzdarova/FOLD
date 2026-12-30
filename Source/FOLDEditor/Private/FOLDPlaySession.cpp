#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "HAL/IConsoleManager.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "PlayInEditorDataTypes.h"
#include "Settings/LevelEditorPlaySettings.h"

namespace
{
	FAutoConsoleCommand StartFOLDPlaySession(TEXT("FOLD.PIE.Start"),
		TEXT("Start the current map in a dedicated PIE window. Optional client width and height."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			if (!GEditor || GEditor->PlayWorld || GEditor->GetPlaySessionRequest().IsSet()) return;
			// A startup command can run before the first editor tick. PIE pauses the
			// editor world's Recast jobs and would duplicate an unfinished mesh.
			UWorld* World = GEditor->GetEditorWorldContext().World();
			if (!World) return;
			if (auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
			{
				if (auto* Data = Navigation->GetDefaultNavDataInstance(FNavigationSystem::DontCreate))
				{
					Data->EnsureBuildCompletion();
				}
			}
			FRequestPlaySessionParams Request;
			auto* Settings = NewObject<ULevelEditorPlaySettings>();
			Settings->NewWindowWidth = Args.Num()==2 ? FMath::Clamp(FCString::Atoi(*Args[0]),800,3840) : 1280;
			Settings->NewWindowHeight = Args.Num()==2 ? FMath::Clamp(FCString::Atoi(*Args[1]),600,2160) : 720;
			Settings->SetPlayNetMode(EPlayNetMode::PIE_Standalone);
			Settings->SetPlayNumberOfClients(1);
			Request.EditorPlaySettings = Settings;
			Request.bAllowOnlineSubsystem = false;
			GEditor->RequestPlaySession(Request);
		}));
}
#endif
