#include "UI/FOLDTreatmentScreen.h"

#include "Actions/FOLDTreatment.h"
#include "Character/FOLDHeroComponent.h"
#include "Engine/World.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/Misc/FOLDStatics.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "UI/FOLDRetroCharacter.h"
#include "GameFramework/PlayerController.h"

using namespace FOLDRetro;

void UFOLDTreatmentScreen::Open(APlayerController* PC, FFOLDActionRequest Order)
{
	if (auto* Root = UPrimaryGameLayout::GetPrimaryGameLayout(PC))
		Root->PushWidgetToLayerStack<UFOLDTreatmentScreen>(FOLDTags::LayerMenu, StaticClass(),
			[&](UFOLDTreatmentScreen& Screen) { Screen.Request = Order; });
}

TSharedRef<SWidget> UFOLDTreatmentScreen::RebuildWidget()
{
	Super::RebuildWidget();
	return SAssignNew(Host, SBox);
}

void UFOLDTreatmentScreen::ReleaseSlateResources(bool bReleaseChildren)
{
	Host.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UFOLDTreatmentScreen::NativeOnActivated()
{
	Super::NativeOnActivated();
	Source = Selected(*this);
	Request.RequestID = FGuid::NewGuid();
	Select(Request.Provider.IsExplicitlyNull() ? Cast<AFOLDCharacter>(Request.Hit.GetActor()) : Source.Get());
}

void UFOLDTreatmentScreen::Select(AFOLDCharacter* Target)
{
	if (!Target || !Target->GetEntityInstance()) return DeactivateWidget();
	Request.Hit = FHitResult(Target, nullptr, Target->GetActorLocation(), FVector::UpVector);
	Request.Hit.bBlockingHit = true;
	Request.TargetID = Target->GetEntityInstance()->GetInstanceID();
	const auto Parts = FOLDTreatment::Injuries(*Target);
	Request.Zone = Parts.IsEmpty() ? EFOLDBodyPart::Torso : Parts[0];
	Render();
}

void UFOLDTreatmentScreen::Confirm()
{
	auto* Actor = Source.Get();
	if (!IsActivated() || !Actor || Actor != Selected(*this)) return;
	if (Actor->Actions->Evaluate(Request) != EFOLDActionResult::Success) return Render();
	const auto Order = Request;
	DeactivateWidget();
	Actor->Hero->Submit(Order);
}

void UFOLDTreatmentScreen::Render()
{
	auto* Actor = Source.Get();
	auto* Patient = Cast<AFOLDCharacter>(Request.Hit.GetActor());
	auto* Provider = Cast<AFOLDCharacter>(Request.Provider.Get());
	const auto* Clinic = FOLDTreatment::Clinic(Provider);
	if (!Actor || !Patient || !Host || (!Request.Provider.IsExplicitlyNull() && !Clinic)) return DeactivateWidget();
	FFOLDRetroCanvas C(FVector2D(478,322));
	C.Box(TEXT("Hull"),0,0,478,322,21,21);
	C.Box(TEXT("Well"),15,42,448,75);
	C.Box(TEXT("CRT"),15,121,448,143,14,14);
	auto DrawPatientCard = [&](AFOLDCharacter& Person, int32 X, FString Role)
	{
		C.Box(TEXT("Pocket"),X,52,54,54);
		C.Art(C.Theme->Portrait(Person.CharacterExtension->GetCharacterInstance(),true),X+4,56,46,46);
		C.Text(X+60,53,113,20,Role,9,Gold,true);
		C.Text(X+60,76,113,21,Person.CharacterName(),11);
	};
	DrawPatientCard(Provider ? *Provider : *Actor,24,TEXT("ИСПОЛНИТЕЛЬ"));
	DrawPatientCard(*Patient,270,TEXT("ПАЦИЕНТ"));
	if (Clinic)
	{
		C.Key(409,78,40,22,TEXT("→"),[this]
		{
			const auto* CurrentPatient = Cast<AFOLDCharacter>(Request.Hit.GetActor());
			if (!CurrentPatient) return DeactivateWidget();
			const auto* Party = UFOLDStatics::GetPlayerParty(this);
			if (!Party || !CurrentPatient->GetEntityInstance()) return;
			const auto IDs = Party->GetMembers();
			const int32 Current = IDs.IndexOfByKey(CurrentPatient->GetEntityInstance()->GetInstanceID());
			for (int32 I=1; I<=IDs.Num(); ++I)
			{
				auto* Next = UFOLDStatics::PartyActor(this, IDs[(I+Current)%IDs.Num()]);
				if (Next && !Next->Health->bDead) { Request.ActionTag = {}; return Select(Next); }
			}
		},true,TEXT("Следующий пациент"));
	}
	auto Rows = List();
	auto Add = [&](const FFOLDTargetRule& Rule, EFOLDBodyPart Zone, FString Name)
	{
		if (!Request.ActionTag.IsValid()) { Request.ActionTag = Rule.Action; Request.Zone = Zone; }
		const bool bActive = Request.ActionTag == Rule.Action && Request.Zone == Zone;
		Rows->AddSlot().Padding(1,4)[Action(Line(Name,10,bActive ? Gold : Green,true),
			[this, Zone, Tag=Rule.Action]{ Request.Zone = Zone; Request.ActionTag = Tag; Render(); })];
	};
	for (const auto& Skill : GetDefault<UFOLDTargetSettings>()->Skills)
	{
		if (!Skill.IsMedical() || (Clinic ? !Clinic->Fees.Contains(Skill.Action) : Request.ActionTag != Skill.Action)) continue;
		if (Skill.Operation == EFOLDTargetOperation::FirstAid) Add(Skill, EFOLDBodyPart::Torso, Skill.Title);
		else for (auto Zone : FOLDTreatment::Injuries(*Patient))
		{
			const auto Key = FName(*StaticEnum<EFOLDBodyPart>()->GetNameStringByValue(int64(Zone)));
			const auto* Area = C.Theme->Zones.Find(Key);
			Add(Skill, Zone, Area ? Area->Label : Title(Zone));
		}
	}
	const auto* Skill = UFOLDTargetSettings::Find(Request.ActionTag);
	if (!Skill) return DeactivateWidget();
	C.Put(17,11,25,25,Picture(C.Theme->Texture(Skill->Icon),true,FVector2D::ZeroVector,Gold));
	C.Text(48,9,390,25,Clinic ? TEXT("УСЛУГИ ВРАЧА") : Skill->Title.ToUpper(),12,Gold,true);
	C.Put(220,62,32,32,Picture(C.Theme->Texture(TEXT("Actions.FirstAid")),true,FVector2D::ZeroVector,Green));
	C.Put(34,139,174,111,Rows);
	C.Fill(220,139,1,107,Green*.3f);
	const auto View = Actor->Actions->Preview(Request);
	const bool bReady = View.Result == EFOLDActionResult::Success;
	auto Summary = List();
	Append(Summary,TEXT("Здоровье   ")+HealthText(*Patient),Ivory,10);
	if (Clinic && Clinic->Payment)
		Append(Summary,FString::Printf(TEXT("%s × %d"), *Clinic->Payment->DisplayName.ToString(), Clinic->Fees.FindRef(Skill->Action)),Gold,10);
	else
	{
		const auto Rank = Actor->CharacterExtension->GetCharacterInstance()->ReadStats().Skills.FindRef(Skill->Action);
		Append(Summary,FString::Printf(TEXT("Навык   %d%%"), Rank),Green,10);
		Append(Summary,FString::Printf(TEXT("Попытки   %d / %d"), View.Attempts, Skill->Limit),Gold,10);
	}
	Append(Summary,FString::Printf(TEXT("Успех   %d%%"), View.Chance), Green,10);
	Append(Summary,FString::Printf(TEXT("%d мин  ·  %d ОД"), View.Minutes, View.ActionAP+View.MoveAP),Green,10);
	if (!bReady) Append(Summary,View.Reason,Red,9);
	C.Put(235,133,203,120,Summary);
	C.RedKey(27,278,136,Clinic ? TEXT("ОПЛАТИТЬ") : TEXT("ЛЕЧИТЬ"),[this]{ Confirm(); },bReady);
	C.RedKey(354,278,110,TEXT("ОТМЕНА"),[this]{ DeactivateWidget(); });
	Host->SetContent(C.Finish(this));
}
