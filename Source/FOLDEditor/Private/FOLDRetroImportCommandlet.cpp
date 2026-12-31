#include "FOLDRetroImportCommandlet.h"

#include "FOLDAssetSetup.h"
#include "UI/FOLDRetroTheme.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	using FDocument = TSharedPtr<FJsonObject>;
	using FValues = TArray<TSharedPtr<FJsonValue>>;

	FDocument ReadDocument(const FString& Path)
	{
		FString Text;
		FDocument Data;
		if (FFileHelper::LoadFileToString(Text, *Path))
			FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data);
		return Data;
	}

	bool ContainsKey(const FValues& Keys, const FString& Key)
	{
		return Keys.ContainsByPredicate([&](const auto& Value) { return Value->AsString() == Key; });
	}

	void ReadViews(UFOLDRetroTheme& Theme, const FJsonObject& Layout, const FJsonObject& Rules)
	{
		const auto& Slice = Layout.GetArrayField(TEXT("boxSourceMarginXY"));
		Theme.Slice = FVector2D(Slice[0]->AsNumber(), Slice[1]->AsNumber());
		Theme.ExportScale = Layout.GetNumberField(TEXT("scale"));
		const auto& Common = Rules.GetArrayField(TEXT("common"));
		for (const auto& Pair : Layout.GetObjectField(TEXT("views"))->Values)
		{
			const auto& Spec = Pair.Value->AsObject();
			auto& View = Theme.Views.Add(FName(*Pair.Key));
			const auto& Panel = Spec->GetArrayField(TEXT("panel"));
			const double X = Panel[0]->AsNumber();
			const double Y = Panel[1]->AsNumber();
			// The drawing primitives take half-resolution local coordinates.
			View.Size = FVector2D(Panel[2]->AsNumber(), Panel[3]->AsNumber()) * .5;
			View.bOverHUD = Spec->GetBoolField(TEXT("overHud"));
			auto LocalRect = [X,Y](const FValues& A, int32 First)
			{
				return FVector4((A[First]->AsNumber()-X)*.5, (A[First+1]->AsNumber()-Y)*.5,
					A[First+2]->AsNumber()*.5, A[First+3]->AsNumber()*.5);
			};
			const FValues* Extra = nullptr;
			Rules.GetObjectField(TEXT("views"))->TryGetArrayField(Pair.Key, Extra);
			for (const auto& Entry : Spec->GetArrayField(TEXT("layers")))
			{
				const auto& A = Entry->AsArray();
				const auto Kind = A[0]->AsString();
				if (Kind == TEXT("fill") && (Pair.Key == TEXT("Menu") || Pair.Key == TEXT("Select") || Pair.Key == TEXT("World")))
				{
					auto& Layer = View.Decor.AddDefaulted_GetRef();
					Layer.Rect = LocalRect(A,1);
					Layer.Tint = FColor::FromHex(A[5]->AsString());
					continue;
				}
				if (Kind != TEXT("image") && Kind != TEXT("box")) continue;
				const FString Key = A[1]->AsString();
				if (!ContainsKey(Common, Key) && (!Extra || !ContainsKey(*Extra, Key))) continue;
				auto& Layer = View.Decor.AddDefaulted_GetRef();
				Layer.Image = FName(*Key);
				Layer.Rect = LocalRect(A,2);
				if (Kind == TEXT("box")) Layer.Edge = FVector2D(A[6]->AsNumber(), A[7]->AsNumber()) * .5;
			}
		}
	}

	void ReadPartyPortraits(UFOLDRetroTheme& Theme, const FJsonObject& Rules)
	{
		for (const auto& Pair : Rules.GetObjectField(TEXT("partyPortraits"))->Values)
			Theme.PartyPortraits.Add(FSoftObjectPath(Pair.Key), FName(*Pair.Value->AsString()));
	}

	void ReadBindings(UFOLDRetroTheme& Theme, const FJsonObject& Rules)
	{
		for (const auto& Pair : Rules.GetObjectField(TEXT("artwork"))->Values)
			Theme.Artwork.Add(FSoftObjectPath(Pair.Key), FName(*Pair.Value->AsString()));
		for (const auto& Pair : Rules.GetObjectField(TEXT("bodies"))->Values)
			Theme.Bodies.Add(FName(*Pair.Key), FName(*Pair.Value->AsString()));
		for (const auto& Pair : Rules.GetObjectField(TEXT("labels"))->Values)
			Theme.Labels.Add(FName(*Pair.Key), Pair.Value->AsString());
		for (const auto& Pair : Rules.GetObjectField(TEXT("zones"))->Values)
		{
			const auto& A = Pair.Value->AsArray();
			auto& Zone = Theme.Zones.Add(FName(*Pair.Key));
			Zone.Label = A[0]->AsString();
			Zone.Point = FVector2D(A[1]->AsNumber(), A[2]->AsNumber());
			Zone.HitSize = FVector2D(A[3]->AsNumber(), A[4]->AsNumber());
			Zone.Caption = FVector2D(A[5]->AsNumber(), A[6]->AsNumber());
		}
	}
}

