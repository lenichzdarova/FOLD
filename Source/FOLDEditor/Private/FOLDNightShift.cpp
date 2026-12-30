#include "FOLDNightShift.h"

#include "Core/FOLDGameplayTags.h"
#include "Dialogue/FOLDDialogueDefinition.h"
#include "FOLDDialogueAuthoring.h"
#include "FOLDSerumHistory.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Story/FOLDStoryDefinition.h"
#include "World/FOLDCommunity.h"

namespace FOLDNightShift
{
	using EKind = EFOLDDialogueKind;
	using EValue = EFOLDValue;
	using EChange = EFOLDChange;

	const FName ReserveStage(TEXT("FindWarden"));
	const FName LostStage(TEXT("NoRecipient"));
	constexpr int32 HostileBelow = -10;

	FGameplayTag Tag(const TCHAR* Name)
	{
		return FGameplayTag::RequestGameplayTag(FName(Name));
	}

	FFOLDPredicate& Require(FFOLDRules& Rules, EValue Source, FGameplayTag Key = {}, bool bNegate = false)
	{
		auto& Group = Rules.Groups.AddDefaulted_GetRef();
		Group.bNegate = bNegate;
		auto& Predicate = Group.Checks.AddDefaulted_GetRef();
		Predicate.Source = Source;
		Predicate.Tag = Key;
		return Predicate;
	}

	void Hostile(FFOLDRules& Rules)
	{
		auto& Check = Require(Rules, EValue::Reputation, FOLDTags::Settlers);
		Check.Comparison = EFOLDCompare::AtMost;
		Check.Threshold = HostileBelow;
	}

	void ConfigureQuest(UFOLDStoryDefinition& Quest)
	{
		Quest.Title = FText::FromString(TEXT("Ночная смена"));
		Quest.Entry = TEXT("FindSerum");
		auto& First = Quest.Nodes.FindOrAdd(Quest.Entry);
		First.Text = FText::FromString(TEXT("Передать врачу одну ампулу сыворотки. Спросить у торговца до шести вечера или заглянуть на склад за воротами."));
		auto& Choice = First.Choices.FindOrAdd(TEXT("Deliver"));
		Choice.Text = FText::FromString(TEXT("Передать лекарство"));
		if (Choice.Condition.Rules.Groups.IsEmpty())
			Require(Choice.Condition.Rules, EValue::Rewarded, FOLDTags::SupplyDelivery);
		First.Redirect = ReserveStage;
		Require(First.RedirectWhen.Rules, EValue::Fact, Tag(TEXT("World.Settlement.DoctorLost")));
		const auto Delivery = Choice;
		auto& Reserve = Quest.Nodes.Add(ReserveStage);
		Reserve.Text = FText::FromString(TEXT("Врач погиб. Отнести одну ампулу смотрителю у ворот. Он отыщет того, кто сможет сделать укол."));
		Reserve.Choices.Add(TEXT("Deliver"), Delivery);
		Reserve.Redirect = LostStage;
		Reserve.RedirectWhen.Rules.Match = EFOLDMatch::Any;
		Require(Reserve.RedirectWhen.Rules, EValue::Fact, Tag(TEXT("World.Settlement.WardenLost")));
		Hostile(Reserve.RedirectWhen.Rules);

		auto& Lost = Quest.Nodes.Add(LostStage);
		Lost.bFailed = true;
		Lost.Text = FText::FromString(TEXT("Поручение сорвалось. Врач погиб, а передать лекарство через смотрителя больше нельзя."));
	}

	// Explicit authoring keys keep identities stable when topics are inserted or moved.
	struct FConversation
	{
		UFOLDDialogueDefinition& Program;
		FText Speaker;
		uint32 Domain;

		FGuid ID(uint32 Key) const { return FGuid(0xf01d0000u + Key, Domain, 0x927c441a, 0xb9ed02a3); }

