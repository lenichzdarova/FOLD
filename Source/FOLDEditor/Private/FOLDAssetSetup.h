#pragma once

#include "FOLDFoundation.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtrTemplates.h"

namespace FOLDFoundation
{
	bool PrepareSandbox(EMode Mode, FString& Error);
	inline constexpr TCHAR SandboxMap[] = TEXT("/Game/Maps/L_FOLDRange");

	// Keep dependencies alive across package saves. Never replace existing or unsaved content.
	class FAssetSetup
	{
	public:
		FAssetSetup(FOLDFoundation::EMode InMode, FString& OutError) : Mode(InMode), Error(OutError) {}

		template<typename T, typename TInitialize>
		T* Resolve(const FString& PackageName, TInitialize Initialize)
		{
			const FString AssetName = FPackageName::GetLongPackageAssetName(PackageName);
			const FString ObjectPath = PackageName + TEXT(".") + AssetName;
			if (FPackageName::DoesPackageExist(PackageName))
			{
				auto* Existing = LoadObject<T>(nullptr, *ObjectPath);
				if (!Existing || Existing->GetPathName() != ObjectPath)
				{
					Error = FString::Printf(TEXT("Expected %s at %s. Check asset type and redirectors."),
						*T::StaticClass()->GetName(), *ObjectPath);
					return nullptr;
				}
				Assets.Emplace(Existing);
				return Existing;
			}
			if (Mode == FOLDFoundation::EMode::ValidateOnly || FindPackage(nullptr, *PackageName))
			{
				Error = FString::Printf(TEXT("Missing or unsaved package %s"), *PackageName);
				return nullptr;
			}

			const FString Filename = FPackageName::LongPackageNameToFilename(PackageName,
				FPackageName::GetAssetPackageExtension());
			if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true)
				|| IFileManager::Get().FileExists(*Filename))
			{
				Error = FString::Printf(TEXT("Cannot safely create %s"), *Filename);
				return nullptr;
			}
			UPackage* Package = CreatePackage(*PackageName);
			Package->FullyLoad();
			T* Asset = NewObject<T>(Package, FName(*AssetName), RF_Public | RF_Standalone | RF_Transactional);
			Assets.Emplace(Asset);
			if (!Initialize(*Asset))
			{
				if (Error.IsEmpty()) Error = FString::Printf(TEXT("Cannot initialize %s"), *ObjectPath);
				Asset->ClearFlags(RF_Public | RF_Standalone);
				Asset->MarkAsGarbage();
				return nullptr;
			}
			FSavePackageArgs Args;
			Args.TopLevelFlags = RF_Public | RF_Standalone;
			if (!UPackage::SavePackage(Package, Asset, *Filename, Args))
			{
				Asset->ClearFlags(RF_Public | RF_Standalone);
				Asset->MarkAsGarbage();
				Error = FString::Printf(TEXT("Failed to save %s"), *Filename);
				return nullptr;
			}
			FAssetRegistryModule::AssetCreated(Asset);
			return Asset;
		}

	private:
		FOLDFoundation::EMode Mode;
		FString& Error;
		TArray<TStrongObjectPtr<UObject>> Assets;
	};

}
