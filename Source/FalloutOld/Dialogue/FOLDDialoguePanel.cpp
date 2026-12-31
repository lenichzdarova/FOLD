#include "Dialogue/FOLDDialoguePanel.h"

#include "UI/FOLDRetroCanvas.h"
#include "Widgets/SBoxPanel.h"

TSharedRef<SWidget> FOLDDialoguePanel::Build(const FFOLDConversationView& View,UTexture2D* Portrait,
	TFunction<void(FFOLDChoiceToken)> Choose,TFunction<void()> Leave,TFunction<void()> Review,const UObject* Owner,TFunction<void()> Treat)
{
	using namespace FOLDRetro;
	FFOLDRetroCanvas C(Portrait ? TEXT("Dialogue") : TEXT("SceneTalk"));
	if (Portrait) C.Put(126,9,388,205,Picture(Portrait));
	C.Scanlines();
	C.Text(137,185,365,22,View.Speaker.ToString(),11,Gold,true);
	auto Speech = List();
	if (!View.Notice.IsEmpty()) Append(Speech,View.Notice.ToString(),Gold,10);
	Append(Speech,View.Line.ToString(),Green,11);
	C.Put(134,228,372,51,Speech);
	auto Answers = List();
	TOptional<FFOLDChoiceToken> Trade;
	for (int32 Index=0; Index<View.Responses.Num(); ++Index)
	{
		const auto& Row = View.Responses[Index];
		if (Row.bOpensTrade && Row.bEnabled && !Trade) Trade = Row.Token;
		auto Copy = SNew(SVerticalBox);
		Copy->AddSlot().AutoHeight()[Line(FString::Printf(TEXT("%d.  %s"),Index+1,*Row.Text.ToString()),
			11,Row.bPreviouslyChosen ? Green*.65f : Green,false,true)];
		if (!Row.bEnabled && !Row.Reason.IsEmpty())
			Copy->AddSlot().AutoHeight()[Line(Row.Reason.ToString(),10,Gold,false,true)];
		Answers->AddSlot().Padding(2,7)[Action(Copy,[Choose,Token=Row.Token]{ if (Choose) Choose(Token); },
			Row.Reason.ToString(),Row.bEnabled)];
	}
	C.Put(126,318,387,126,Answers);
	C.Text(20,318,60,27,TEXT("1 – 9"),11,Green,true,HAlign_Center);
	C.RedKey(22,417,71,TEXT("ЛОГ"),Review,bool(Review));
	C.RedKey(552,317,86,TEXT("ТОРГ"),[Choose,Trade]
	{
		if (Trade && Choose) Choose(Trade.GetValue());
	},Trade.IsSet(),TEXT("Доступно через ответ о торговле"));
	if (Treat) C.Key(546,367,80,25,TEXT("ЛЕЧЕНИЕ"),MoveTemp(Treat));
	C.Button(547,442,83,24,TEXT("ВЫХОД"),Leave,true,TEXT("Завершить разговор · Esc"));
	return C.Finish(Owner);
}
