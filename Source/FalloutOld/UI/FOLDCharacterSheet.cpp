#include "UI/FOLDCharacterConsole.h"

#include "UI/FOLDRetroCharacter.h"
#include "Character/FOLDPerkCatalog.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Actions/FOLDTargetAction.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "GameFramework/PlayerController.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "World/FOLDWorldState.h"
#include "UI/FOLDSpecialRows.h"
#include "Widgets/SBoxPanel.h"

using namespace FOLDRetro;

namespace
{
	bool CanCreate(AFOLDCharacter& Actor)
	{
		const auto* Instance = Actor.CharacterExtension->GetCharacterInstance();
		return Instance && Instance->CreationBudget()>0 && UFOLDStatics::GetPlayerCharacter(Actor.GetWorld())==&Actor
			&& !Actor.GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat();
	}

	void Stat(TSharedRef<SScrollBox> Rows,const FString& Name,int32 Value)
	{
		Append(Rows,FString::Printf(TEXT("%s   %d"),*Name,Value),Green,10);
	}
}

void UFOLDCharacterScreen::Sheet(AFOLDCharacter* Actor)
{
	FCanvasView C(TEXT("Sheet"));
	auto* Instance = Actor->CharacterExtension->GetCharacterInstance();
	const auto* Type = Cast<UFOLDCharacterDefinition>(Instance->GetDefinition());
	const auto& P = Instance->Progression;
	const auto* Rules = GetDefault<UFOLDProgressionSettings>();
	const auto Stats = Instance->ReadStats();
	const auto& Tags = P.TaggedSkills;
	C.Key(17,8,138,25,Actor->CharacterName(),[this]{ Navigate(EPage::Select); });
	C.Key(161,8,121,25,TEXT("СПУТНИКИ"),[this]{ Navigate(EPage::Party); });
	C.Key(289,8,78,25,TEXT("НАВЫКИ"),[this]{ Navigate(EPage::Skilldex); });
	for (int32 I=0; I<UE_ARRAY_COUNT(Attributes); ++I)
	{
		const float Y = 49.f+I*32;
		const auto Field = Attributes[I].Value;
		const int32 Value = Stats.Attributes.*Field;
		C.Text(24,Y,79,21,Attributes[I].Title,10,AttributeIndex==I ? Ivory : Green);
		C.Button(20,Y,83,22,{},[this,I]{ AttributeIndex=I; Refresh(); },true,Attributes[I].Title);
		C.Number(106,Y-1,FString::Printf(TEXT("%02d"),FMath::Clamp(Value,0,99)));
	}
	auto Vitals = PageList(TEXT("Vitals"));
	{
		Append(Vitals,TEXT("Здоровье  ")+HealthText(*Actor),Green,10);
		for (const auto& Effect : Instance->Snapshot.Conditions)
		{
			const auto Key = FName(*StaticEnum<EFOLDBodyPart>()->GetNameStringByValue(int64(Effect.Part)));
			const auto* Zone = C.Theme ? C.Theme->Zones.Find(Key) : nullptr;
			Append(Vitals,Title(Effect.Type)+TEXT(" · ")+(Zone ? Zone->Label : Title(Effect.Part)),Gold,10);
		}
		if (Instance->Snapshot.Conditions.IsEmpty()) Append(Vitals,TEXT("Нет состояний"),Green,10);
	}
	Stat(Vitals,TEXT("Класс брони"),FFOLDCombatPlan::ArmorClass(*Instance));
	Stat(Vitals,TEXT("Очки действия"),Stats.ActionPoints);
	Stat(Vitals,TEXT("Переносимый вес"),Stats.CarryWeight);
	Stat(Vitals,TEXT("Урон в ближнем"),Stats.MeleeDamage);
	Stat(Vitals,TEXT("Инициатива"),Stats.Sequence);
	Stat(Vitals,TEXT("Критический, %"),Stats.CriticalChance);
	Stat(Vitals,TEXT("Лечение"),Stats.HealingRate);
	Stat(Vitals,TEXT("Защита от яда, %"),Stats.PoisonResistance);
	Stat(Vitals,TEXT("Защита от радиации, %"),Stats.RadiationResistance);
	C.Put(205,48,151,221,Vitals);
	C.Text(388,6,193,23,TEXT("НАВЫКИ"),11,Gold,true);
	auto Skills = PageList(TEXT("Skills"));
	TArray<FGameplayTag> Order;
	for (const auto& Formula : Rules->Skills)
		if (Stats.Skills.Contains(Formula.Skill)) Order.AddUnique(Formula.Skill);
	for (const auto& Pair : Stats.Skills) Order.AddUnique(Pair.Key);
	if (Order.IsEmpty()) Append(Skills,TEXT("Навыков нет"));
	for (const auto Tag : Order)
	{
		const bool bTagged = Tags.HasTagExact(Tag);
		const auto Ink = bTagged ? Ivory : Green;
		auto Row = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().HAlign(HAlign_Left)[Line(Label(Tag.GetTagName()),10,Tag==Skill ? Gold : Ink)]
			+ SHorizontalBox::Slot().AutoWidth()[Line(FString::Printf(TEXT("%d%%"),Stats.Skills.FindRef(Tag)),10,Ink)];
		Skills->AddSlot()[SNew(SBox).HeightOverride(25.4f)[Action(Row,[this,Tag]
		{
			Skill = Tag;
			Refresh();
		},Label(Tag.GetTagName()))]];
	}
	C.Put(386,39,219,230,Skills);
	auto Details = PageList(TEXT("CharacterDetails"));
	{
		C.Text(19,285,136,24,FString::Printf(TEXT("УРОВЕНЬ   %d"),P.Level()),11,Gold,true);
		C.Text(172,285,184,24,FString::Printf(TEXT("ОПЫТ   %d"),P.Experience),11,Gold,true);
		C.Text(395,285,175,24,FString::Printf(TEXT("ОЧКИ НАВЫКОВ   %d"),P.SkillPoints),11,Gold,true);
		const int32 Cost = Skill.IsValid() ? Instance->TrainingPrice(Skill) : 0;
		C.Key(572,286,21,21,TEXT("−"),{},false,TEXT("Нельзя отменить обучение"));
		C.Key(595,286,21,21,TEXT("+"),[this]
		{
			if (Customer.IsValid() && Customer.Get()==Selected(*this) && Customer->GetEntityInstance())
				Customer->CharacterExtension->GetCharacterInstance()->Train(Skill);
			Refresh();
		},Cost>0 && P.SkillPoints>=Cost,FString::Printf(TEXT("Обучение · %d"),Cost));
		C.Key(16,314,114,23,TEXT("ПЕРКИ"),[this]{ Navigate(EPage::Perks); });
		C.Key(131,314,114,23,TEXT("КАРМА"),[this]{ Detail=1; Refresh(); });
		C.Key(246,314,114,23,TEXT("УБИЙСТВА"),[this]{ Detail=2; Refresh(); });
		if (Detail==1) Stat(Details,TEXT("Карма"),GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>()->Karma());
		else if (Detail==2) Append(Details,TEXT("Статистика убийств недоступна"));
		else
		{
			const auto Identity = Instance->Identity();
			if (Identity.Age)
			{
				const auto* Gender = Type && Type->Creation ? Type->Creation->Genders.Find(Identity.Gender) : nullptr;
				Append(Details, FString::FromInt(Identity.Age) + TEXT(" · ") +
					(Gender ? Gender->ToString() : Label(Identity.Gender)), Ivory);
			}
			for (auto Tag : Instance->Traits())
			{
				const auto* Card = Type && Type->Creation ? Type->Creation->Card(Tag) : nullptr;
				Append(Details, Card ? Card->Title.ToString() : Label(Tag.GetTagName()), Gold);
			}
			Stat(Details,TEXT("Доступно способностей"),Instance->AvailablePerks());
			for (const auto& Pair : P.PerkRanks) Stat(Details,Label(Pair.Key.GetTagName()),Pair.Value);
		}
		C.Put(29,350,317,72,Details);
	}
	const auto& SelectedRow = Attributes[AttributeIndex];
	C.Art(SelectedRow.Art,380,332,81,81);
	C.Text(475,327,138,23,FString(SelectedRow.Title).ToUpper(),12,Ivory,true);
	auto Description = List();
	Stat(Description,TEXT("Значение"),Stats.Attributes.*SelectedRow.Value);
	for (const auto& Formula : Rules->Skills)
	{
		auto Changed = Stats.Attributes;
		Changed.*SelectedRow.Value += Changed.*SelectedRow.Value<10 ? 1 : -1;
		if (Formula.Evaluate(Changed)!=Formula.Evaluate(Stats.Attributes)) Append(Description,Label(Formula.Skill.GetTagName()),Ivory,10);
	}
	C.Put(475,354,135,68,Description);
	C.RedKey(22,443,107,TEXT("ОПЦИИ"),[this]{ Navigate(EPage::Options); });
	if (CanCreate(*Actor)) C.RedKey(155,443,210,TEXT("СОЗДАТЬ ПЕРСОНАЖА"),[this]{ Navigate(EPage::Creation); });
	C.RedKey(383,443,114,TEXT("ГОТОВО"),[this]{ DeactivateWidget(); });
	C.RedKey(502,443,122,TEXT("ОТМЕНА"),[this]{ Back(); });
	Display(C);
}

