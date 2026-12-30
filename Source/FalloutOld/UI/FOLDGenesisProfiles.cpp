#include "UI/SFOLDGenesis.h"

#include "Character/FOLDAppearanceCatalog.h"
#include "Character/FOLDCharacterInstance.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "UI/FOLDCharacterConsole.h"
#include "UI/FOLDSpecialRows.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Styling/CoreStyle.h"

using namespace FOLDRetro;

void SFOLDGenesis::Profiles(FPanel& C)
{
	const auto& Choices = Type->Creation->Profiles;
	const auto& Profile = Choices[Current];
	C.Text(29,20,390,32,TEXT("ВЫБОР ПЕРСОНАЖА"),16,Gold,true);
	C.Text(519,20,80,32,FString::Printf(TEXT("%02d   /   %02d"),Current+1,Choices.Num()),13,Ivory);
	C.Box(TEXT("Well"),24,62,182,239,3.5f,3.5f);
	auto Face = [&C](FName Key){ return C.Theme && C.Theme->Texture(Key) ? Key : FName(TEXT("PartyHUD.Unknown")); };
	C.Art(Face(Draft.Personal.Appearance.Portrait),35,73,160,160);
	C.Key(36,253,26,25,TEXT("◀"),[this]{ Pick(Current-1); });
	C.Key(167,253,26,25,TEXT("▶"),[this]{ Pick(Current+1); });
	C.Text(62,249,104,32,FText::FromString(Draft.Personal.Identity.Name).ToUpper().ToString(),14,Ivory,true,HAlign_Center);
	C.Box(TEXT("Well"),211,62,182,239,3.5f,3.5f);
	for (int32 I=0; I<UE_ARRAY_COUNT(Attributes); ++I)
	{
		const auto& Row = Attributes[I];
		C.Text(227,74+31*I,120,26,Row.Title,12);
		C.Text(346,74+31*I,29,26,FString::Printf(TEXT("%02d"),Draft.Attributes.*Row.Value),12,Ivory,false,HAlign_Right);
	}
	C.Box(TEXT("CRT"),398,62,218,341,14,14);
	C.Text(420,78,172,26,Profile.Role.ToUpper().ToString(),15,Green,true);
	C.Put(420,116,172,98,Line(Profile.Biography.ToString(),11,Ivory,false,true));
	C.Text(420,215,172,24,TEXT("КЛЮЧЕВЫЕ НАВЫКИ"),10,Gold,true);
	int32 Y = 242;
	for (auto ChoiceTag : Draft.TaggedSkills)
	{
		C.Text(420,Y,172,22,Label(ChoiceTag.GetTagName()),11);
		Y += 21;
	}
	C.Box(TEXT("Well"),24,308,369,95,3.5f,3.5f);
	C.Text(38,317,320,20,TEXT("ДРУГИЕ ПРОФИЛИ"),10,Gold,true);
	for (int32 I=1; I<=FMath::Min(2,Choices.Num()-1); ++I)
	{
		const int32 N = (Current + I) % Choices.Num();
		const auto& Other = Choices[N];
		const int32 X = 38 + (I-1)*170;
		C.Art(Face(Other.Draft.Personal.Appearance.Portrait),X,342,46,46);
		C.Text(X+53,346,110,22,FText::FromString(Other.Draft.Personal.Identity.Name).ToUpper().ToString(),13,Ivory,true);
		C.Text(X+53,367,110,17,Other.Role.ToString(),10);
		C.Button(X,340,166,50,{},[this,N]{ Pick(N); },true,Other.Role.ToString());
	}
	C.Box(TEXT("Keycap"),26,417,142,32,9,7);
	Track(C.Button(26,417,142,32,TEXT("ВЫБРАТЬ"),[this]{ Commit(); },true,{},11),100);
	C.Key(175,417,142,32,TEXT("ИЗМЕНИТЬ"),[this]{ Open(EView::Sheet); },true,{},11);
	C.Key(324,417,142,32,TEXT("СОЗДАТЬ"),[this]{ Draft = Type->NewDraft(); Open(EView::Sheet); },true,{},11);
	C.Key(473,417,142,32,TEXT("НАЗАД"),[this]{ Screen->Back(); },true,{},11);
	if (!Error.IsEmpty()) C.Text(36,449,568,21,Error,10,Red,true,HAlign_Center);
}

