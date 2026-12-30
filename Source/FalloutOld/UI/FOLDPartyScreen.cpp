#include "UI/FOLDCharacterConsole.h"

#include "UI/FOLDRetroCharacter.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "PlayerController/FOLDSelectionComponent.h"

using namespace FOLDRetro;

void UFOLDCharacterScreen::Party(AFOLDCharacter& Actor)
{
	auto* Group = UFOLDStatics::GetPlayerParty(this);
	auto* Registry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
	TArray<FGuid> Members;
	if (Group)
	{
		for (FGuid ID : Group->GetMembers())
		{
			auto* Entry = Registry->FindCharacter(ID);
			if (Entry && IsValid(Cast<AFOLDCharacter>(Entry->GetRepresentation()))) Members.AddUnique(ID);
		}
	}
	const FGuid Current = Actor.GetEntityInstance()->GetInstanceID();
	Members.AddUnique(Current);
	if (!Members.Contains(Member)) Member = Current;
	auto* Instance = Registry->FindCharacter(Member);
	auto* Candidate = Instance ? Cast<AFOLDCharacter>(Instance->GetRepresentation()) : nullptr;
	if (!Candidate) return Back();
	auto Select = [this](EPage Destination)
	{
		auto* Entry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>()->FindCharacter(Member);
		auto* Target = Entry ? Cast<AFOLDCharacter>(Entry->GetRepresentation()) : nullptr;
		auto* Selection = GetOwningPlayer()->FindComponentByClass<UFOLDSelectionComponent>();
		if (!Target || !Selection || !Selection->SelectFromPartyScreen(Target)) return Back();
		if (Customer.Get() != Target) Positions.Reset();
		Customer = Target;
		Inspected.Reset();
		Skill = {};
		Perk = {};
		Detail = 0;
		Navigate(Destination);
	};
	auto Step = [this,Members](int32 Delta)
	{
		Member = Members[(Members.Find(Member)+Delta+Members.Num())%Members.Num()];
		Refresh();
	};
	const auto Stats = Instance->ReadStats();
	const auto& Gear = Instance->Inventory->Gear();
	auto Info = List();
	Append(Info,Candidate->CharacterName(),Gold,13);
	Append(Info,TEXT("Здоровье   ")+HealthText(*Candidate));
	Append(Info,TEXT("Оружие   ")+ItemName(Gear.Weapon()));
	Append(Info,TEXT("Броня   ")+FString::FromInt(FFOLDCombatPlan::ArmorClass(*Instance)));
	Append(Info,TEXT("Ключевые навыки"),Gold);
	for (const auto Tag : Instance->Progression.TaggedSkills) Append(Info,Label(Tag.GetTagName()));
	if (Page==EPage::Select)
	{
		FCanvasView C(TEXT("Select"));
		if (C.Theme) C.Art(C.Theme->Art(Instance->GetDefinition()),63,99,150,150);
		C.Key(69,268,30,26,TEXT("◀"),[Step]{ Step(-1); },Members.Num()>1);
		C.Key(177,268,30,26,TEXT("▶"),[Step]{ Step(1); },Members.Num()>1);
		C.Text(100,268,76,26,Candidate->CharacterName(),11,Gold,true,HAlign_Center);
		const auto& A = Stats.Attributes;
		const int32 Values[] = { A.Strength,A.Perception,A.Endurance,A.Charisma,A.Intelligence,A.Agility,A.Luck };
		const TCHAR* Names[] = { TEXT("Сила"),TEXT("Восприятие"),TEXT("Выносливость"),TEXT("Харизма"),
			TEXT("Интеллект"),TEXT("Ловкость"),TEXT("Удача") };
		for (int32 I=0; I<UE_ARRAY_COUNT(Values); ++I)
			C.Text(240,110+24*I,112,22,FString::Printf(TEXT("%s   %d"),Names[I],Values[I]));
		C.Put(392,114,165,196,Info);
		C.Key(43,390,131,32,TEXT("ВЫБРАТЬ"),[Select]{ Select(EPage::Sheet); });
		C.Key(184,390,131,32,TEXT("СНАРЯЖЕНИЕ"),[Select]{ Select(EPage::Inventory); });
		C.Key(325,390,131,32,TEXT("СОЗДАТЬ"),[Select]{ Select(EPage::Creation); },
			!bInCombat && Instance->CreationBudget() && Candidate==UFOLDStatics::GetPlayerCharacter(this));
		C.Key(466,390,131,32,TEXT("НАЗАД"),[this]{ Back(); });
		return Display(C);
	}
	if (Page==EPage::Tactics)
	{
		FCanvasView C(TEXT("Tactics"));
		C.Text(35,25,412,28,TEXT("ТАКТИКА · ")+Candidate->CharacterName(),15,Gold,true);
		C.Art(Body(C.Theme,*Candidate),33,80,125,287);
		const TCHAR* Names[] = { TEXT("Оружие"),TEXT("Дистанция"),TEXT("Цель"),TEXT("Лечение"),TEXT("Отступление"),TEXT("Атаки по площади") };
		for (int32 I=0; I<UE_ARRAY_COUNT(Names); ++I)
		{
			const int32 Y = 80+52*I;
			C.Text(174,Y,159,30,Names[I],11,Gold,true);
			C.Key(335,Y,30,30,TEXT("◀"),{},false);
			C.Text(369,Y,184,30,TEXT("Не задано"),11,Green,false,HAlign_Center);
			C.Key(557,Y,30,30,TEXT("▶"),{},false);
		}
		C.Text(175,396,406,20,TEXT("Изменение тактики недоступно"),11,Ivory);
		C.RedKey(43,428,130,TEXT("ОТМЕНА"),[this]{ Back(); });
		C.RedKey(485,428,126,TEXT("ГОТОВО"),[this]{ Back(); });
		return Display(C);
	}
	FCanvasView C(TEXT("Party"));
	C.Art(Body(C.Theme,*Candidate),37,44,144,300);
	C.Text(34,354,149,25,Candidate->CharacterName(),11,Gold,true,HAlign_Center);
	C.Button(16,354,22,25,TEXT("◀"),[Step]{ Step(-1); },Members.Num()>1);
	C.Button(181,354,22,25,TEXT("▶"),[Step]{ Step(1); },Members.Num()>1);
	C.Put(242,55,331,212,Info);
	C.Key(216,325,123,40,TEXT("ОРУЖИЕ"),[Select]{ Select(EPage::Inventory); });
	C.Key(344,325,123,40,TEXT("БРОНЯ"),[Select]{ Select(EPage::Inventory); });
	C.Key(472,325,123,40,TEXT("ТАКТИКА"),[this]{ Navigate(EPage::Tactics); });
	C.RedKey(50,427,119,TEXT("ОБМЕН"),{},false,TEXT("Нет передачи вещей внутри отряда"));
	C.RedKey(487,427,121,TEXT("ГОТОВО"),[this]{ Back(); });
	Display(C);
}