		FGuid Node(uint32 Key, EKind Kind, FGuid Next = {}, FGuid Alternate = {})
		{
			const auto Guid = ID(Key);
			auto& N = Program.Nodes.Add(Guid);
			N.Kind = Kind;
			N.Next = Next;
			N.Alternate = Alternate;
			return Guid;
		}

		FGuid Say(uint32 Key, const TCHAR* Text)
		{
			const auto Guid = Node(Key, EKind::Speech);
			auto& Line = Program.Nodes.FindChecked(Guid);
			Line.Speaker = Speaker;
			Line.Text = FText::FromString(Text);
			return Guid;
		}

		FFOLDReply& Reply(uint32 Key, FGuid From, const TCHAR* Text, FGuid To, FGuid Original = {})
		{
			auto& Answer = Program.Nodes.FindChecked(From).Replies.AddDefaulted_GetRef();
			Answer.ID = Original.IsValid() ? Original : ID(Key);
			Answer.Next = To;
			Answer.Text = FText::FromString(Text);
			return Answer;
		}

		FFOLDRules& Branch(uint32 Key, FGuid Yes, FGuid No)
		{
			const auto Guid = Node(Key, EKind::Branch, Yes, No);
			return Program.Nodes.FindChecked(Guid).Condition;
		}

		void Ask(uint32 Key, FGuid From, const TCHAR* Text, FGuid Topic)
		{
			const auto Call = Node(Key + 1000, EKind::Call, Topic, From);
			Reply(Key, From, Text, Call);
		}
	};

	FFOLDRuleChange& Action(FFOLDChanges& Changes, EChange Kind, FGameplayTag Key = {}, int32 Amount = 1)
	{
		auto& Change = Changes.Actions.AddDefaulted_GetRef();
		Change.Kind = Kind;
		Change.Tag = Key;
		Change.Amount = Amount;
		return Change;
	}

	void Delivery(FFOLDReply& Reply, UFOLDStoryDefinition& Quest, FName Stage, UFOLDItemDefinition& Pack)
	{
		auto& Active = Require(Reply.Visible, EValue::QuestStage);
		Active.Quest = &Quest;
		Active.Stage = Stage;
		Require(Reply.Available, EValue::Item).Item = &Pack;
		Reply.LockedReason = FText::FromString(TEXT("В рюкзаке нужна одна ампула сыворотки."));
		auto& Effects = Reply.Effects;
		Effects.OncePerCampaign = FOLDTags::SupplyDelivery;
		Action(Effects, EChange::TakeItem).Item = &Pack;
		Action(Effects, EChange::CompleteQuest).Quest = &Quest;
		Action(Effects, EChange::Experience, {}, 150);
		Action(Effects, EChange::Reputation, FOLDTags::Settlers, 10);
		auto& Recovery = Action(Effects, EChange::Schedule, {}, 60);
		Recovery.Delayed.Add.AddTag(FOLDTags::Cleared);
		Recovery.Delayed.KarmaDelta = 5;
	}