void SFOLDGenesis::Accept()
{
	if (NameInput) Working.Identity.Name = NameInput->GetText().ToString().TrimStartAndEnd();
	auto Candidate = Draft;
	Candidate.Personal = Working;
	FFOLDProgression Sheet;
	Error = Type->CheckDraft(Candidate,Sheet,false);
	if (!Error.IsEmpty()) return Draw(100);
	Draft = MoveTemp(Candidate);
	Back();
}

void SFOLDGenesis::Identity(FPanel& C)
{
	const auto* Rules = Type->Creation.Get();
	const bool bAge = View == EView::Age;
	const bool bName = View == EView::Name;
	FPanel Modal(bName ? TEXT("Name") : bAge ? TEXT("Age") : TEXT("Gender"));
	Modal.Text(30,14,206,25,bName ? TEXT("ИМЯ") : bAge ? TEXT("ВОЗРАСТ") : TEXT("ПОЛ"),12,Gold,true);
	if (bName)
	{
		SAssignNew(NameInput,SEditableTextBox)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular",17))
			.ForegroundColor(Green).BackgroundColor(FLinearColor(.025f,.03f,.02f,1))
			.Text(FText::FromString(Working.Identity.Name)).SelectAllTextWhenFocused(true);
		Modal.Put(28,55,204,32,NameInput.ToSharedRef());
		Track(NameInput.ToSharedRef(),100);
	}
	else
	{
		auto Step = [this,Rules,bAge](int32 Delta)
		{
			auto& Who = Working.Identity;
			if (bAge) Who.Age = FMath::Clamp(Who.Age+Delta,Rules->MinimumAge,Rules->MaximumAge);
			else
			{
				TArray<FName> Names;
				Rules->Genders.GetKeys(Names);
				Names.Sort(FNameLexicalLess());
				if (!Names.IsEmpty()) Who.Gender = Names[(Names.IndexOfByKey(Who.Gender)+Delta+Names.Num())%Names.Num()];
			}
			Error.Reset();
			Draw(Delta < 0 ? 100 : 101);
		};
		Modal.Text(65,59,131,25,bAge ? FString::FromInt(Working.Identity.Age) :
			Rules->Genders.FindRef(Working.Identity.Gender).ToString(),13,Green,true,HAlign_Center);
		Track(Modal.Button(25,58,26,26,TEXT("◀"),[Step]{ Step(-1); }),100);
		Track(Modal.Button(209,58,26,26,TEXT("▶"),[Step]{ Step(1); }),101);
	}
	const FString Help = bName ? FString::Printf(TEXT("До %d знаков"),Rules->NameLimit) :
		bAge ? FString::Printf(TEXT("От %d до %d лет"),Rules->MinimumAge,Rules->MaximumAge) : FString();
	Modal.Text(20,93,220,22,Error.IsEmpty()?Help:Error,9,Gold,false,HAlign_Center);
	Modal.RedKey(25,117,112,TEXT("ГОТОВО"),[this]{ Accept(); });
	Modal.RedKey(143,117,107,TEXT("ОТМЕНА"),[this]{ Back(); });
	C.Put((640-Modal.Size.X)/2,(480-Modal.Size.Y)/2,Modal.Size.X,Modal.Size.Y,Modal.Finish());
}

EActiveTimerReturnType SFOLDGenesis::RefreshModel(double, float)
{
	// Allow the first material and PSO requests to finish without rendering a second view every frame.
	if (View != EView::Appearance) PendingCaptures = 0;
	if (!PendingCaptures) return EActiveTimerReturnType::Stop;
	Preview.Turn(0);
	return --PendingCaptures ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
}

