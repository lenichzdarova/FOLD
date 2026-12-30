#include "UI/FOLDCharacterConsole.h"

#include "UI/FOLDRetroCharacter.h"
#include "Core/FOLDGameplayTags.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Combat/FOLDCombatLog.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/PackageName.h"
#include "Story/FOLDJournal.h"
#include "World/FOLDWorldObjects.h"
#include "World/FOLDWorldState.h"

using namespace FOLDRetro;

void UFOLDCharacterScreen::Stations(TSharedRef<SScrollBox> Rows,FGameplayTag Operation)
{
	int32 Count = 0;
	for (TActorIterator<AFOLDStation> It(GetWorld()); It; ++It)
	{
		auto* Station = *It;
		FFOLDInteractionQuery Query;
		Query.Interactor = Customer.Get();
		Query.Hit = FHitResult(Station,nullptr,Station->GetActorLocation(),FVector::UpVector);
		Query.Hit.bBlockingHit = true;
		for (const auto& Offer : FOLDInteraction::Gather(Query))
		{
			if (Offer.Action!=Operation || !FOLDInteraction::InReach(Query,Offer.Range)) continue;
			++Count;
			FFOLDActionRequest Request;
			Request.Hit = Query.Hit;
			Request.ActionTag = Offer.Action;
			Request.Choice = Offer;
			const FString Caption = Operation==FOLDTags::Travel ? Station->Destination.GetAssetName() : Offer.Label.ToString();
			const auto Result = Customer->Actions->Evaluate(Request);
			Rows->AddSlot().Padding(2,7)[Action(Line(Caption,11,Green,true,true),[this,Request]
			{
				auto* Actor = Customer.Get();
				if (!Actor || Actor!=Selected(*this) || !IsValid(Request.Hit.GetActor())) return Refresh();
				Dispatch(Request,true);
			},Result==EFOLDActionResult::Success ? Caption : Title(Result),Result==EFOLDActionResult::Success)];
		}
	}
	if (!Count) Append(Rows,Operation==FOLDTags::Travel ? TEXT("Нет переходов рядом") : TEXT("Нет места для ожидания рядом"));
	if (!Message.IsEmpty()) Append(Rows,Message,Gold);
}