	void Doctor(UFOLDDialogueDefinition& Program, UFOLDStoryDefinition& Quest, UFOLDItemDefinition& Pack)
	{
		Program.Nodes.Reset();
		FConversation D{Program, FText::FromString(TEXT("Врач")), 0xd0c70001};
		const auto Later = Tag(TEXT("Dialogue.Supplies.Deferred"));
		const auto No = Tag(TEXT("Dialogue.Supplies.Declined"));
		const auto Asked = Tag(TEXT("Dialogue.Supplies.Asked"));
		const auto End = D.Node(1, EKind::End);
		const auto Back = D.Node(2, EKind::Return);
		const auto Hello = D.Say(10, TEXT("Потише, пожалуйста. Последний только-только уснул. Вы из ночной смены или просто зашли погреться?"));
		const auto Ward = D.Say(11, TEXT("Вчера на промывке лопнул шланг. Слесарь потерял сознание в цистерне. Две сестры с насосной полезли за ним. Под утро всех троих принесли ко мне. Теперь у меня одна койка на троих и пустой ледник."));
		const auto Offer = D.Say(12, TEXT("Нужна одна ампула сыворотки. Раствора хватит на всех троих. Мне от них не отойти. За дыханием надо следить. Принесёте?"));
		const auto Questions = D.Say(13, TEXT("Спрашивайте. Пока закипает вода, есть пара минут."));
		const auto Patients = D.Say(14, TEXT("Сёстры уже спорят, кому достанется койка. А слесарь, Семён, всё лежит и смотрит в потолок."));
		const auto Worst = D.Say(15, TEXT("Семёну хуже всех. Он дольше всех пробыл в цистерне. Пока его вытащили, едва дышал. Сын пришёл с утра, так он его за мастера принял."));
		const auto Family = D.Say(16, TEXT("Они с сыном вдвоём живут. Мальчишка принёс две удочки. Сидит на крыльце, леску распутывает. Говорит, отец обещал после смены взять его на рыбалку."));
		const auto Sources = D.Say(17, TEXT("Торговец вчера предлагал последнюю ампулу. А за воротами на складе должен быть аварийный запас. Здесь в ящике чужие припасы. Возьмёте без спросу — наживёте врагов."));
		const auto Depot = D.Say(18, TEXT("За воротами полчаса пути до склада. Там ищите ящик с лекарствами. Попросите смотрителя пропустить вас от моего имени. Он упрямый, но к разумным доводам прислушивается."));
		const auto Shop = D.Say(19, TEXT("До шести вечера торговец на месте. Ему нужны перевязочные пакеты. За три отдаст одну ампулу. Если опоздаете, загляните после полуночи."));
		const auto Remedy = D.Say(20, TEXT("На ампуле синяя полоска. Сыворотка свяжет то, чем они надышались. От жара у меня и так есть чем лечить, так что обычные лекарства не берите."));
		const auto Payment = D.Say(21, TEXT("Денег у меня нет. Скажу на собрании, кто вытащил нашу смену. Здесь помнят тех, кто пришёл на выручку."));
		const auto Detail = D.Say(22, TEXT("Верно подмечено. Жар начался у всех разом, а в цистерну они спускались по очереди. У мастера уже есть проба промывочной воды. Цистерну опечатали."));
		const auto Decision = D.Say(23, TEXT("Так мне ждать вас с лекарством или искать другого человека?"));
		const auto Deferred = D.Say(24, TEXT("Хорошо. Я пока сменю компрессы. Если решитесь, зайдите ко мне."));
		const auto Refused = D.Say(25, TEXT("Что ж, спасибо, что сказали прямо. Пойду спрошу у ребят с насосной."));
		const auto Reconsider = D.Say(26, TEXT("Вы тогда отказались. Больше никто не вызвался. Если передумали, я всё ещё нуждаюсь в помощи."));
		const auto Resume = D.Say(27, TEXT("Вы просили время подумать. Что решили насчёт сыворотки?"));
		const auto Again = D.Say(28, TEXT("А, это вы спрашивали про ночную смену. Как раз ищу, кого бы послать за лекарством."));
		const auto Active = D.Say(29, TEXT("Как ваши поиски? Мне нужна всего одна ампула. Если что-то забыли, я напомню."));
		const auto Treating = D.Say(30, TEXT("Все трое получили лекарство. Сейчас главное — дать им поспать. Через час будет видно, подействовала ли сыворотка."));
		const auto Recovered = D.Say(31, TEXT("Вот и вы! Слышите, за стеной ругаются? Час назад здесь было так тихо, что страшно вспомнить."));
		const auto News = D.Say(32, TEXT("У всех троих спал жар. Семён узнал сына и первым делом спросил, куда тот подевал наживку. Будут жить. Спасибо вам."));
		const auto Received = D.Say(33, TEXT("Давайте сюда. Шприцы уже наготове. Примерно через час загляните за новостями. И спасибо, что не подвели."));

		Program.Entry = D.ID(40);
		Require(D.Branch(40, D.ID(41), D.ID(42)), EValue::Rewarded, FOLDTags::SupplyDelivery);
		Require(D.Branch(41, Recovered, Treating), EValue::Fact, FOLDTags::Cleared);
		Require(D.Branch(42, Active, D.ID(43)), EValue::QuestStarted).Quest = &Quest;
		Require(D.Branch(43, Reconsider, D.ID(44)), EValue::Memory, No);
		Require(D.Branch(44, Resume, D.ID(45)), EValue::Memory, Later);
		Require(D.Branch(45, Again, Hello), EValue::Memory, Asked);

		Action(D.Reply(100, Hello, TEXT("Что случилось?"), Ward).Effects, EChange::Remember, Asked);
		Action(D.Reply(101, Hello, TEXT("Вам нужна помощь?"), Offer).Effects, EChange::Remember, Asked);
		auto& Simple = D.Reply(102, Hello, TEXT("Я принести. Что надо?"), Offer);
		auto& Low = Require(Simple.Visible, EValue::Intelligence);
		Low.Comparison = EFOLDCompare::AtMost;
		Low.Threshold = 3;
		D.Reply(103, Hello, TEXT("До встречи."), End, GoodbyeID);
		D.Reply(104, Ward, TEXT("Чем я могу помочь?"), Offer);
		D.Ask(105, Ward, TEXT("Кого принесли?"), Patients);
		D.Reply(106, Ward, TEXT("Не буду мешать."), End);
		auto& Accept = D.Reply(107, Offer, TEXT("Беру. Я достану сыворотку."), End, AcceptID);
		Require(Accept.Visible, EValue::QuestStarted, {}, true).Quest = &Quest;
		Action(Accept.Effects, EChange::StartQuest).Quest = &Quest;
		Action(Accept.Effects, EChange::Forget, Later);
		Action(Accept.Effects, EChange::Forget, No);
		D.Ask(108, Offer, TEXT("Сначала несколько вопросов."), Questions);
		D.Ask(109, Offer, TEXT("Где достать лекарство?"), Sources);
		D.Ask(110, Offer, TEXT("Как попасть на склад?"), Depot);
		D.Ask(111, Offer, TEXT("Что я получу?"), Payment);
		D.Reply(112, Offer, TEXT("Поговорим о моём решении."), Decision);
		D.Reply(113, Offer, TEXT("Я подумаю."), Deferred);
		D.Reply(114, Offer, TEXT("Нет. Придётся искать другого."), Refused);
		D.Reply(115, Offer, TEXT("Мне пора."), End);

		D.Ask(120, Questions, TEXT("Расскажите о больных."), Patients);
		D.Ask(121, Questions, TEXT("Что за лекарство?"), Remedy);
		D.Ask(122, Questions, TEXT("Где его достать?"), Sources);
		D.Ask(123, Questions, TEXT("Что я получу?"), Payment);
		D.Ask(124, Questions, TEXT("[Интеллект] Все заболели сразу. Вы проверяли воду?"), Detail);
		Require(Program.Nodes.FindChecked(Questions).Replies.Last().Visible, EValue::Intelligence).Threshold = 6;
		D.Reply(125, Questions, TEXT("Вернёмся к вашей просьбе."), Back);
		D.Ask(126, Patients, TEXT("Кому сейчас хуже всего?"), Worst);
		D.Reply(127, Patients, TEXT("Понятно. Вернёмся назад."), Back);
		D.Ask(128, Worst, TEXT("У него ещё кто-нибудь есть?"), Family);
		D.Reply(129, Worst, TEXT("Вернёмся к остальным."), Back);
		D.Reply(130, Family, TEXT("Надеюсь, они ещё порыбачат."), Back);
		D.Ask(131, Sources, TEXT("Расскажите про склад."), Depot);
		D.Ask(132, Sources, TEXT("А как договориться с торговцем?"), Shop);
		D.Reply(133, Sources, TEXT("С этим разобрались."), Back);
		D.Reply(134, Depot, TEXT("Запомнил. Что ещё?"), Back);
		D.Reply(135, Shop, TEXT("Спасибо за совет."), Back);
		D.Reply(136, Remedy, TEXT("Синяя полоска. Понял."), Back);
		D.Reply(137, Payment, TEXT("Спасибо за честность."), Back);
		D.Reply(138, Detail, TEXT("Хорошо, что успели предупредить остальных."), Back);

		const FFOLDReply Agreement = Program.Nodes.FindChecked(Offer).Replies[0];
		auto& Confirm = D.Reply(140, Decision, TEXT("Ждите меня. Я принесу ампулу."), End);
		Confirm.Visible = Agreement.Visible;
		Confirm.Effects = Agreement.Effects;
		D.Ask(141, Decision, TEXT("Прежде чем решу, уточню ещё кое-что."), Questions);
		D.Reply(142, Decision, TEXT("Я ещё подумаю."), Deferred);
		D.Reply(143, Decision, TEXT("Нет. Не берусь."), Refused);
		for (auto& Pair : Program.Nodes)
			for (auto& R : Pair.Value.Replies)
				if (R.Next == Deferred || R.Next == Refused)
				{
					Action(R.Effects, EChange::Forget, R.Next == Deferred ? No : Later);
					Action(R.Effects, EChange::Remember, R.Next == Deferred ? Later : No);
				}
		D.Reply(144, Deferred, TEXT("Хорошо. До встречи."), End);
		D.Reply(145, Refused, TEXT("Удачи вам."), End);
		D.Reply(146, Reconsider, TEXT("Я передумал. Что нужно принести?"), Offer);
		D.Reply(147, Reconsider, TEXT("Мой ответ не изменился."), End);
		D.Reply(148, Resume, TEXT("Давайте ещё раз обсудим вашу просьбу."), Offer);
		D.Reply(149, Resume, TEXT("Пока ничего."), End);
		D.Reply(150, Again, TEXT("Что принести?"), Offer);
		D.Reply(151, Again, TEXT("Расскажите, что произошло."), Ward);
		D.Reply(152, Again, TEXT("Ещё зайду."), End);

		Delivery(D.Reply(153, Active, TEXT("Вот сыворотка. Держите одну ампулу."), Received, DeliveryID), Quest, Quest.Entry, Pack);
		D.Ask(154, Active, TEXT("Напомните, где её взять."), Sources);
		D.Ask(155, Active, TEXT("Как отличить нужную ампулу?"), Remedy);
		D.Reply(156, Active, TEXT("Я ещё поищу."), End);
		D.Reply(157, Received, TEXT("Зайду позже."), End);
		D.Reply(158, Treating, TEXT("Хорошо, не буду мешать."), End);
		auto& AskNews = D.Reply(159, Recovered, TEXT("Как себя чувствуют больные?"), News, NewsID);
		Require(AskNews.Visible, EValue::Fact, FOLDTags::Cleared);
		D.Reply(160, Recovered, TEXT("Рад, что здесь снова шумно."), End);
		D.Reply(161, News, TEXT("Хорошие новости."), End, ReliefID);
		FOLDDialogue::CreateGraph(Program);
	}