void SFOLDGenesis::Appearance(FPanel& C)
{
	auto* Catalog = Type->Looks.Get();
	auto& Look = Working.Appearance;
	C.Box(TEXT("Hull"),47,40,546,400,11,11);
	C.Text(72,52,185,28,TEXT("ВНЕШНОСТЬ"),14,Gold,true);
	C.Text(342,52,161,28,TEXT("ПОРТРЕТ"),14,Gold,true);
	C.Box(TEXT("CRT"),68,86,188,292,14,14);
	C.Put(78,98,168,268,Preview.Show(*Screen->GetWorld(),*Type,Look));
	if (!PendingCaptures)
		RegisterActiveTimer(.32f,FWidgetActiveTimerDelegate::CreateSP(this,&SFOLDGenesis::RefreshModel));
	PendingCaptures = 4;
	auto Cycle = [this,Catalog](EFOLDPart Part,int32 Delta,int32 Focus)
	{
		auto& CurrentLook = Working.Appearance;
		const auto Rows = Catalog->Choices(Part,CurrentLook.Body);
		if (Rows.IsEmpty()) return;
		auto& Key = UFOLDAppearanceCatalog::Field(CurrentLook,Part);
		const int32 N = Rows.IndexOfByPredicate([Key](const auto* Row){ return Row->Key == Key; });
		Key = Rows[(N+Delta+Rows.Num())%Rows.Num()]->Key;
		Error = Catalog->Normalize(CurrentLook) ? FString() : TEXT("Для этого телосложения подобран совместимый вариант");
		Draw(Focus);
	};
	auto Arrow = [&](int32 X,int32 Y,int32 Size,EFOLDPart Part,int32 Delta,int32 Id)
	{
		C.Box(TEXT("Keycap"),X,Y,Size,Size,5,4);
		Track(C.Button(X,Y,Size,Size,Delta<0 ? TEXT("◀") : TEXT("▶"),
			[Cycle,Part,Delta,Id]{ Cycle(Part,Delta,Id); }),Id);
	};
	Arrow(275,103,30,EFOLDPart::Portrait,-1,100);
	Arrow(531,103,30,EFOLDPart::Portrait,1,101);
	const auto Faces = Catalog->Choices(EFOLDPart::Portrait,Look.Body);
	const int32 SelectedFace = Faces.IndexOfByPredicate([&Look](const auto* Face){ return Face->Key == Look.Portrait; });
	const int32 Start = FMath::Max(0,SelectedFace/6*6);
	for (int32 I=Start; I<FMath::Min(Start+6,Faces.Num()); ++I)
	{
		const auto Key = Faces[I]->Key;
		const int32 X = 313 + 35*(I-Start);
		C.Fill(X,98,34,40,Key==Look.Portrait ? Gold : FLinearColor::Black);
		C.Art(C.Theme && C.Theme->Texture(Key) ? Key : FName(TEXT("PartyHUD.Unknown")),X+2,101,30,34);
		Track(C.Button(X,98,34,40,{},[this,Key,I]{ Working.Appearance.Portrait = Key; Draw(120+I); },
			true,Faces[I]->Label.ToString()),120+I);
	}
	C.Box(TEXT("Well"),269,146,295,231,3.5f,3.5f);
	const TCHAR* Names[] = { TEXT("Телосложение"),TEXT("Голова"),TEXT("Причёска"),TEXT("Цвет волос"),TEXT("Борода"),TEXT("Оттенок кожи") };
	for (int32 I=0; I<UE_ARRAY_COUNT(Names); ++I)
	{
		const auto Part = EFOLDPart(I);
		const auto* Choice = Catalog->Find(Part,UFOLDAppearanceCatalog::Field(Look,Part),Look.Body);
		const int32 Y = 159 + I*35;
		C.Text(282,Y,102,23,Names[I],10,Ivory);
		C.Text(411,Y,114,23,Choice ? Choice->Label.ToString() : TEXT("Нет варианта"),10,Green,false,HAlign_Center);
		Arrow(385,Y,23,Part,-1,102+I*2);
		Arrow(528,Y,23,Part,1,103+I*2);
	}
	C.Text(267,376,296,13,Error,8,Gold,false,HAlign_Center);
	C.Key(104,385,24,22,TEXT("◀"),[this]{ Preview.Turn(-30); });
	C.Text(129,385,66,22,TEXT("ПОВОРОТ"),9,Gold,true,HAlign_Center);
	C.Key(195,385,24,22,TEXT("▶"),[this]{ Preview.Turn(30); });
	C.RedKey(315,388,115,TEXT("ГОТОВО"),[this]{ Accept(); });
	C.RedKey(462,388,112,TEXT("ОТМЕНА"),[this]{ Back(); });
}
