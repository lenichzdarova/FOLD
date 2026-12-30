#include "FOLDNightShift.h"

#include "Core/FOLDGameData.h"
#include "Dialogue/FOLDDialogueDefinition.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "HAL/FileManager.h"
#include "Items/FOLDItem.h"
#include "Misc/Paths.h"
#include "Story/FOLDStoryDefinition.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtrTemplates.h"

namespace FOLDNightShift
{
	// One-way authoring from M0. Never save to Content, even on a partial run.
	bool StagePackages()
	{
		TArray<TStrongObjectPtr<UObject>> Assets;
		auto Load = [&Assets]<typename T>(const TCHAR* Path, T*& Out)
		{
			Out = LoadObject<T>(nullptr, Path);
			if (!Out) return false;
			Out->GetPackage()->FullyLoad();
			Assets.Emplace(Out);
			return true;
		};
		UFOLDGameData* Data = nullptr;
		UFOLDStoryDefinition* Quest = nullptr;
		UFOLDDialogueDefinition* Talk = nullptr;
		UFOLDCharacterDefinition* Medic = nullptr;
		UFOLDCharacterDefinition* Guard = nullptr;
		UFOLDCharacterDefinition* Trader = nullptr;
		UFOLDItemDefinition* Key = nullptr;
		auto* Pack = LoadObject<UFOLDItemDefinition>(nullptr, TEXT("/Game/Items/DA_Serum.DA_Serum"));
		auto* Aid = LoadObject<UFOLDItemDefinition>(nullptr, TEXT("/Game/Items/DA_FirstAid.DA_FirstAid"));
		auto* Hero = LoadObject<UFOLDCharacterDefinition>(nullptr, TEXT("/Game/Characters/Definitions/DA_SettlerHero.DA_SettlerHero"));
		if (!Pack || !Aid || !Hero
			|| !Load(TEXT("/Game/Data/Q_Serum.Q_Serum"), Quest)
			|| !Load(TEXT("/Game/Dialogues/DLG_Serum.DLG_Serum"), Talk)
			|| !Load(TEXT("/Game/Core/DA_FOLDGameData.DA_FOLDGameData"), Data)
			|| !Load(TEXT("/Game/Items/DA_GateKey.DA_GateKey"), Key)
			|| !Load(TEXT("/Game/Characters/Definitions/DA_Doctor.DA_Doctor"), Medic)
			|| !Load(TEXT("/Game/Characters/Definitions/DA_Warden.DA_Warden"), Guard)
			|| !Load(TEXT("/Game/Characters/Definitions/DA_Merchant.DA_Merchant"), Trader)) return false;

		if (Talk->EditorGraph || Talk->Nodes.Num() != 3 || Quest->Nodes.Num() != 1
			|| Quest->Entry != TEXT("FindSerum") || Data->NewGameHero)
		{
			UE_LOG(LogTemp, Error, TEXT("StageNightShift requires the original M0 content. Edit existing M1 assets in the graph editor."));
			return false;
		}
		auto* Package = CreatePackage(TEXT("/Game/Dialogues/DLG_Warden"));
		auto* Watch = NewObject<UFOLDDialogueDefinition>(Package, TEXT("DLG_Warden"), RF_Public | RF_Standalone | RF_Transactional);
		Assets.Emplace(Watch);
		Data->NewGameHero = Hero;
		ConfigureKey(*Key);
		ConfigureQuest(*Quest);
		Doctor(*Talk, *Quest, *Pack);
		Warden(*Watch, *Quest, *Pack, *Aid);
		if (!ConfigureResident(*Medic, EResident::Doctor, Talk)
			|| !ConfigureResident(*Guard, EResident::Warden, Watch)
			|| !ConfigureResident(*Trader, EResident::Merchant, nullptr)) return false;

		for (const auto& Asset : Assets)
		{
			const FString Relative = Asset->GetPackage()->GetName().RightChop(6) + TEXT(".uasset");
			const FString Filename = FPaths::ProjectSavedDir() / TEXT("NightShift/Staged") / Relative;
			FSavePackageArgs Args;
			Args.TopLevelFlags = RF_Public | RF_Standalone;
			if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true)
				|| !UPackage::SavePackage(Asset->GetPackage(), Asset.Get(), *Filename, Args)) return false;
			UE_LOG(LogTemp, Display, TEXT("Staged %s"), *Filename);
		}
		return true;
	}
}
