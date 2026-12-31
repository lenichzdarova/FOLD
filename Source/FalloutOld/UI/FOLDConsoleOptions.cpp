#include "UI/FOLDCharacterConsole.h"

#include "UI/FOLDStartMenu.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "SaveGame/FOLDSlotStorage.h"
#include "UI/FOLDRetroCharacter.h"
#include "Core/FOLDCampaignSettings.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "World/FOLDWorldState.h"

using namespace FOLDRetro;

void UFOLDCharacterScreen::Options()
{
	if (Page==EPage::Options)
	{
		FCanvasView C(TEXT("Options"));
		const auto& Name = GetDefault<UFOLDCampaignSettings>()->QuickSlotName;
		const auto Reason = GetGameInstance()->GetSubsystem<UPersistentDataSubsystem>()->SaveBlocker(Name);
		C.Key(30,25,158,42,TEXT("СОХРАНИТЬ"),[this]{ Navigate(EPage::Quick); },!Reason,
			Reason ? SlotMessage(Reason.GetValue()) : Name,13);
		C.Key(30,73,158,42,TEXT("ЗАГРУЗИТЬ"),[this]{ Navigate(EPage::Quick); },true,Name,13);
		C.Key(30,121,158,42,TEXT("НАСТРОЙКИ"),[this]{ Navigate(EPage::Preferences); },true,{},13);
		C.Key(30,169,158,42,TEXT("ВЫХОД"),[this]
		{
			UFOLDRetroConfirm::Ask(*this,TEXT("ВЫЙТИ ИЗ ИГРЫ?"),TEXT("Прогресс не сохранится."),
				[Weak=TWeakObjectPtr<UFOLDCharacterScreen>(this)]
				{
					if (Weak.IsValid() && Weak->IsActivated())
						UKismetSystemLibrary::QuitGame(Weak.Get(),Weak->GetOwningPlayer(),EQuitPreference::Quit,false);
				});
		},true,{},13);
		C.Key(30,217,158,42,TEXT("ГОТОВО"),[this]{ Back(); },true,{},13);
		return Display(C);
	}
	FCanvasView C(TEXT("Preferences"));
	C.Text(25,19,280,26,TEXT("НАСТРОЙКИ"),16,Gold,true);
	const TCHAR* Selectors[] = { TEXT("СЛОЖНОСТЬ"),TEXT("БОЙ"),TEXT("НАСИЛИЕ"),TEXT("ПОДСВЕТКА"),TEXT("СУБТИТРЫ"),TEXT("БЕГ") };
	const TCHAR* Sliders[] = { TEXT("Скорость боя"),TEXT("Скорость текста"),TEXT("Общая громкость"),
		TEXT("Музыка"),TEXT("Звуки"),TEXT("Речь"),TEXT("Яркость"),TEXT("Чувствительность мыши") };
	for (int32 I=0; I<UE_ARRAY_COUNT(Selectors); ++I)
		C.Text(34+I%2*137,58+I/2*116,129,20,Selectors[I],10,Gold,true);
	for (int32 I=0; I<UE_ARRAY_COUNT(Sliders); ++I)
		C.Text(316,49+44*I,270,20,Sliders[I],11,Ivory);
	C.Fill(20,47,590,353,FLinearColor(0,0,0,.32f));
	C.Text(24,396,578,26,TEXT("Настройки пока недоступны"),11,Gold,true,HAlign_Center);
	C.RedKey(32,433,165,TEXT("ПО УМОЛЧАНИЮ"),{},false);
	C.RedKey(309,433,140,TEXT("ГОТОВО"),[this]{ Back(); });
	C.RedKey(489,433,134,TEXT("ОТМЕНА"),[this]{ Back(); });
	Display(C);
}