	void Warden(UFOLDDialogueDefinition& Program, UFOLDStoryDefinition& Quest, UFOLDItemDefinition& Pack, UFOLDItemDefinition& Aid)
	{
		FConversation D{Program, FText::FromString(TEXT("Смотритель")), 0x6a4d0002};
		const auto Permit = Tag(TEXT("World.Settlement.DepotPermit"));
		const auto Report = Tag(TEXT("World.Settlement.TheftReported"));
		const auto End = D.Node(1, EKind::End);
		const auto Fight = D.Node(2, EKind::End);
		Program.Nodes.FindChecked(Fight).Exit = EFOLDDialogueExit::Combat;
		const auto Welcome = D.Say(10, TEXT("Я отвечаю за склад и за всё, что отсюда выносят. Вы по какому делу?"));
		const auto Remember = D.Say(11, TEXT("Да помню я, помню. Сказал, что пропущу, значит пропущу. Открывайте сами, руки у меня заняты."));
		const auto Known = D.Say(12, TEXT("Мне рассказали, кто залез в чужой ящик. Людям вы помогли, это я знаю. Но за вашими руками теперь буду следить."));
		const auto Caught = D.Say(13, TEXT("Наши видели, как вы брали чужое из ящика. Думали, мне не скажут? Оружие на землю!"));
		const auto Angry = D.Say(14, TEXT("После всего, что вы здесь натворили, просить меня о чём-то поздно. Уходите!"));
		const auto Refused = D.Say(15, TEXT("Меня за этот склад спросят. Без ключа не пущу. Если вам срочно, сходите к торговцу. Когда я сдавал смену, у него ещё была сыворотка."));
		const auto Granted = D.Say(16, TEXT("Ладно. Сам видел, как их несли. Считайте, что я разрешил. Если ворота закрыты, просто откройте, а за складом я сам присмотрю."));
		const auto Received = D.Say(17, TEXT("Давайте ампулу. На насосной есть фельдшер, я его приведу. Через час узнаем, успели ли мы."));
		const auto Waiting = D.Say(18, TEXT("Лекарство уже у больных. Дадим ему время подействовать."));
		const auto News = D.Say(19, TEXT("С насосной приходили. Все трое поправляются. Семён даже попросил вернуть ему сапоги, собрался на речку."));
		const auto Crime = D.Say(20, TEXT("Про ящик я знаю. Соседи видели, кто там шарил. В другой раз сначала спросите."));

		Program.Entry = D.ID(30);
		Hostile(D.Branch(30, D.ID(31), D.ID(32)));
		Require(D.Branch(31, Caught, Angry), EValue::Fact, Report);
		Require(D.Branch(32, D.ID(33), D.ID(34)), EValue::Fact, Report);
		Require(D.Branch(33, Known, Crime), EValue::Rewarded, FOLDTags::SupplyDelivery);
		Require(D.Branch(34, Remember, Welcome), EValue::Fact, Permit);
		const auto Check = D.ID(35);
		const auto Pass = D.Node(36, EKind::Effect, D.ID(37));
		Action(Program.Nodes.FindChecked(Pass).Effects, EChange::SetFact, Permit);
		const auto Reward = D.Node(37, EKind::Effect, Granted);
		auto& Bonus = Program.Nodes.FindChecked(Reward).Effects;
		Bonus.OncePerCampaign = FOLDTags::CheckpointReward;
		Action(Bonus, EChange::Experience, {}, 75);
		Action(Bonus, EChange::GiveItem).Item = &Aid;
		Require(D.Branch(35, Pass, Refused), EValue::Skill, Tag(TEXT("Character.Skills.Passive.Speech"))).Threshold = 35;
		const auto Result = D.ID(38);
		Require(D.Branch(38, News, Waiting), EValue::Fact, FOLDTags::Cleared);
		const auto Confirmation = D.Say(21, TEXT("Моё слово в силе. Склад за воротами, там полчаса пешком."));
		const auto Help = D.Say(22, TEXT("Знаю, что врача больше нет. Найдёте ампулу — несите мне. Фельдшер на насосной ещё может их спасти."));

		D.Reply(90, Remember, TEXT("Можно ещё на минуту?"), Welcome);
		D.Reply(91, Remember, TEXT("Спасибо. Я пойду."), End);
		D.Reply(92, Known, TEXT("Я вас понял. Есть ещё одно дело."), Welcome);
		D.Reply(93, Known, TEXT("Ладно. До встречи."), End);
		D.Reply(94, Crime, TEXT("Я понял. Можно поговорить?"), Welcome);
		D.Reply(95, Crime, TEXT("Я ухожу."), End);

		Delivery(D.Reply(100, Welcome, TEXT("Врач погиб. Вот ампула для больных."), Received), Quest, ReserveStage, Pack);
		auto& Ask = D.Reply(101, Welcome, TEXT("[Речь 35] Из-за аварии трое слегли. Пропустите за сывороткой, я распишусь за неё."), Check);
		Require(Ask.Visible, EValue::Fact, Permit, true);
		Require(Ask.Visible, EValue::QuestStarted).Quest = &Quest;
		Require(Ask.Visible, EValue::Rewarded, FOLDTags::SupplyDelivery, true);
		auto& Lost = Require(Ask.Visible, EValue::QuestStage, {}, true);
		Lost.Quest = &Quest;
		Lost.Stage = LostStage;
		auto& Rescue = D.Reply(102, Welcome, TEXT("Кто теперь займётся больными?"), Help);
		auto& Stage = Require(Rescue.Visible, EValue::QuestStage);
		Stage.Quest = &Quest;
		Stage.Stage = ReserveStage;
		Require(D.Reply(103, Welcome, TEXT("Вы всё ещё готовы пропустить меня?"), Confirmation).Visible, EValue::Fact, Permit);
		Require(D.Reply(104, Welcome, TEXT("Что слышно о ночной смене?"), Result).Visible, EValue::Rewarded, FOLDTags::SupplyDelivery);
		D.Reply(105, Welcome, TEXT("Отойди от ворот. [Бой]"), Fight);
		D.Reply(106, Welcome, TEXT("Я пойду."), End);
		D.Reply(150, Caught, TEXT("Попробуй отними. [Бой]"), Fight);
		D.Reply(151, Caught, TEXT("Ухожу."), End);
		D.Reply(152, Angry, TEXT("Уже ухожу."), End);
		D.Reply(153, Refused, TEXT("Ладно, поищу другой способ."), End);
		D.Reply(154, Granted, TEXT("Спасибо. Я поспешу."), End);
		D.Reply(155, Received, TEXT("Надеюсь, ещё не поздно."), End);
		D.Reply(156, Waiting, TEXT("Загляну попозже."), End);
		D.Reply(157, News, TEXT("Вот это я и хотел услышать."), End);
		D.Reply(158, Confirmation, TEXT("Благодарю."), End);
		D.Reply(159, Help, TEXT("Вернусь с лекарством."), End);
		FOLDDialogue::CreateGraph(Program);
	}

