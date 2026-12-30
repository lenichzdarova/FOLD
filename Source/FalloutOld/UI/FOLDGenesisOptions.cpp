#include "UI/SFOLDGenesis.h"

#include "Character/FOLDCharacterInstance.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "HAL/FileManager.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UI/FOLDSpecialRows.h"

using namespace FOLDRetro;

namespace
{
	bool WriteProfile(const FString& Path, const FString& Data)
	{
		auto& Files = IFileManager::Get();
		const FString Temp = Path + TEXT(".tmp");
		return Files.MakeDirectory(*FPaths::GetPath(Path),true)
			&& FFileHelper::SaveStringToFile(Data,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
			&& Files.Move(*Path,*Temp,true);
	}

	FString Summary(const FFOLDCharacterDraft& Draft, const UFOLDCharacterDefinition& Type, const FFOLDProgression& Sheet)
	{
		const auto& Who = Draft.Personal.Identity;
		const auto& Look = Draft.Personal.Appearance;
		FString Text = FString::Printf(TEXT("FOLD · %s · %d · %s\n\nSPECIAL\n"),*Who.Name,Who.Age,
			*Type.Creation->Genders.FindRef(Who.Gender).ToString());
		const auto Stats = UFOLDCharacterInstance::Calculate(Sheet,Type.PerkCatalog,Draft.Personal.Traits);
		for (const auto& Row : Attributes)
			Text += FString::Printf(TEXT("%s   %d → %d\n"),Row.Title,Draft.Attributes.*Row.Value,Stats.Attributes.*Row.Value);
		Text += FString::Printf(TEXT("\nЗдоровье %d · ОД %d · Инициатива %d\n\nНавыки (* ключевые)\n"),
			Stats.StartingHealth,Stats.ActionPoints,Stats.Sequence);
		for (const auto& Row : GetDefault<UFOLDProgressionSettings>()->Skills)
			Text += FString::Printf(TEXT("%s%s   %d%%\n"),Draft.TaggedSkills.HasTagExact(Row.Skill) ? TEXT("* ") : TEXT(""),
				*Label(Row.Skill.GetTagName()),Stats.Skills.FindRef(Row.Skill));
		Text += TEXT("\nОсобенности\n");
		for (auto ChoiceTag : Draft.Personal.Traits)
			if (const auto* Card = Type.Creation->Card(ChoiceTag)) Text += Card->Title.ToString() + TEXT("\n");
		Text += TEXT("\nОблик\n");
		for (auto Key : {Look.Body,Look.Head,Look.Hair,Look.HairColor,Look.Beard,Look.Skin,Look.Portrait})
			Text += Key.ToString()+TEXT("\n");
		return Text;
	}
}

void SFOLDGenesis::Option(int32 Command)
{
	const FString Base = FPaths::ProjectSavedDir()/TEXT("Profiles/Hero");
	const FString File = Base + TEXT(".json");
	auto Candidate = Draft;
	FFOLDProgression Sheet;
	FString Json;
	if (Command == 3) return Open(EView::Reset);
	if (Command == 1)
	{
		const int64 Length = IFileManager::Get().FileSize(*File);
		TSharedPtr<FJsonObject> Root;
		if (Length<=0 || Length>65536 || !FFileHelper::LoadFileToString(Json,*File)
			|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Root) || !Root
			|| !Root->HasTypedField<EJson::Object>(TEXT("personal"))
			|| !Root->HasTypedField<EJson::Object>(TEXT("attributes"))
			|| !Root->HasTypedField<EJson::Object>(TEXT("taggedSkills"))
			|| !FJsonObjectConverter::JsonObjectToUStruct(Root.ToSharedRef(),&Candidate,0,0,true))
		{
			Error = TEXT("Профиль отсутствует или повреждён");
			return Draw(101);
		}
	}
	Error = Type->CheckDraft(Candidate,Sheet,false);
	if (!Error.IsEmpty()) return Draw(100+Command);
	if (Command == 1)
	{
		Draft = MoveTemp(Candidate);
		Back();
		return;
	}
	const bool bSaved = Command == 0 ? FJsonObjectConverter::UStructToJsonObjectString(Draft,Json) && WriteProfile(File,Json)
		: WriteProfile(Base+TEXT(".txt"),Summary(Draft,*Type.Get(),Sheet));
	Error = bSaved ? Command==0 ? TEXT("Профиль сохранён") : TEXT("Saved/Profiles/Hero.txt") : TEXT("Ошибка записи профиля");
	Draw(100+Command);
}

void SFOLDGenesis::Options(FPanel& C)
{
	C.Box(TEXT("Hull"),201,94,238,292,11,11);
	C.Text(217,107,206,32,TEXT("ПРОФИЛЬ ГЕРОЯ"),13,Gold,true,HAlign_Center);
	if (View == EView::Reset)
	{
		C.Text(224,167,192,25,TEXT("Сбросить текущий выбор?"),11,Ivory,true,HAlign_Center);
		C.Text(224,195,192,22,TEXT("Профиль на диске сохранится"),9,Green,false,HAlign_Center);
		C.Key(227,234,186,35,TEXT("СБРОСИТЬ"),[this]
		{
			Draft = Type->NewDraft();
			Highlight = 0;
			Open(EView::Sheet);
		});
		Track(C.RedKey(281,341,112,TEXT("ОТМЕНА"),[this]{ Back(); }),100);
		return;
	}
	const TCHAR* Commands[] = { TEXT("СОХРАНИТЬ ПРОФИЛЬ"),TEXT("ЗАГРУЗИТЬ ПРОФИЛЬ"),
		TEXT("ВЫГРУЗИТЬ В ТЕКСТ"),TEXT("СБРОСИТЬ ВЫБОР") };
	for (int32 I=0; I<UE_ARRAY_COUNT(Commands); ++I)
	{
		const int32 Y=144+I*44;
		C.Box(TEXT("Keycap"),227,Y,186,35,5,4);
		Track(C.Button(227,Y,186,35,Commands[I],[this,I]{ Option(I); }),100+I);
	}
	C.Text(221,314,198,23,Error,9,Ivory,false,HAlign_Center);
	C.RedKey(281,339,110,TEXT("НАЗАД"),[this]{ Back(); });
}