void UFOLDCharacterScreen::Perks(AFOLDCharacter& Actor)
{
	FCanvasView C(TEXT("Perks"));
	auto* Instance = Actor.CharacterExtension->GetCharacterInstance();
	const auto* Type = Cast<UFOLDCharacterDefinition>(Instance->GetDefinition());
	const auto* Catalog = Type ? Type->PerkCatalog.Get() : nullptr;
	const auto* Rule = Catalog ? Catalog->Perks.Find(Perk) : nullptr;
	C.Text(26,12,349,21,TEXT("ВЫБЕРИТЕ СПОСОБНОСТЬ"),11,Gold,true);
	auto Rows = PageList();
	if (!Catalog || Catalog->Perks.IsEmpty()) Append(Rows,TEXT("Нет способностей"));
	else for (const auto& Pair : Catalog->Perks)
	{
		const auto Tag = Pair.Key;
		Rows->AddSlot().Padding(2,4)[Action(Line(Label(Tag.GetTagName()),11,Tag==Perk ? Ivory : Green,true,true),
			[this,Tag]{ Perk=Tag; Refresh(); })];
	}
	C.Put(32,51,190,124,Rows);
	C.Arrows(236,53,Rows);
	if (Rule)
	{
		C.Art(C.Theme && C.Theme->Texture(Perk.GetTagName()) ? Perk.GetTagName() : FName(TEXT("Unknown")),273,43,105,105);
		C.Text(390,43,164,23,Label(Perk.GetTagName()),12,Gold,true);
		C.Text(390,79,161,22,FString::Printf(TEXT("С уровня %d"),Rule->MinimumLevel));
		C.Text(390,103,161,22,FString::Printf(TEXT("Ранг %d / %d"),Instance->Progression.PerkRanks.FindRef(Perk),Rule->RankLimit));
	}
	C.RedKey(269,191,134,TEXT("ГОТОВО"),[this]
	{
		auto* Hero = Customer.IsValid() ? Customer->CharacterExtension->GetCharacterInstance() : nullptr;
		if (Hero && Customer.Get()==Selected(*this) && Hero->LearnPerk(Perk)) { Detail=0; Back(); }
		else Refresh();
	},Rule && Instance->CanLearnPerk(Perk),TEXT("Для изучения нужны свободный перк и выполнение условий"));
	C.RedKey(450,191,110,TEXT("ОТМЕНА"),[this]{ Back(); });
	Display(C);
}

