#include "UI/FOLDCharacterConsole.h"

#include "UI/FOLDRetroCharacter.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Combat/FOLDCombatRules.h"
#include "Engine/World.h"

using namespace FOLDRetro;

void UFOLDCharacterScreen::Targeting(AFOLDCharacter& Actor)
{
	using EMode = EFOLDCombatAction;
	FCanvasView C(TEXT("Target"));
	const auto* Fight = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	const auto Targets = Fight->EnemiesOf(&Actor);
	const FFOLDAttackOptions Modes(Actor);
	if (AttackSource.Get()!=Modes.Source() && (AttackSource.IsValid() || AttackSource.IsStale())) Aim = {};
	AttackSource = Modes.Source();
	if (!Modes.Find(Aim.Action)) Aim.Action = EMode::Default;
	if (const auto* Mode = Modes.Find(Aim.Action)) Aim.Action = Mode->Action;
	TargetCount = Targets.Num();
	if (!bPicked && !Targets.IsEmpty())
	{
		Enemy = Targets[0];
		bPicked = true;
	}
	auto* Target = Enemy.Get();
	bLiveTarget = Target && Targets.Contains(Target);
	const bool bAimed = Modes.Find(EMode::Aimed)!=nullptr;
	const auto& Zones = GetDefault<UFOLDCombatRules>()->Zones;
	if (bLiveTarget) C.Art(TEXT("GuardScan"),189,29,127,210);
	FVector2D Reticle = FVector2D::ZeroVector;
	for (const auto& Entry : Zones)
	{
		const auto Part = Entry.Key;
		const FName Key(*StaticEnum<EFOLDBodyPart>()->GetNameStringByValue(int64(Part)));
		const auto* Zone = C.Theme ? C.Theme->Zones.Find(Key) : nullptr;
		if (!Zone) continue;
		const auto P = Zone->Point;
		const auto L = Zone->Caption;
		const auto Hit = Zone->HitSize;
		const bool bLeft = L.X<P.X;
		const float Elbow = bLeft ? 175.f : 327.f;
		const bool bChosen = Aim.Part==Part && Aim.Action==EMode::Aimed;
		if (bChosen) Reticle = P;
		const FLinearColor Ink = bChosen ? Gold : Green;
		C.Fill(FMath::Min(double(Elbow),P.X),P.Y,FMath::Abs(P.X-Elbow)+1,1,Ink);
		C.Fill(Elbow,FMath::Min(P.Y,L.Y-3),1,FMath::Abs(P.Y-L.Y+3)+1,Ink);
		C.Fill(bLeft ? 158 : 327,L.Y-3,19,1,Ink);
		auto ZoneChoice = Aim;
		ZoneChoice.Action = EMode::Aimed;
		ZoneChoice.Part = Part;
		const auto View = Fight->Preview(&Actor,bLiveTarget ? Target : nullptr,ZoneChoice);
		const bool bValid = View.Result==EFOLDActionResult::Success;
		const FString Hint = !bAimed ? TEXT("Нет прицельного режима") : bValid ? Zone->Label : Title(View.Result);
		C.Text(L.X,L.Y-11,89,15,Zone->Label,10,Ink);
		C.Text(bLeft ? 31 : 445,L.Y-11,33,15,bValid ? FString::Printf(TEXT("%d%%"),View.Chance) : FString(TEXT("—")),11,Ivory);
		auto Choose = [this,ZoneChoice]{ Aim = ZoneChoice; Message.Reset(); Refresh(); };
		C.Button(bLeft ? 30 : 349,L.Y-14,126,22,{},Choose,bAimed && bLiveTarget,Hint);
		C.Button(P.X-Hit.X/2,P.Y-Hit.Y/2,Hit.X,Hit.Y,{},Choose,bAimed && bLiveTarget,Hint);
	}
	if (!Reticle.IsZero() && bLiveTarget) C.Art(TEXT("Reticle"),Reticle.X-16,Reticle.Y-16,32,32);
	auto SelectEnemy = [this](int32 Direction)
	{
		if (!Customer.IsValid()) return;
		auto Live = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>()->EnemiesOf(Customer.Get());
		if (Live.Num())
		{
			const int32 Current = Live.Find(Enemy.Get());
			Enemy = Live[Current==INDEX_NONE ? 0 : (Current+Direction+Live.Num())%Live.Num()];
			bPicked = true;
		}
		Message.Reset();
		Refresh();
	};
	C.Button(27,25,24,20,TEXT("◀"),[SelectEnemy]{ SelectEnemy(-1); },TargetCount>0);
	C.Button(53,25,106,20,bLiveTarget ? Target->CharacterName() : TEXT("Выбор цели"),
		[SelectEnemy]{ SelectEnemy(1); },TargetCount>0);
	C.Button(159,25,24,20,TEXT("▶"),[SelectEnemy]{ SelectEnemy(1); },TargetCount>0);
	C.Button(322,25,150,20,Aim.Action==EMode::Default ? TEXT("Нет атак") : Title(Aim.Action),[this]
	{
		if (Customer.IsValid()) Aim.Action = NextMode(*Customer.Get(),Aim.Action,false);
		Message.Reset();
		Refresh();
	},Modes.Modes().Num()>1,TEXT("Следующий режим"));
	auto Utility = [&](float X,EMode Kind,const FString& Name)
	{
		FFOLDCombatChoice Choice;
		Choice.Action = Kind;
		const auto Info = Fight->Preview(&Actor,nullptr,Choice);
		const bool bCan = Info.Result==EFOLDActionResult::Success;
		C.Button(X,220,145,20,Name,[this,Choice]{ Submit(Choice); },bCan,
			bCan ? FString::Printf(TEXT("%d ОД"),Info.Cost) : Title(Info.Result));
	};
	const auto* Held = Actor.CharacterExtension->GetCharacterInstance()->Inventory->Gear().Weapon();
	Utility(30,EMode::SwitchHand,ItemName(Held)+TEXT(" ↔"));
	Utility(331,EMode::Reload,TEXT("Зарядить"));
	const auto View = Fight->Preview(&Actor,bLiveTarget ? Target : nullptr,Aim);
	LastAim = View;
	const bool bReady = bLiveTarget && !Modes.Modes().IsEmpty() && View.Result==EFOLDActionResult::Success;
	FString Status = !bLiveTarget ? (bPicked ? TEXT("Цель недоступна") : TEXT("Нет противников"))
		: Modes.Modes().IsEmpty() ? TEXT("Нет доступных атак") : !bReady ? Title(View.Result)
		: FString::Printf(TEXT("%d ОД    %d%%    ~%d урона"),View.Cost,View.Chance,View.DamageOnHit);
	C.Text(23,265,105,24,bLiveTarget ? Target->CharacterName() : TEXT("—"),11,Gold,true);
	C.Text(133,265,154,24,Message.IsEmpty() ? Status : Message,11,bReady ? Ivory : Red);
	C.RedKey(294,267,108,TEXT("АТАКА"),[this]{ Submit(Aim,Enemy.Get()); },bReady,Status);
	C.RedKey(404,267,97,TEXT("ОТМЕНА"),[this]{ Back(); });
	Display(C);
}
