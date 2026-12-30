#include "FOLDFoundationCommandlet.h"

#include "FOLDFoundation.h"
#include "FOLDNightShift.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogFOLDFoundation, Log, All);

namespace
{
	bool RunFoundation(FOLDFoundation::EMode Mode)
	{
		FString Error;
		if (!FOLDFoundation::Run(Mode, Error))
		{
			UE_LOG(LogFOLDFoundation, Error, TEXT("FOLD startup assets: %s"), *Error);
			return false;
		}
		UE_LOG(LogFOLDFoundation, Display, TEXT("FOLD startup assets verified"));
		return true;
	}

	class FFOLDEditorModule final : public IModuleInterface
	{
	public:
		virtual void StartupModule() override
		{
			if (GIsEditor && !IsRunningCommandlet() && !FApp::IsUnattended() && !IsRunningGame())
			{
				InitHandle = FCoreDelegates::GetOnPostEngineInit().AddLambda([]()
				{
					if (FOLDFoundation::NeedsSetup()) RunFoundation(FOLDFoundation::EMode::CreateMissing);
				});
			}
		}

		virtual void ShutdownModule() override
		{
			FCoreDelegates::GetOnPostEngineInit().Remove(InitHandle);
		}

	private:
		FDelegateHandle InitHandle;
	};
}

IMPLEMENT_MODULE(FFOLDEditorModule, FOLDEditor)

int32 UFOLDFoundationCommandlet::Main(const FString& Params)
{
	const bool bCheck = FParse::Param(*Params, TEXT("ValidateOnly"));
	if (!bCheck && FParse::Param(*Params, TEXT("StageNightShift")))
		return FOLDNightShift::StagePackages() ? 0 : 1;
	return RunFoundation(bCheck ? FOLDFoundation::EMode::ValidateOnly : FOLDFoundation::EMode::CreateMissing) ? 0 : 1;
}