void UFOLDCharacterScreen::Quick()
{
	FCanvasView C(TEXT("Quick"));
	const auto& Name = GetDefault<UFOLDCampaignSettings>()->QuickSlotName;
	const auto* Saves = GetGameInstance()->GetSubsystem<UPersistentDataSubsystem>();
	const auto BlockSave = Saves->SaveBlocker(Name);
	const auto BlockLoad = Saves->LoadBlocker(Name);
	const bool bExists = FOLDSlotStorage::Exists(Name);
	C.Text(40,21,430,29,TEXT("СОХРАНЕНИЕ И ЗАГРУЗКА"),16,Gold,true);
	C.Text(46,82,226,25,TEXT("01   ")+Name,12,Ivory,true);
	C.Text(45,324,232,26,bExists ? TEXT("Ячейка занята") : TEXT("Ячейка пуста"),12,Green,false,HAlign_Center);
	C.Art(TEXT("Depot"),356,70,224,133);
	auto Info = List();
	if (!Message.IsEmpty()) Append(Info,Message,Gold,12);
	if (Customer.IsValid())
	{
		const auto Time = GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>()->GetMinutes();
		Append(Info,TEXT("Сейчас в игре"),Ivory);
		Append(Info,Customer->CharacterName());
		Append(Info,UFOLDStatics::GetMapPackage(*GetWorld()).ToString());
		Append(Info,FString::Printf(TEXT("День %lld   %02d:%02d"),static_cast<long long>(Time/1440+1),int32(Time/60%24),int32(Time%60)));
	}
	if (BlockSave) Append(Info,TEXT("Запись · ")+SlotMessage(BlockSave.GetValue()),Gold);
	if (BlockLoad || bInCombat || !bExists) Append(Info,!bExists ? TEXT("Файл не найден") : bInCombat ?
		TEXT("Загрузка недоступна в бою") : SlotMessage(BlockLoad.GetValue()),Gold);
	C.Put(358,242,219,152,Info);
	C.RedKey(51,436,158,TEXT("СОХРАНИТЬ"),[this]{ AccessSlot(true); },!BlockSave);
	C.RedKey(239,436,158,TEXT("ЗАГРУЗИТЬ"),[this]{ AccessSlot(false); },bExists && !BlockLoad && !bInCombat);
	C.RedKey(450,436,143,TEXT("ОТМЕНА"),[this]{ Back(); });
	Display(C);
}

void UFOLDCharacterScreen::AccessSlot(bool bSave,bool bConfirmed)
{
	if (!IsActivated() || Page!=EPage::Quick) return;
	const FString Name = GetDefault<UFOLDCampaignSettings>()->QuickSlotName;
	if (bSave && !bConfirmed && FOLDSlotStorage::Exists(Name))
	{
		UFOLDRetroConfirm::Ask(*this,TEXT("ПЕРЕЗАПИСАТЬ ИГРУ?"),Name+TEXT(" будет заменена."),
			[Weak=TWeakObjectPtr<UFOLDCharacterScreen>(this),Name]
			{
				if (Weak.IsValid() && GetDefault<UFOLDCampaignSettings>()->QuickSlotName==Name)
					Weak->AccessSlot(true,true);
			});
		return;
	}
	auto* Saves = GetGameInstance()->GetSubsystem<UPersistentDataSubsystem>();
	const auto Result = bSave ? Saves->SaveGame(Name) :
		GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat() ? EFOLDSlotResult::NotReady : Saves->LoadGame(Name);
	Message = SlotMessage(Result);
	Refresh();
}

#if WITH_EDITOR
namespace
{
	FAutoConsoleCommandWithWorldAndArgs RetroSlots(TEXT("FOLD.Retro.PreviewSlots"),
		TEXT("FOLD.Retro.PreviewSlots Save|Load"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args,UWorld* World)
		{
			if (!World || World->WorldType!=EWorldType::PIE || Args.Num()!=1 || !World->GetFirstPlayerController()) return;
			if (Args[0]==TEXT("Save")) UFOLDCharacterScreen::Open(World->GetFirstPlayerController(),EFOLDConsolePage::Save);
			if (Args[0]==TEXT("Load")) UFOLDCharacterScreen::Open(World->GetFirstPlayerController(),EFOLDConsolePage::Load);
		}));
}
#endif

