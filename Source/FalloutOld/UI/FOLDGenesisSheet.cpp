#include "UI/SFOLDGenesis.h"

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDPerkCatalog.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "UI/FOLDCharacterConsole.h"
#include "UI/FOLDSpecialRows.h"
#include "Widgets/SBoxPanel.h"

using namespace FOLDRetro;

void SFOLDGenesis::Sheet(FPanel& C)
{
	const auto* Rules = Type->Creation.Get();
	const auto& Who = Draft.Personal.Identity;
	const auto& Cards = Rules->Cards;
	const auto* Progress = GetDefault<UFOLDProgressionSettings>();
	FFOLDProgression Base;
	const FString Problem = Type->CheckDraft(Draft,Base,false);
	if (!Problem.IsEmpty()) Error = Problem;
	const auto Stats = UFOLDCharacterInstance::Calculate(Base,Type->PerkCatalog,Draft.Personal.Traits);
	const auto& Tags = Draft.TaggedSkills;
	const int32 Remaining = Rules->Budget - Draft.Attributes.Total();

	auto Header = [&](int32 X,int32 W,const FString& Title,EView Page,int32 Id)
	{
		C.Box(TEXT("Keycap"),X,8,W,25,5,4);
		Track(C.Button(X,8,W,25,Title,[this,Page]{ Open(Page); }),Id);
	};
	Header(14,105,FText::FromString(Who.Name).ToUpper().ToString(),EView::Name,90);
	Header(121,104,FString::Printf(TEXT("ВОЗРАСТ   %d"),Who.Age),EView::Age,91);
	Header(227,56,Rules->Genders.FindRef(Who.Gender).ToString().ToUpper(),EView::Gender,92);
	Header(285,78,TEXT("ОБЛИК"),EView::Appearance,93);
	C.Box(TEXT("Well"),13,36,178,240,3.5f,3.5f);
	C.Box(TEXT("Well"),193,36,171,240,3.5f,3.5f);
	C.Box(TEXT("Well"),368,32,259,244,3.5f,3.5f);
	C.Text(381,7,210,25,TEXT("НАВЫКИ"),13,Gold,true);

	auto Number = [&](int32 X,int32 Y,int32 Value)
	{
		for (int32 I=0; I<2; ++I) C.Box(TEXT("Keycap"),X+I*15,Y,16,24,5,6);
		C.Number(X,Y,FString::Printf(TEXT("%02d"),Value));
	};
	for (int32 I=0; I<UE_ARRAY_COUNT(Attributes); ++I)
	{
		const auto& Row = Attributes[I];
		const int32 Y=46+I*32;
		const int32 Raw = Draft.Attributes.*Row.Value;
		const int32 Effective = Stats.Attributes.*Row.Value;
		C.Text(22,Y,78,24,Row.Title,10,Green);
		Number(106,Y,Raw);
		if (Effective!=Raw) C.Text(91,Y,15,24,FString::Printf(TEXT("%+d"),Effective-Raw),8,Gold);
		Explain(C.Button(20,Y,116,24,{},[]{},true,Row.Title),I);
		for (int32 Side=0; Side<2; ++Side)
		{
			const int32 X = 139+Side*20;
			C.Box(TEXT("Keycap"),X,Y+1,19,21,6,6);
			auto Button = C.Button(X,Y+1,19,21,Side ? TEXT("+") : TEXT("−"),
				[this,I,Side]{ Change(I,Side?1:-1); });
			Explain(Button,I);
			Track(Button,50+I*2+Side);
		}
	}
	struct FValue { const TCHAR* Label; int32 Value; bool bPercent = false; };
	const FValue Vitals[] = {
		{TEXT("Здоровье"),Stats.StartingHealth},{TEXT("Класс брони"),Stats.ArmorClass},
		{TEXT("Очки действия"),Stats.ActionPoints},{TEXT("Переносимый вес"),Stats.CarryWeight},
		{TEXT("Урон в ближнем"),Stats.MeleeDamage},{TEXT("Инициатива"),Stats.Sequence},
		{TEXT("Скор. лечения"),Stats.HealingRate},{TEXT("Критический"),Stats.CriticalChance,true},
		{TEXT("Защита от яда"),Stats.PoisonResistance,true},{TEXT("Защита от рад."),Stats.RadiationResistance,true}
	};
	for (int32 I=0; I<UE_ARRAY_COUNT(Vitals); ++I)
	{
		const auto& Row = Vitals[I];
		C.Text(204,44+16*I,111,16,Row.Label,10);
		FString Value = FString::FromInt(Row.Value);
		if (!I) Value += TEXT("/") + FString::FromInt(Row.Value);
		if (Row.bPercent) Value += TEXT("%");
		C.Text(316,44+16*I,35,16,Value,10,Ivory,false,HAlign_Right);
	}
	C.Fill(206,211,144,1,Gold*.5f);
	C.Text(205,217,141,16,FString::Printf(TEXT("Спутники   %d"),Stats.CompanionLimit),10,Ivory);
	C.Text(205,233,141,16,TEXT("Базовый SPECIAL"),10,Ivory);
	C.Text(205,249,141,16,FString::Printf(TEXT("%d / %d"),Draft.Attributes.Total(),Rules->Budget),10,Remaining ? Gold : Green);

	for (int32 I=0; I<Progress->Skills.Num(); ++I)
	{
		const auto ChoiceTag = Progress->Skills[I].Skill;
		const float Y=39.f+12.55f*I;
		const bool bOn = Tags.HasTagExact(ChoiceTag);
		const auto Color = bOn ? Ivory : Green;
		C.Text(381,Y,151,12.5f,Label(ChoiceTag.GetTagName()),10,Color);
		C.Text(536,Y,46,12.5f,FString::Printf(TEXT("%d%%"),Stats.Skills.FindRef(ChoiceTag)),10,Color,false,HAlign_Right);
		C.Art(bOn ? TEXT("Glow") : TEXT("Dark"),594,Y,13,12.5f);
		Explain(C.Button(376,Y,240,12.5f,{},[this,ChoiceTag,I]{ Highlight=10+I; Toggle(ChoiceTag,false); }),10+I);
	}
	C.Text(21,283,80,24,TEXT("СВОБОДНО"),10,Gold,true);
	Number(104,281,Remaining);
	C.Text(183,283,179,24,FString::Printf(TEXT("ОСОБЕННОСТИ    %d / 2"),Draft.Personal.Traits.Num()),10,Gold,true);
	C.Text(381,283,230,24,FString::Printf(TEXT("КЛЮЧЕВЫЕ НАВЫКИ    %d / 3"),Tags.Num()),10,Gold,true);
	C.Box(TEXT("Well"),13,307,351,130,3.5f,3.5f);
	for (int32 I=0; I<Cards.Num(); ++I)
	{
		const int32 X = 23 + I/8*168;
		const float Y = 313 + I%8*14.5f;
		const auto ChoiceTag = Cards[I].Trait;
		const bool bOn = Draft.Personal.Traits.HasTagExact(ChoiceTag);
		C.Art(bOn ? TEXT("Glow") : TEXT("Dark"),X,Y+1,13,12);
		C.Text(X+17,Y,143,14,Cards[I].Title.ToString(),10,bOn ? Ivory : Green);
		Explain(C.Button(X,Y,164,14.5f,{},[this,ChoiceTag,I]{ Highlight=30+I; Toggle(ChoiceTag,true); }),30+I);
	}
	C.Box(TEXT("Brass"),368,307,259,130,3.5f,3.5f);
	C.Put(373,312,249,120,SAssignNew(Card,SBox).Visibility(EVisibility::HitTestInvisible));
	Describe(Highlight);
	Track(C.RedKey(21,443,94,TEXT("ОПЦИИ"),[this]{ Open(EView::Options); }),94);
	C.Text(113,440,267,26,Error,10,Red,true,HAlign_Center);
	C.RedKey(389,443,109,TEXT("ГОТОВО"),[this]{ Commit(); });
	C.RedKey(510,443,113,TEXT("ОТМЕНА"),[this]{ Screen->Back(); });
}