void UFOLDCharacterScreen::Journal()
{
	auto* GI = GetGameInstance();
	auto* State = GI->GetSubsystem<UFOLDWorldStateSubsystem>();
	const int64 Time = State->GetMinutes();
	const auto Day = static_cast<long long>(Time/1440+1);
	const bool bTasks = Page==EPage::Journal;
	const bool bLog = Page==EPage::CombatLog;
	const FName View = bTasks ? TEXT("Journal") : bLog ? TEXT("CombatLog") : Page==EPage::Rest ? TEXT("Rest") :
		Page==EPage::Archive ? TEXT("Archive") : TEXT("Status");
	FCanvasView C(View);
	C.Number(32,24,FString::Printf(TEXT("%02d"),int32(FMath::Min<long long>(Day,99))));
	C.Text(68,22,44,28,TEXT("ДЕНЬ"),10,Gold,true);
	C.Number(117,24,FString::Printf(TEXT("%04d"),FMath::Clamp(State->Karma(),-999,9999)));
	C.Text(179,22,64,28,TEXT("КАРМА"),10,Gold,true);
	C.Number(249,24,FString::Printf(TEXT("%02d%02d"),int32(Time/60%24),int32(Time%60)));
	const FString Name = bTasks ? TEXT("ЗАДАНИЯ") : bLog ? TEXT("БОЕВОЙ ЖУРНАЛ") :
		Page==EPage::Rest ? TEXT("ОЖИДАНИЕ") : Page==EPage::Archive ? TEXT("АРХИВ") : TEXT("СОСТОЯНИЕ");
	C.Text(125,78,342,28,Name,14,Green,true,HAlign_Center);
	C.Fill(128,110,336,1,Green*.45f);
	C.Text(128,114,336,20,FString::Printf(TEXT("День %lld      %02d:%02d      Карма %+d"),Day,
		int32(Time/60%24),int32(Time%60),State->Karma()),10,Gold,true,HAlign_Center);
	auto Rows = PageList();
	if (bTasks || Page==EPage::Status)
	{
		if (!bTasks)
		{
			Append(Rows,Customer->CharacterName()+TEXT("   ОЗ ")+HealthText(*Customer),Ivory,12);
			Append(Rows,FPackageName::GetShortName(UFOLDStatics::GetMapPackage(*GetWorld())));
		}
		int32 Count = 0;
		for (const auto& Pair : GI->GetSubsystem<UFOLDJournal>()->Entries)
		{
			const auto& Entry = Pair.Value;
			if (!Entry.Definition) continue;
			++Count;
			const auto* Stage = Entry.Definition->Nodes.Find(Entry.Current);
			Append(Rows,Entry.Definition->Title.ToString(),Entry.IsFailed() ? Red : Gold,12);
			Append(Rows,Stage ? Stage->Text.ToString() : TEXT("Завершено"));
		}
		if (!Count) Append(Rows,TEXT("Нет заданий"));
	}
	else if (bLog)
	{
		const auto* Log = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>()->Journal.Get();
		if (!Log || Log->History.IsEmpty()) Append(Rows,TEXT("Боевых событий нет"));
		else for (int32 I=Log->History.Num()-1; I>=0; --I)
		{
			const auto& Event = Log->History[I];
			Append(Rows,FString::Printf(TEXT("%02d   %s   %s   %s   %d %s"),Event.Round,*Event.Source,
				*Title(Event.Kind),*Event.Target,Event.Amount,Event.bCritical ? TEXT("!") : TEXT("")));
		}
	}
	else if (Page==EPage::Rest) Stations(Rows,FOLDTags::Wait);
	else Append(Rows,TEXT("Архивных записей нет"));
	C.Put(126,141,347,247,Rows);
	auto Tab = [&](int32 I,const FString& Caption,EPage Next)
	{
		const float Y = 133+I*78;
		C.Art(TEXT("RedKey"),34,Y,32,32);
		C.Text(17,Y+33,65,17,Caption,9,Gold,true,HAlign_Center);
		C.Button(16,Y,66,51,{},[this,Next]{ Navigate(Next); },true,Caption);
	};
	Tab(0,TEXT("СТАТУС"),EPage::Status);
	Tab(1,TEXT("КАРТА"),EPage::World);
	Tab(2,TEXT("АРХИВ"),EPage::Archive);
	C.Key(132,398,99,26,TEXT("ЗАДАНИЯ"),[this]{ Navigate(EPage::Journal); },!bTasks);
	C.Key(234,398,125,26,TEXT("ЖУРНАЛ БОЯ"),[this]{ Navigate(EPage::CombatLog); },!bLog);
	C.Key(362,398,103,26,TEXT("ЗАПИСЬ"),[this]{ Navigate(EPage::Quick); });
	C.RedKey(519,427,107,TEXT("ВЫХОД"),[this]{ DeactivateWidget(); });
	C.RedKey(16,398,69,TEXT("ЧАСЫ"),[this]{ Navigate(EPage::Rest); });
	Display(C);
}

void UFOLDCharacterScreen::Map()
{
	const FString Name = FPackageName::GetShortName(UFOLDStatics::GetMapPackage(*GetWorld()));
	const bool bTown = Page==EPage::Town;
	if (Page==EPage::World)
	{
		FCanvasView C(TEXT("World"));
		const auto Time = GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>()->GetMinutes();
		C.Number(520,36,FString::Printf(TEXT("%02d%02d"),int32(Time/60%24),int32(Time%60)));
		C.Text(36,30,407,27,Name,14,Ivory,true);
		auto Rows = PageList();
		Stations(Rows,FOLDTags::Travel);
		C.Put(488,188,128,119,Rows);
		C.RedKey(510,378,114,TEXT("ГОРОД"),[this]{ Navigate(EPage::Town); });
		C.RedKey(510,423,114,TEXT("ВЫХОД"),[this]{ Back(); });
		return Display(C);
	}
	FCanvasView C(bTown ? TEXT("Town") : TEXT("Automap"));
	const float X = bTown ? 536.f : 415.f;
	C.Text(38,42,X-92,24,Name,13,Green,true);
	C.Text(X,33,96,26,bTown ? TEXT("ГОРОД") : TEXT("КАРТА"),11,Gold,true);
	if (bTown)
	{
		auto Rows = PageList();
		Stations(Rows,FOLDTags::Travel);
		C.Put(45,99,415,302,Rows);
	}
	else
	{
		C.Art(TEXT("GreenLight"),197,216,14,14);
		C.Text(57,242,300,22,Customer->CharacterName(),11,Green,true,HAlign_Center);
		C.Text(50,378,310,25,TEXT("План местности недоступен"),11,Gold,false,HAlign_Center);
	}
	C.RedKey(X,289,100,bTown ? TEXT("МЕСТО") : TEXT("МИР"),[this,bTown]{ Navigate(bTown ? EPage::Automap : EPage::World); });
	C.RedKey(X,395,100,TEXT("НАЗАД"),[this]{ Back(); });
	Display(C);
}