void UFOLDCharacterScreen::Skilldex(AFOLDCharacter& Actor)
{
	FCanvasView C(TEXT("Skilldex"));
	C.Text(28,11,133,22,TEXT("НАВЫКИ"),14,Gold,true,HAlign_Center);
	const auto Stats = Actor.CharacterExtension->GetCharacterInstance()->ReadStats();
	auto Rows = PageList();
	for (const auto& Rule : GetDefault<UFOLDTargetSettings>()->Skills)
	{
		const auto Tag = Rule.Action;
		const FString LabelText = FString::Printf(TEXT("%s   %d%%"), *Rule.Title, Stats.Skills.FindRef(Tag));
		Rows->AddSlot().Padding(0,3)[SNew(SBox).HeightOverride(64)[Action(
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(52)[Image(Rule.Icon)]]
			+ SHorizontalBox::Slot().VAlign(VAlign_Center)[Line(LabelText,10,Ivory,true)],
			[this,Tag]
			{
				auto* PC = GetOwningPlayer();
				if (auto* Presenter = PC ? PC->FindComponentByClass<UFOLDInteractionPresenter>() : nullptr)
				{
					FFOLDActionRequest Order;
					Order.ActionTag = Tag;
					DeactivateWidget();
					Presenter->Aim(Order);
				}
			},TEXT("Выбрать цель"))]];
	}
	C.Put(14,44,157,272,Rows);
	C.RedKey(51,331,111,TEXT("ОТМЕНА"),[this]{ Back(); });
	Display(C);
}