void SFOLDGenesis::Describe(int32 Id)
{
	if (!Card || !Type.IsValid()) return;
	Highlight = Id;
	FPanel Info(FVector2D(249,120));
	FString TitleText, Description, Benefit, Cost;
	FName Art;
	const auto* Rules = GetDefault<UFOLDProgressionSettings>();
	if (Id < UE_ARRAY_COUNT(Attributes))
	{
		const auto& Row = Attributes[Id];
		Art = Row.Art;
		TitleText = Row.Title;
		const TCHAR* Tips[] = { TEXT("Определяет грузоподъёмность и урон в ближнем бою."),
			TEXT("Помогает опередить врага и заметить ловушку."),
			TEXT("Влияет на здоровье, сопротивление яду и радиации."),
			TEXT("Помогает договориться, торговаться и вести отряд."),
			TEXT("Помогает в лечении, ремонте и научных задачах."),
			TEXT("Влияет на очки действия, защиту и владение оружием."),
			TEXT("Влияет на критические удары и азартные игры.") };
		Description = Tips[Id];
		FFOLDProgression Base;
		if (Type->CheckDraft(Draft,Base,false).IsEmpty())
		{
			const auto Stats = UFOLDCharacterInstance::Calculate(Base,Type->PerkCatalog,Draft.Personal.Traits);
			Benefit = FString::Printf(TEXT("База   %d"),Draft.Attributes.*Row.Value);
			Cost = FString::Printf(TEXT("Итог   %d"),Stats.Attributes.*Row.Value);
		}
	}
	else if (Rules->Skills.IsValidIndex(Id-10))
	{
		const auto& Formula = Rules->Skills[Id-10];
		TitleText = Label(Formula.Skill.GetTagName());
		Description = TEXT("Ключевой навык получает прибавку на старте и быстрее растёт при обучении.");
		Benefit = FString::Printf(TEXT("При выборе   +%d"), Rules->Advancement.TaggedBonus);
		const int32 Factors[] = {Formula.Strength,Formula.Perception,Formula.Endurance,Formula.Charisma,
			Formula.Intelligence,Formula.Agility,Formula.Luck};
		for (int32 I=0; I<UE_ARRAY_COUNT(Factors); ++I)
			if (Factors[I])
			{
				if (Art.IsNone()) Art = Attributes[I].Art;
				if (!Cost.IsEmpty()) Cost += TEXT(", ");
				Cost += Attributes[I].Title;
			}
	}
	else if (Type->Creation->Cards.IsValidIndex(Id-30))
	{
		const auto& Trait = Type->Creation->Cards[Id-30];
		TitleText = Trait.Title.ToString();
		Description = Trait.Description.ToString();
		Art = Trait.Art;
		const auto* Modifier = Type->PerkCatalog ? Type->PerkCatalog->Traits.Find(Trait.Trait) : nullptr;
		if (Modifier)
		{
			auto Effect = [&](int32 N,const FString& Name)
			{
				if (!N) return;
				auto& Text = N>0 ? Benefit : Cost;
				if (!Text.IsEmpty()) Text += TEXT(", ");
				Text += FString::Printf(TEXT("%+d  %s"),N,*Name);
			};
			const auto& S = Modifier->Special;
			const int32 Delta[] = {S.Strength,S.Perception,S.Endurance,S.Charisma,S.Intelligence,S.Agility,S.Luck};
			for (int32 I=0; I<UE_ARRAY_COUNT(Delta); ++I) Effect(Delta[I],Attributes[I].Title);
			for (const auto& Pair : Modifier->Skills) Effect(Pair.Value,Label(Pair.Key.GetTagName()));
		}
	}
	Info.Art(Art,6,16,84,84);
	Info.Text(99,5,142,18,FText::FromString(TitleText).ToUpper().ToString(),12,Ivory,true);
	Info.Put(99,26,142,54,Line(Description,9,Ivory,false,true));
	Info.Text(99,84,142,15,Benefit,10,Green);
	Info.Text(99,100,142,15,Cost,10,Id>=30 ? Red : Ivory);
	Card->SetContent(Info.Finish());
}