int32 UFOLDRetroImportCommandlet::Main(const FString& Params)
{
	const FString Root = FPaths::ProjectDir() / TEXT("ArtSource/UI/FieldConsole/Retro");
	const auto Layout = ReadDocument(Root / TEXT("FullHD/Layout.json"));
	const auto Bindings = ReadDocument(Root / TEXT("Bindings.json"));
	if (!Layout || !Bindings || Layout->GetNumberField(TEXT("scale")) != 1.0)
	{
		UE_LOG(LogTemp, Error, TEXT("Cannot read Retro manifests in %s"), *Root);
		return 1;
	}

	FString Error;
	FOLDFoundation::FAssetSetup Setup(FOLDFoundation::EMode::CreateMissing, Error);
	TMap<FName, TObjectPtr<UTexture2D>> Textures;
	auto ImportTexture = [&](const FString& Path, const FString& File, int32 Width, int32 Height)
	{
		auto* Result = Setup.Resolve<UTexture2D>(Path, [&](UTexture2D& Asset)
		{
			FImage Image;
			if (!FImageUtils::LoadImage(*(Root / File), Image) || Image.SizeX != Width || Image.SizeY != Height) return false;
			Asset.Source.Init(Image);
			Asset.CompressionSettings = TC_EditorIcon;
			Asset.LODGroup = TEXTUREGROUP_UI;
			Asset.MipGenSettings = TMGS_NoMipmaps;
			Asset.SRGB = true;
			Asset.NeverStream = true;
			Asset.PostEditChange();
			return true;
		});
		return Result && Result->Source.GetSizeX() == Width && Result->Source.GetSizeY() == Height ? Result : nullptr;
	};
	const auto Party = ReadDocument(Root / TEXT("PartyHUD/Layout.json"));
	if (!Party || Party->GetObjectField(TEXT("assets"))->Values.Num() != 45) return 1;
	TMap<FName, FVector2D> PartySizes;
	for (const auto& Pair : Party->GetObjectField(TEXT("assets"))->Values)
	{
		const auto& Spec = Pair.Value->AsObject();
		const FString File = Spec->GetStringField(TEXT("file"));
		const auto& Size = Spec->GetArrayField(TEXT("size"));
		const auto& Pixels = Spec->GetArrayField(TEXT("pixels"));
		if (Size.Num() != 2 || Pixels.Num() != 2 || (File != TEXT("Parts/") + FString(*Pair.Key) + TEXT(".png")
			&& File != TEXT("Portraits/") + FString(*Pair.Key) + TEXT(".png"))) return 1;
		FVector2D Display(Size[0]->AsNumber(), Size[1]->AsNumber());
		if (Display.X <= 0 || Display.Y <= 0 || Display.X * 2 != Pixels[0]->AsNumber()
			|| Display.Y * 2 != Pixels[1]->AsNumber()) return 1;
		const FName Key(*(TEXT("PartyHUD.") + FString(*Pair.Key)));
		auto* Texture = ImportTexture(TEXT("/Game/UI/Retro/PartyHUD/T_PartyHUD_") + FString(*Pair.Key),
			TEXT("PartyHUD/") + File, Pixels[0]->AsNumber(), Pixels[1]->AsNumber());
		if (!Texture)
		{
			UE_LOG(LogTemp, Error, TEXT("Cannot import %s: %s"), *File, *Error);
			return 1;
		}
		Textures.Add(Key, Texture);
		PartySizes.Add(Key, Display);
	}
	for (const auto& Pair : Layout->GetObjectField(TEXT("textures"))->Values)
	{
		const auto& Spec = Pair.Value->AsObject();
		const FString File = Spec->GetStringField(TEXT("file"));
		if (!File.EndsWith(TEXT(".png")) || (File != TEXT("Parts/") + FString(*Pair.Key) + TEXT(".png")
			&& File != TEXT("../PNG/") + FString(*Pair.Key) + TEXT(".png"))) return 1;
		auto* Texture = ImportTexture(TEXT("/Game/UI/Retro/Textures/T_") + FString(*Pair.Key), File,
			Spec->GetNumberField(TEXT("width")), Spec->GetNumberField(TEXT("height")));
		if (!Texture)
		{
			UE_LOG(LogTemp, Error, TEXT("%s: %s"), *File, *Error);
			return 1;
		}
		Textures.Add(FName(*Pair.Key), Texture);
	}
	const bool bActions = FParse::Param(*Params, TEXT("UpdateActions"));
	const bool bGenesis = FParse::Param(*Params, TEXT("UpdateGenesis"));
	auto ReadMasks = [&](FString Set, FString Folder)
	{
		const auto Manifest = ReadDocument(Root / Set / TEXT("Layout.json"));
		if (!Manifest) return false;
		for (const auto& Pair : Manifest->GetObjectField(TEXT("textures"))->Values)
		{
			const auto& Spec = Pair.Value->AsObject();
			const FString File = Spec->GetStringField(TEXT("file"));
			if (!File.StartsWith(Folder)) continue;
			if (File != Folder + FString(*Pair.Key) + TEXT(".png") || File.Contains(TEXT(".."))) return false;
			const FString Name = TEXT("/Game/UI/Retro/") + Set + TEXT("/T_") + Set + TEXT("_") + FString(*Pair.Key);
			auto* Texture = ImportTexture(Name, Set / File, Spec->GetNumberField(TEXT("width")), Spec->GetNumberField(TEXT("height")));
			if (!Texture) return false;
			Textures.Add(FName(*(Set + TEXT(".") + FString(*Pair.Key))), Texture);
		}
		return true;
	};
	if (!ReadMasks(TEXT("Genesis"), TEXT("Cards/")) || !ReadMasks(TEXT("Actions"), TEXT("Icons/"))) return 1;
	const FString PackageName = TEXT("/Game/UI/Retro/DA_Retro");
	const bool bUpdate = FParse::Param(*Params, TEXT("UpdateLayout")) && FPackageName::DoesPackageExist(PackageName);
	auto* Theme = Setup.Resolve<UFOLDRetroTheme>(PackageName, [&](UFOLDRetroTheme& Asset)
	{
		Asset.Textures = Textures;
		Asset.PartySizes = PartySizes;
		ReadViews(Asset, *Layout, *Bindings);
		ReadBindings(Asset, *Bindings);
		ReadPartyPortraits(Asset, *Bindings);
		return Asset.IsComplete(Error);
	});
	if (!Theme)
	{
		UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
		return 1;
	}
	const bool bUpdateParty = FParse::Param(*Params, TEXT("UpdateParty"));
	if (bUpdateParty)
	{
		for (const auto& Pair : PartySizes)
			Theme->Textures.Add(Pair.Key, Textures.FindChecked(Pair.Key));
		Theme->PartySizes = PartySizes;
		ReadPartyPortraits(*Theme, *Bindings);
	}
	if (bUpdate)
	{
		// Explicit layout migration only. Keep authored labels, icons and zone bindings.
		Theme->Views.Reset();
		ReadViews(*Theme, *Layout, *Bindings);
	}
	if (bGenesis)
		for (const auto& Pair : Textures)
			if (Pair.Key.ToString().StartsWith(TEXT("Genesis."))) Theme->Textures.Add(Pair.Key, Pair.Value);
	if (bActions)
		for (const auto& Pair : Textures)
			if (Pair.Key.ToString().StartsWith(TEXT("Actions."))) Theme->Textures.Add(Pair.Key, Pair.Value);
	if (bUpdate || bUpdateParty || bGenesis || bActions)
	{
		if (!Theme->IsComplete(Error))
		{
			UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
			return 1;
		}
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
		if (!UPackage::SavePackage(Theme->GetPackage(), Theme, *Filename, Args)) return 1;
	}
	if (!Theme->IsComplete(Error))
	{
		UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
		return 1;
	}
	UE_LOG(LogTemp, Display, TEXT("Retro: %d textures, %d views"), Theme->Textures.Num(), Theme->Views.Num());
	return 0;
}