void UFOLDCharacterScreen::PreviewSlots()
{
	const bool bSave = Page==EPage::Save;
	FCanvasView C(bSave ? TEXT("Save") : TEXT("Load"));
	C.Text(40,21,485,28,bSave ? TEXT("СОХРАНЕНИЕ ИГРЫ") : TEXT("ЗАГРУЗКА ИГРЫ"),16,Gold,true);
	auto Rows = PageList();
	for (int32 I=1; I<=10; ++I)
		Rows->AddSlot()[SNew(SBox).HeightOverride(64).HAlign(HAlign_Left)
			[Line(FString::Printf(TEXT("%02d    —"),I),12)]];
	C.Put(48,80,224,320,Rows);
	C.Arrows(304,85,Rows,32);
	C.Art(TEXT("Depot"),356,70,224,133);
	C.Text(359,241,213,28,TEXT("Только предпросмотр"),12);
	C.RedKey(62,436,125,TEXT("ГОТОВО"),{},false);
	C.RedKey(450,436,135,TEXT("ОТМЕНА"),[this]{ Back(); });
	Display(C);
}

void UFOLDCharacterScreen::ChooseAmount(FName Icon, int32 Available, TFunction<void(int32)> Confirm, bool bSplit)
{
	const int32 Max = Available - int32(bSplit);
	if (Max < 1 || !Confirm || Pending.IsValid()) return;
	if (Available == 1) return Confirm(1);
	AmountIcon = Icon;
	AmountStock = Available;
	AmountMax = Max;
	AmountValue = 1;
	AcceptAmount = MoveTemp(Confirm);
	Navigate(EPage::Amount);
}

void UFOLDCharacterScreen::Auxiliary()
{
	const bool bAmount = Page==EPage::Amount;
	FCanvasView C(bAmount ? TEXT("Amount") : TEXT("Timer"));
	C.Text(30,14,206,25,bAmount ? TEXT("КОЛИЧЕСТВО") : TEXT("ТАЙМЕР"),12,Gold,true);
	if (bAmount && AcceptAmount)
	{
		auto Field = SNew(SEditableTextBox).Text(FText::FromString(LexToString(AmountValue))).SelectAllTextWhenFocused(true)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold",20))
			.OnTextChanged_Lambda([this](const FText& Text)
			{
				const FString Value = Text.ToString();
				int64 N = 0;
				AmountValue = !Value.IsEmpty() && Value.Len() <= 10 && Value.IsNumeric()
					&& LexTryParseString(N,*Value) && FString::Printf(TEXT("%lld"),N) == Value
					&& N > 0 && N <= AmountMax ? int32(N) : 0;
			});
		C.Art(AmountIcon,23,46,49,50);
		C.Box(TEXT("Well"),75,62,74,28);
		C.Put(78,64,68,24,Field);
		auto Set = [this,Field](int32 N)
		{
			AmountValue = FMath::Clamp(N,1,AmountMax);
			Field->SetText(FText::FromString(LexToString(AmountValue)));
		};
		C.Key(152,52,22,22,TEXT("+"),[this,Set]{ Set(AmountValue < AmountMax ? AmountValue+1 : AmountMax); });
		C.Key(152,76,22,22,TEXT("−"),[this,Set]{ Set(AmountValue-1); });
		C.Key(182,64,49,25,AmountMax == AmountStock ? TEXT("ВСЕ") : TEXT("МАКС"),[this,Set]{ Set(AmountMax); });
		C.Put(26,99,211,17,SNew(STextBlock).ColorAndOpacity(Gold).Justification(ETextJustify::Center)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular",15))
			.Text_Lambda([this]{ return FText::FromString(AmountValue ?
				FString::Printf(TEXT("Останется %d из %d"),AmountStock-AmountValue,AmountStock) :
				FString::Printf(TEXT("Введите от 1 до %d"),AmountMax)); }));
		C.RedKey(25,117,112,TEXT("ГОТОВО"),[this]
		{
			if (!AcceptAmount || AmountValue <= 0 || AmountValue > AmountMax) return;
			auto Accept = MoveTemp(AcceptAmount);
			const int32 Count = AmountValue;
			if (!Previous.IsEmpty())
			{
				Back();
				if (IsActivated()) Accept(Count);
			}
			else
			{
				// A world pickup must return control before its approach can be cancelled.
				AcceptAmount = Accept;
				Accept(Count);
			}
		});
	}
	else
	{
		C.Number(100,64,TEXT("–––"));
		C.Text(26,101,207,14,TEXT("Изменение недоступно"),9,Gold,true,HAlign_Center);
		C.RedKey(25,117,112,TEXT("ГОТОВО"),{},false);
	}
	C.RedKey(143,117,107,TEXT("ОТМЕНА"),[this]{ Back(); });
	Display(C);
}
