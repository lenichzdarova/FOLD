#include "UI/FOLDCharacterConsole.h"

#include "UI/FOLDRetroCharacter.h"
#include "Character/FOLDPerkCatalog.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "World/FOLDWorldState.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "Widgets/SBoxPanel.h"

using namespace FOLDRetro;

namespace
{
	struct FFOLDSpecialRow
	{
		const TCHAR* Title;
		const TCHAR* Art;
		int32 FFOLDAttributes::* Value;
	};
	const FFOLDSpecialRow Attributes[] = {
		{TEXT("Сила"),TEXT("Strength"),&FFOLDAttributes::Strength},
		{TEXT("Восприятие"),TEXT("Perception"),&FFOLDAttributes::Perception},
		{TEXT("Выносливость"),TEXT("Endurance"),&FFOLDAttributes::Endurance},
		{TEXT("Харизма"),TEXT("Charisma"),&FFOLDAttributes::Charisma},
		{TEXT("Интеллект"),TEXT("Intellect"),&FFOLDAttributes::Intelligence},
		{TEXT("Ловкость"),TEXT("Agility"),&FFOLDAttributes::Agility},
		{TEXT("Удача"),TEXT("Luck"),&FFOLDAttributes::Luck}
	};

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
	const bool bCreate = Page==EPage::Creation;
	if (bCreate && !DraftType && (!Actor || !CanCreate(*Actor))) return Back();
	FCanvasView C(bCreate ? TEXT("Creation") : TEXT("Sheet"));
	auto* Instance = Actor ? Actor->CharacterExtension->GetCharacterInstance() : nullptr;
	const auto* Type = DraftType ? DraftType.Get() : Cast<UFOLDCharacterDefinition>(Instance->GetDefinition());
	const FFOLDProgression Empty;
	const auto& P = Instance ? Instance->Progression : Empty;
	const auto* Rules = GetDefault<UFOLDProgressionSettings>();
	const int32 Remaining = (DraftType ? DraftType->CreationBudget() : Instance->CreationBudget()) - Draft.Total();
	const int32 Limit = Rules->Advancement.MaxTaggedSkills;
	FFOLDProgression Preview;
	const bool bComplete = bCreate && Type && Type->BuildPlayerProgression(Draft,DraftSkills,Preview);
	if (bCreate && !bComplete)
	{
		Preview.Attributes = Draft;
		Preview.TaggedSkills = DraftSkills;
		Rules->Initialize(Preview);
	}
	const auto Stats = bCreate ? Rules->Evaluate(Preview,Draft) : Instance->ReadStats();
	const auto& Tags = bCreate ? DraftSkills : P.TaggedSkills;
	C.Key(17,8,138,25,DraftType ? DraftType->Name.ToString() : Actor->CharacterName(),[this,bCreate]{ Navigate(bCreate ? EPage::Name : EPage::Select); }, !DraftType);
	C.Key(161,8,121,25,bCreate ? TEXT("ВОЗРАСТ —") : TEXT("СПУТНИКИ"),[this,bCreate]{ Navigate(bCreate ? EPage::Age : EPage::Party); }, !DraftType);
	C.Key(289,8,78,25,bCreate ? TEXT("ПОЛ —") : TEXT("НАВЫКИ"),[this,bCreate]{ Navigate(bCreate ? EPage::Gender : EPage::Skilldex); }, !DraftType);
	for (int32 I=0; I<UE_ARRAY_COUNT(Attributes); ++I)
	{
		const float Y = 49.f+I*32;
		const auto Field = Attributes[I].Value;
		const int32 Value = Stats.Attributes.*Field;
		C.Text(24,Y,79,21,Attributes[I].Title,10,AttributeIndex==I ? Ivory : Green);
		C.Button(20,Y,83,22,{},[this,I]{ AttributeIndex=I; Refresh(); },true,Attributes[I].Title);
		C.Number(106,Y-1,FString::Printf(TEXT("%02d"),FMath::Clamp(Value,0,99)));
		if (!bCreate) continue;
		auto Step = [this,Field,I](int32 Delta)
		{
			if (!DraftType && (!Customer.IsValid() || !CanCreate(*Customer))) return Back();
			const int32 Budget = DraftType ? DraftType->CreationBudget() : Customer->CharacterExtension->GetCharacterInstance()->CreationBudget();
			if (FMath::IsWithinInclusive(Draft.*Field+Delta,1,10) && (Delta<0 || Draft.Total()+Delta<=Budget))
				Draft.*Field += Delta;
			AttributeIndex = I;
			Refresh();
		};
		C.Key(138,Y,19,21,TEXT("−"),[Step]{ Step(-1); },Value>1);
		C.Key(158,Y,19,21,TEXT("+"),[Step]{ Step(1); },Remaining>0 && Value<10);
	}
	auto Vitals = PageList(TEXT("Vitals"));
	if (bCreate) Stat(Vitals,TEXT("Стартовые ОЗ"),Stats.StartingHealth);
	else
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
	Stat(Vitals,TEXT("Класс брони"),bCreate ? Stats.ArmorClass : FFOLDCombatPlan::ArmorClass(*Instance));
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
		if (bCreate || Stats.Skills.Contains(Formula.Skill)) Order.AddUnique(Formula.Skill);
	for (const auto& Pair : Stats.Skills) Order.AddUnique(Pair.Key);
	if (Order.IsEmpty()) Append(Skills,TEXT("Навыков нет"));
	for (const auto Tag : Order)
	{
		const bool bTagged = Tags.HasTagExact(Tag);
		const auto Ink = bTagged ? Ivory : Green;
		auto Row = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().HAlign(HAlign_Left)[Line(Label(Tag.GetTagName()),10,Tag==Skill ? Gold : Ink)]
			+ SHorizontalBox::Slot().AutoWidth()[Line(FString::Printf(TEXT("%d%%"),Stats.Skills.FindRef(Tag)),10,Ink)];
		if (bCreate) Row->AddSlot().AutoWidth().Padding(15,0)[SNew(SBox).WidthOverride(24)
			[Image(bTagged ? TEXT("Glow") : TEXT("Dark"))]];
		Skills->AddSlot()[SNew(SBox).HeightOverride(25.4f)[Action(Row,[this,Tag,bCreate,Limit]
		{
			if (bCreate)
			{
				if (DraftSkills.HasTagExact(Tag)) DraftSkills.RemoveTag(Tag);
				else if (DraftSkills.Num()<Limit) DraftSkills.AddTag(Tag);
			}
			else Skill = Tag;
			Refresh();
		},Tag.ToString(),!bCreate || bTagged || Tags.Num()<Limit)]];
	}
	C.Put(386,39,219,230,Skills);
	auto Details = List();
	if (bCreate)
	{
		C.Text(22,286,87,24,TEXT("СВОБОДНО"),11,Gold,true);
		C.Number(110,287,FString::Printf(TEXT("%02d"),FMath::Clamp(Remaining,0,99)));
		C.Text(184,286,180,24,TEXT("ОСОБЕННОСТИ"),11,Gold,true);
		C.Text(396,286,213,24,FString::Printf(TEXT("КЛЮЧЕВЫЕ   %d / %d"),Tags.Num(),Limit),11,Gold,true);
		const auto Traits = Instance ? Instance->Traits() : Type->Traits;
		if (!Traits.IsEmpty())
			for (auto Tag : Traits) Append(Details,Label(Tag.GetTagName()));
		else Append(Details,TEXT("Особенности не заданы"));
		if (!bComplete) Append(Details,Remaining ? TEXT("Распределите очки SPECIAL") : TEXT("Проверьте выбранные навыки"),Gold);
		C.Put(29,327,317,93,Details);
	}
	else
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
	C.RedKey(22,443,107,TEXT("ОПЦИИ"),[this]{ Navigate(EPage::Options); }, !DraftType);
	if (bCreate && !Message.IsEmpty()) C.Text(148,439,224,29,Message,10,Red);
	if (!bCreate && CanCreate(*Actor)) C.RedKey(155,443,210,TEXT("СОЗДАТЬ ПЕРСОНАЖА"),[this]{ Navigate(EPage::Creation); });
	C.RedKey(383,443,114,TEXT("ГОТОВО"),[this,bCreate]
	{
		if (!bCreate) return DeactivateWidget();
		if (DraftType)
		{
			if (GetGameInstance()->GetSubsystem<UPersistentDataSubsystem>()->StartCampaign(Draft, DraftSkills))
				return DeactivateWidget();
			Message = TEXT("Не удалось начать игру");
			return Refresh();
		}
		auto* Player = Customer.Get();
		if (Player && Player==Selected(*this) && CanCreate(*Player)
			&& Player->CharacterExtension->GetCharacterInstance()->FinalizeCreation(Draft,DraftSkills)) DeactivateWidget();
		else
		{
			Message = TEXT("Не удалось завершить создание");
			Refresh();
		}
	},!bCreate || bComplete);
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
	for (const auto& Pair : Stats.Skills)
	{
		const auto Tag = Pair.Key;
		Rows->AddSlot().Padding(0,3)[SNew(SBox).HeightOverride(60)[SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()[Action(Line(Label(Tag.GetTagName()),10,Ivory,true),
				[this,Tag]{ Skill=Tag; Navigate(EPage::Sheet); },TEXT("Показать в листе персонажа"))]
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(84)
				[Line(FString::Printf(TEXT("%d%%"),Pair.Value))]]]];
	}
	if (Stats.Skills.IsEmpty()) Append(Rows,TEXT("Нет навыков"));
	C.Put(14,44,157,272,Rows);
	C.RedKey(51,331,111,TEXT("ОТМЕНА"),[this]{ Back(); });
	Display(C);
}
