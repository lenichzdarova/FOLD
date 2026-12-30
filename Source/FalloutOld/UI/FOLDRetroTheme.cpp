#include "UI/FOLDRetroTheme.h"

#include "Character/FOLDCharacterInstance.h"
#include "Engine/Texture2D.h"

UFOLDRetroTheme* UFOLDRetroTheme::Get()
{
	// Held by the game UI subsystem. The dialogue editor can also use it outside PIE.
	static TWeakObjectPtr<UFOLDRetroTheme> Cached;
	if (!Cached.IsValid())
		Cached = LoadObject<UFOLDRetroTheme>(nullptr, TEXT("/Game/UI/Retro/DA_Retro.DA_Retro"));
	return Cached.Get();
}

UTexture2D* UFOLDRetroTheme::Texture(FName Key) const
{
	return Textures.FindRef(Key);
}

FName UFOLDRetroTheme::Portrait(const UFOLDCharacterInstance* Instance, bool bParty) const
{
	const auto* Asset = Instance ? Instance->GetDefinition() : nullptr;
	const auto Key = Instance ? Instance->Appearance().Portrait : NAME_None;
	if (!Key.IsNone()) return Texture(Key) ? Key : FName(TEXT("PartyHUD.Unknown"));
	if (!bParty) return Art(Asset);
	const auto* Face = Asset ? PartyPortraits.Find(FSoftObjectPath(Asset)) : nullptr;
	return Face && Texture(*Face) ? *Face : FName(TEXT("PartyHUD.Unknown"));
}

FName UFOLDRetroTheme::Art(const UObject* Definition, FName Fallback) const
{
	const auto* Key = Definition ? Artwork.Find(FSoftObjectPath(Definition)) : nullptr;
	return Key && Texture(*Key) ? *Key : Fallback;
}

bool UFOLDRetroTheme::IsComplete(FString& Error) const
{
	if (Views.Num() != 37 || Textures.IsEmpty() || Zones.IsEmpty() || ExportScale != 1.f)
	{
		Error = TEXT("Missing or obsolete FullHD theme. Run FOLDRetroImport -UpdateLayout");
		return false;
	}
	if (PartySizes.Num() != 45)
	{
		Error = TEXT("Missing PartyHUD manifest. Run FOLDRetroImport -UpdateParty");
		return false;
	}
	for (const auto& Pair : PartySizes)
	{
		auto* ArtTexture = Texture(Pair.Key);
		if (!ArtTexture || !Pair.Key.ToString().StartsWith(TEXT("PartyHUD.")) || Pair.Value.X <= 0 || Pair.Value.Y <= 0)
		{
			Error = TEXT("Invalid PartyHUD image ") + Pair.Key.ToString();
			return false;
		}
	}
	for (const auto& Pair : Bodies)
	{
		if (!Texture(Pair.Key) || !Texture(Pair.Value))
		{
			Error = TEXT("Missing character artwork: ") + Pair.Key.ToString();
			return false;
		}
	}
	for (const auto& Pair : Zones)
	{
		if (Pair.Value.HitSize.X<=0 || Pair.Value.HitSize.Y<=0 || Pair.Value.Label.IsEmpty())
		{
			Error = TEXT("Invalid hit area: ") + Pair.Key.ToString();
			return false;
		}
	}
	for (const auto& Pair : Textures)
	{
		auto* Image = Pair.Value.Get();
		if (!Image || !Image->SRGB || Image->LODGroup != TEXTUREGROUP_UI
			|| Image->CompressionSettings != TC_EditorIcon)
		{
			Error = TEXT("Invalid UI texture: ") + Pair.Key.ToString();
			return false;
		}
	}
	for (const auto& Pair : Views)
		for (const auto& Layer : Pair.Value.Decor)
			if (!Layer.Image.IsNone() && !Texture(Layer.Image))
			{
				Error = TEXT("Missing layer in ") + Pair.Key.ToString() + TEXT(": ") + Layer.Image.ToString();
				return false;
			}
	for (const auto& Pair : Artwork)
		if (!Texture(Pair.Value))
		{
			Error = TEXT("Missing artwork: ") + Pair.Value.ToString();
			return false;
		}
	return true;
}