	void ConfigureKey(UFOLDItemDefinition& Key)
	{
		auto* Access = NewObject<UFOLDKeyFragment>(&Key, NAME_None, RF_Transactional);
		Access->Permission = Tag(TEXT("World.Settlement.DepotPermit"));
		Key.Fragments.Add(Access);
	}

	bool ConfigureResident(UFOLDCharacterDefinition& Type, EResident Role, UFOLDDialogueDefinition* Dialogue)
	{
		auto* Citizen = Cast<UFOLDCommunityFragment>(Type.FindFragment(UFOLDCommunityFragment::StaticClass()));
		if (!Citizen) return false;
		Citizen->ReportedTheftFact = Tag(TEXT("World.Settlement.TheftReported"));
		if (Role == EResident::Merchant) return true;
		auto* Talks = Cast<UFOLDDialogueFragment>(Type.FindFragment(UFOLDDialogueFragment::StaticClass()));
		if (!Talks || Talks->Offers.Num() != 1 || !Dialogue) return false;
		Talks->Offers[0].Dialogue = Dialogue;
		if (Role == EResident::Doctor)
		{
			Citizen->DeathFact = Tag(TEXT("World.Settlement.DoctorLost"));
			return true;
		}
		Citizen->DeathFact = Tag(TEXT("World.Settlement.WardenLost"));
		Citizen->HostileBelow = HostileBelow;
		Citizen->HostileNotice = FText::FromString(TEXT("Смотритель напал. Из-за плохой репутации в поселении с ним не договориться."));
		return true;
	}
}
