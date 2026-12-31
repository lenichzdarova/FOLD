#include "UI/FOLDPartyPanel.h"
#include "World/FOLDCommunity.h"

#include "AbilitySystemComponent.h"
#include "Character/FOLDCharacterInstance.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "GameplayActors/FOLDCharacter.h"
#include "InputCoreTypes.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "Rendering/DrawElements.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "UI/FOLDInteractionPopup.h"
#include "UI/FOLDCharacterConsole.h"
#include "Core/FOLDGameplayTags.h"
#include "UI/FOLDRetroTheme.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SViewport.h"

namespace
{
	constexpr float PanelInset = 20.f;
	constexpr float Card = 104.f;
	constexpr float BreakDistance = 84.f;
	constexpr float ControlsHeight = 58.f;

	struct FRow
	{
		FGuid ID;
		float Y;
		bool bLinked;
		bool bLeader;
	};

	struct FColumn
	{
		TArray<FRow, TInlineAllocator<6>> Rows;
		float Height = 0.f;

		explicit FColumn(const UFOLDParty* Party)
		{
			if (!Party) return;
			for (const auto& Group : Party->GetOrder().Groups)
			{
				bool bLinked = false;
				for (FGuid ID : Group.Members)
				{
					if (!Rows.IsEmpty()) Height += bLinked ? 24.f : 40.f;
					Rows.Add(FRow{ID, Height, bLinked, Group.Leader == ID});
					Height += Card;
					bLinked = true;
				}
			}
			if (!Rows.IsEmpty()) Height += ControlsHeight;
		}

		const FRow* Hit(FVector2D Position) const
		{
			if (Position.X < PanelInset || Position.X >= PanelInset + Card) return nullptr;
			return Rows.FindByPredicate([Position](const FRow& Row)
				{ return Position.Y >= Row.Y && Position.Y < Row.Y + Card; });
		}

		int32 Button(FVector2D Position) const
		{
			if (Position.Y < Height-44 || Position.Y >= Height) return INDEX_NONE;
			if (Position.X >= PanelInset+4 && Position.X < PanelInset+48) return 0;
			if (Position.X >= PanelInset+56 && Position.X < PanelInset+100) return 1;
			return INDEX_NONE;
		}
	};

	bool HasInjury(const AFOLDCharacter& Actor)
	{
		const auto* Instance = Actor.CharacterExtension->GetCharacterInstance();
		return Instance && Instance->Snapshot.Conditions.ContainsByPredicate([](const FFOLDConditionState& State)
			{ return State.Type == EFOLDConditionType::Crippled; });
	}

	struct FPartyPainter
	{
		const FGeometry& Geometry;
		FSlateWindowElementList& Canvas;
		const UFOLDRetroTheme& Theme;
		int32 Layer;
		float Offset;

		void Image(FName Key, float X, float Y, FVector2f Size = FVector2f::ZeroVector, float Alpha = 1.f)
		{
			if (auto* Texture = Theme.Texture(Key))
			{
				FSlateBrush Brush;
				Brush.SetResourceObject(Texture);
				Brush.DrawAs = ESlateBrushDrawType::Image;
				if (Size.IsZero()) Size = FVector2f(Theme.PartySizes.FindRef(Key));
				if (Size.X <= 0 || Size.Y <= 0) return;
				const auto Paint = Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2f(PanelInset+X,Y+Offset)));
				FSlateDrawElement::MakeBox(Canvas, ++Layer, Paint, &Brush, ESlateDrawEffect::None, FLinearColor(1,1,1,Alpha));
			}
		}

		void Part(const TCHAR* Name, float X, float Y, float Alpha = 1.f)
		{
			Image(FName(*(FString(TEXT("PartyHUD.")) + Name)), X, Y, FVector2f::ZeroVector, Alpha);
		}

		void Chain(float Y, bool bPull, float Distance)
		{
			const bool bBreak = Distance >= BreakDistance;
			for (float X : {1.f,89.f})
			{
				Part(bPull ? (bBreak ? TEXT("ChainBreak") : TEXT("ChainTaut")) : TEXT("Chain"), X,Y);
				Part(TEXT("Pin"),X+2,Y);
				Part(TEXT("Pin"),X+2,Y+34);
			}
		}

		void Status(const AFOLDCharacter& Actor, float Y)
		{
			TArray<const TCHAR*,TInlineAllocator<6>> Icons;
			if (Actor.Health->bDead) Icons.Add(TEXT("Dead"));
			const auto* Area = Actor.GetWorld()->GetSubsystem<UFOLDCommunity>();
			if (Area && Area->IsStranded(Actor)) Icons.Add(TEXT("Stuck"));
			if (Actor.Combat->Severity(EFOLDConditionType::Unconscious)) Icons.Add(TEXT("Unconscious"));
			if (Actor.Combat->Severity(EFOLDConditionType::Poison)) Icons.Add(TEXT("Poison"));
			if (Actor.Combat->Severity(EFOLDConditionType::Radiation)) Icons.Add(TEXT("Radiation"));
			if (HasInjury(Actor) || Actor.Combat->Severity(EFOLDConditionType::Blind))
				Icons.Add(TEXT("Wound"));
			for (int32 I=0; I<FMath::Min(3, Icons.Num()); ++I)
				Part(I == 2 && Icons.Num() > 3 ? TEXT("More") : Icons[I],79,Y+14+22*I);
		}

		void DrawMember(AFOLDCharacter* Actor, float Y, bool bCombat)
		{
			const auto* Instance = Actor ? Actor->CharacterExtension->GetCharacterInstance() : nullptr;
			const FName Key = Theme.Portrait(Instance, true);
			Image(Key,12,Y+12,FVector2f(80,80));
			Part(TEXT("Frame"),0,Y);
			Part(TEXT("HPWell"),16,Y+92);
			if (!UFOLDStatics::CanLead(Actor)) Part(TEXT("Disabled"),0,Y);
			const auto* ASC = Actor ? Actor->GetAbilitySystemComponent() : nullptr;
			if (!ASC) return;
			const float HP = ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute());
			const float Max = ASC->GetNumericAttribute(UFOLDHealthSet::GetMaxHealthAttribute());
			const float Ratio = Max > 0.f ? FMath::Clamp(HP/Max,0.f,1.f) : 0.f;
			if (Ratio > 0)
			{
				const float End = PanelInset + 19 + 66*Ratio;
				const auto Rect = Geometry.GetLayoutBoundingRect();
				const auto Edge = Geometry.LocalToAbsolute(FVector2D(End,Y+Offset));
				Canvas.PushClip(FSlateClippingZone(FSlateRect(Rect.Left,Rect.Top,Edge.X,Rect.Bottom)));
				Part(Ratio < .25f ? TEXT("Critical") : Ratio < .6f ? TEXT("Hurt") : TEXT("Health"),19,Y+94);
				Canvas.PopClip();
			}
			if (bCombat)
			{
				Part(TEXT("APWell"),104,Y+9);
				const float AP = ASC->GetNumericAttribute(UFOLDActionPointSet::GetCurrentPointsAttribute());
				const float Limit = ASC->GetNumericAttribute(UFOLDActionPointSet::GetMaxPointsAttribute());
				for (int32 I=0; I<10; ++I)
					Part(Limit > 0.f && (I+1)*Limit <= 10*AP ? TEXT("APOn") : TEXT("APOff"),107,Y+13+8*I);
			}
			Status(*Actor,Y);
		}
	};
	class SFOLDPartyColumn final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SFOLDPartyColumn) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, APlayerController* Owner)
		{
			PC = Owner;
			Theme = UFOLDRetroTheme::Get();
			SetClipping(EWidgetClipping::ClipToBounds);
			SetCanTick(false);
			ForceVolatile(true);
		}

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			return FVector2D(UFOLDPartyPanel::DesignWidth, 900);
		}

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
			FSlateWindowElementList& Canvas, int32 Layer, const FWidgetStyle&, bool) const override
		{
			auto* Team = Party();
			if (!Team || !Theme.IsValid()) return Layer;
			const FColumn Layout(Team);
			const auto& Order = Team->GetOrder();
			auto* Combat = PC->GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
			const auto* Choice = PC->FindComponentByClass<UFOLDSelectionComponent>();
			const bool bCombat = InCombat();
			const bool bPreview = bDragging && Revision == Team->GetRevision() && !bCombat;
			const float Shift = Base(G, Layout);
			FPartyPainter P{G,Canvas,*Theme.Get(),Layer,Shift};
			const FRow* Target = Layout.Hit(Pointer);
			const float Pull = FMath::Max(0.f, float(Pointer.X-Start.X));
			const bool bBreak = bPreview && Pull >= BreakDistance;
			FGuid Previous;
			for (const auto& Row : Layout.Rows)
			{
				auto* Actor = UFOLDStatics::PartyActor(PC.Get(), Row.ID);
				const float Y = Row.Y;
				P.DrawMember(Actor,Y,bCombat);
				if (Row.bLinked) P.Chain(Y-34,bPreview && (Pressed == Previous || Pressed == Row.ID),Pull);
				if (Row.bLeader) P.Part(TEXT("Leader"),-5,Y+11);
				if (Actor && Choice && Choice->GetSelected() == Actor) P.Part(TEXT("Selected"),-4,Y-4);
				if (Actor && Combat && Combat->GetActive() == Actor) P.Part(TEXT("Turn"),119,Y+38);
				if (Target == &Row && !bPreview && IsHovered()) P.Part(TEXT("Hover"),-4,Y-4);
				if (bPreview && !bBreak && Target == &Row && Row.ID != Pressed)
				{
					P.Part(TEXT("DropTarget"),-4,Y-4);
					P.Part(TEXT("Insert"),-4,Y+(Pointer.Y > Y+Card/2 ? Card : 0)-5);
				}
				if (bPreview && Row.ID == Pressed)
				{
					for (float X=100; X<100+FMath::Min(Pull,34.f); X+=11) P.Part(TEXT("Link"),X,Y+43);
					if (bBreak) P.Part(TEXT("ChainBreak"),126,Y+30);
					else if (!Target) P.Part(TEXT("Blocked"),-4,Y-4);
				}
				Previous = Row.ID;
			}
			const auto* Active = Order.Find(Order.Active);
			for (int32 I=0; I<2; ++I)
			{
				const bool bDisabled = bCombat || !Active || (I == 0 && Layout.Rows.Num() < 2);
				const float X = 4+I*52, Y = Layout.Height-44;
				const bool bHover = IsHovered() && Layout.Button(Pointer) == I;
				P.Part(bDisabled ? TEXT("ButtonDisabled") : PressedButton == I ? TEXT("ButtonDown")
					: bHover ? TEXT("ButtonHover") : TEXT("Button"),X,Y);
				const TCHAR* Shapes[] = { TEXT("Wedge"),TEXT("Column"),TEXT("Line"),TEXT("Spread") };
				const auto* Icon = I == 0 ? (Order.Groups.Num() == 1 ? TEXT("Split") : TEXT("Join"))
					: Shapes[Active ? int32(Active->Formation) : 0];
				P.Part(Icon,X+8,Y+8,bDisabled ? .45f : 1.f);
			}
			return P.Layer;
		}

		virtual bool SupportsKeyboardFocus() const override { return true; }
		virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent& E) override
		{
			if (E.GetKey() != EKeys::Escape || !HasMouseCapture()) return FReply::Unhandled();
			ResetDrag();
			return ReleasePointer();
		}

		virtual void OnMouseCaptureLost(const FCaptureLostEvent& Event) override
		{
			ResetDrag();
			SLeafWidget::OnMouseCaptureLost(Event);
		}

		virtual FReply OnMouseWheel(const FGeometry& G, const FPointerEvent& E) override
		{
			const auto Height = FColumn(Party()).Height;
			if (Height <= G.GetLocalSize().Y) return FReply::Unhandled();
			Scroll = FMath::Clamp(Scroll-48.f*E.GetWheelDelta(),0.f,MaxScroll(G,Height));
			return FReply::Handled();
		}

		virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override
		{
			const auto* Team = Party();
			if (!Team) return FReply::Unhandled();
			const FColumn Layout(Team);
			const auto Local = G.AbsoluteToLocal(E.GetScreenSpacePosition());
			Pointer = Local - FVector2D(0,Base(G,Layout));
			if (!HasMouseCapture())
			{
				UpdateHint(Layout, *Team);
				return FReply::Unhandled();
			}
			if (Team->GetRevision() != Revision || !Allowed())
			{
				ResetDrag();
				return ReleasePointer();
			}
			if (Pressed.IsValid() && (Pointer-Start).SizeSquared() >= 64.)
			{
				bDragging = true;
				const float Step = Local.Y < 24 ? -12.f : Local.Y > G.GetLocalSize().Y-24 ? 12.f : 0.f;
				Scroll = FMath::Clamp(Scroll+Step,0.f,MaxScroll(G,Layout.Height));
			}
			return FReply::Handled();
		}

		virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override
		{
			auto* Team = Party();
			if (!Team) return FReply::Unhandled();
			const FColumn Layout(Team);
			Start = Pointer = G.AbsoluteToLocal(E.GetScreenSpacePosition()) - FVector2D(0,Base(G,Layout));
			const FRow* Row = Layout.Hit(Start);
			const int32 Button = Layout.Button(Start);
			if (!Row && Button == INDEX_NONE) return FReply::Unhandled();
			if (auto* Aim = PC.IsValid() ? PC->FindComponentByClass<UFOLDInteractionPresenter>() : nullptr)
			{
				if (Aim->Aimed().ActionTag == FOLDTags::Give)
				{
					if (E.GetEffectingButton() == EKeys::RightMouseButton) Aim->StopAiming();
					else if (Row && E.GetEffectingButton() == EKeys::LeftMouseButton) Aim->ChooseRecipient(Row->ID);
					return FReply::Handled();
				}
			}
			if (!Allowed()) return FReply::Handled();
			if (E.GetEffectingButton() == EKeys::RightMouseButton && Row) OpenMenu(*Team,Row->ID,E.GetScreenSpacePosition());
			if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Handled();
			Revision = Team->GetRevision();
			Pressed = Row ? Row->ID : FGuid();
			PressedButton = Button;
			bDragging = false;
			return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this),EFocusCause::Mouse);
		}

		virtual FReply OnMouseButtonDoubleClick(const FGeometry& G, const FPointerEvent& E) override
		{
			if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
			const FColumn Layout(Party());
			auto Pos = G.AbsoluteToLocal(E.GetScreenSpacePosition()) - FVector2D(0,Base(G,Layout));
			const auto* Row = Layout.Hit(Pos);
			if (!Row) return FReply::Unhandled();
			if (PC.IsValid() && Allowed())
				if (auto* Local = PC->FindComponentByClass<UFOLDSelectionComponent>()) Local->FocusMember(Row->ID);
			return FReply::Handled();
		}

		virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override
		{
			if (!HasMouseCapture() || E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
			auto* Team = Party();
			if (Team && Revision == Team->GetRevision() && Allowed())
			{
				const FColumn Layout(Team);
				Pointer = G.AbsoluteToLocal(E.GetScreenSpacePosition()) - FVector2D(0,Base(G,Layout));
				const FRow* Destination = Layout.Hit(Pointer);
				if (bDragging)
				{
					if (Pointer.X-Start.X >= BreakDistance) Team->Detach(Pressed);
					else if (Destination) Team->Insert(Pressed,Destination->ID,Pointer.Y > Destination->Y + Card/2);
				}
				else if (Destination && Destination->ID == Pressed)
				{
					if (auto* Choice = PC->FindComponentByClass<UFOLDSelectionComponent>())
						Choice->SelectMember(UFOLDStatics::PartyActor(PC.Get(),Pressed));
				}
				else if (PressedButton != INDEX_NONE && Layout.Button(Pointer) == PressedButton)
				{
					if (PressedButton == 0) Team->ToggleLinks();
					else if (const auto* Group = Team->GetOrder().Find(Team->GetOrder().Active))
						Team->SetFormation(EFOLDFormation((int32(Group->Formation)+1)%4));
				}
			}
			ResetDrag();
			return ReleasePointer();
		}

	private:
		FReply ReleasePointer() const
		{
			FReply Reply = FReply::Handled().ReleaseMouseCapture();
			// A modal opened during the drag can already own focus.
			if (HasKeyboardFocus() && PC.IsValid())
			{
				auto* World = PC->GetWorld();
				auto* View = World ? World->GetGameViewport() : nullptr;
				if (auto Widget = View ? View->GetGameViewportWidget() : nullptr)
					Reply.SetUserFocus(Widget.ToSharedRef(), EFocusCause::Mouse);
			}
			return Reply;
		}

		UFOLDParty* Party() const { return PC.IsValid() ? UFOLDStatics::GetPlayerParty(PC.Get()) : nullptr; }
		bool InCombat() const
		{
			const auto* Modes = PC->GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
			return !Modes || Modes->IsInCombat() || Modes->IsChangingMode();
		}

		bool Allowed() const
		{
			const auto* Local = PC.IsValid() ? PC->FindComponentByClass<UFOLDSelectionComponent>() : nullptr;
			return Local && Local->CanChangeOrder();
		}

		enum class ECommand : uint8 { Select, Sheet, Detach, Join, Unite };

		void OpenMenu(UFOLDParty& Team, FGuid ID, FVector2D Screen)
		{
			const auto& Order = Team.GetOrder();
			const auto* Group = Order.Find(ID);
			const auto* Target = Order.Find(Order.Active);
			auto* Root = UPrimaryGameLayout::GetPrimaryGameLayout(PC.Get());
			if (!Root || !Group || !Target) return;
			TArray<FText> Labels;
			TArray<ECommand> Operations;
			auto Add = [&](ECommand Command, const TCHAR* Label)
			{
				Labels.Add(FText::FromString(Label));
				Operations.Add(Command);
			};
			if (UFOLDStatics::CanLead(UFOLDStatics::PartyActor(PC.Get(),ID)))
			{
				if (Order.Active != ID) Add(ECommand::Select,TEXT("Выбрать"));
				Add(ECommand::Sheet,TEXT("Персонаж"));
			}
			if (Group->Members.Num() > 1) Add(ECommand::Detach,TEXT("Отделить"));
			if (Group != Target) Add(ECommand::Join,TEXT("В активную группу"));
			if (Order.Groups.Num() > 1 && (Group == Target || Group->Members.Num()>1 || Order.Groups.Num()>2))
				Add(ECommand::Unite,TEXT("Объединить всех"));
			if (Labels.IsEmpty()) return;
			auto Callback = UFOLDInteractionPopup::FOnChoice::CreateSP(this,&SFOLDPartyColumn::Execute,
				ID,Team.GetRevision(),Operations);
			Root->PushWidgetToLayerStack<UFOLDInteractionPopup>(FOLDTags::LayerGameMenu,
				UFOLDInteractionPopup::StaticClass(),[&Labels, Callback, Screen](UFOLDInteractionPopup& Popup)
				{
					Popup.Configure(MoveTemp(Labels),Callback,{},Screen);
				});
		}

		void Execute(int32 Index, FGuid ID, uint64 Version, TArray<ECommand> Operations)
		{
			auto* Team = Party();
			if (!Team || Team->GetRevision() != Version || !Operations.IsValidIndex(Index) || !Allowed()) return;
			const auto& Order = Team->GetOrder();
			const auto* Target = Order.Find(Order.Active);
			switch (Operations[Index])
			{
			case ECommand::Detach: Team->Detach(ID); break;
			case ECommand::Join:
				if (Target) Team->Insert(ID,Target->Members.Last(),true);
				break;
			case ECommand::Unite: Team->ToggleLinks(); break;
			case ECommand::Select:
			case ECommand::Sheet:
				if (auto* Choice = PC->FindComponentByClass<UFOLDSelectionComponent>())
					if (Choice->SelectMember(UFOLDStatics::PartyActor(PC.Get(),ID)) && Operations[Index] == ECommand::Sheet)
						UFOLDCharacterScreen::Open(PC.Get(),EFOLDConsolePage::Sheet);
				break;
			}
		}

		static float MaxScroll(const FGeometry& G, float H)
		{
			return FMath::Max(0.f,H+10.f-float(G.GetLocalSize().Y));
		}

		float Base(const FGeometry& G, const FColumn& Layout) const
		{
			return FMath::Max(5.f,float(G.GetLocalSize().Y-Layout.Height)*.5f)
				- FMath::Min(Scroll,MaxScroll(G,Layout.Height));
		}

		void ResetDrag()
		{
			bDragging = false;
			Pressed.Invalidate();
			PressedButton = INDEX_NONE;
		}

		void UpdateHint(const FColumn& Layout, const UFOLDParty& Team)
		{
			FString Hint;
			if (const auto* Row = Layout.Hit(Pointer))
			{
				auto* Actor = UFOLDStatics::PartyActor(PC.Get(),Row->ID);
				const auto* ASC = Actor ? Actor->GetAbilitySystemComponent() : nullptr;
				if (ASC)
				{
					Hint = FString::Printf(TEXT("%s   ОЗ %.0f/%.0f   ОД %.0f/%.0f"),*Actor->CharacterName(),
						ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute()),
						ASC->GetNumericAttribute(UFOLDHealthSet::GetMaxHealthAttribute()),
						ASC->GetNumericAttribute(UFOLDActionPointSet::GetCurrentPointsAttribute()),
						ASC->GetNumericAttribute(UFOLDActionPointSet::GetMaxPointsAttribute()));
					const auto* Area = Actor->GetWorld()->GetSubsystem<UFOLDCommunity>();
					if (Area && Area->IsStranded(*Actor)) Hint += TEXT(" · нет прохода к месту в строю");
					if (Actor->Health->bDead) Hint += TEXT(" · погиб");
					if (Actor->Combat->Severity(EFOLDConditionType::Unconscious)) Hint += TEXT(" · без сознания");
					if (Actor->Combat->Severity(EFOLDConditionType::Poison)) Hint += TEXT(" · отравление");
					if (Actor->Combat->Severity(EFOLDConditionType::Radiation)) Hint += TEXT(" · облучение");
					if (Actor->Combat->Severity(EFOLDConditionType::Blind)) Hint += TEXT(" · слепота");
					if (HasInjury(*Actor)) Hint += TEXT(" · травма");
				}
			}
			else if (Layout.Button(Pointer) != INDEX_NONE)
			{
				if (InCombat()) Hint = TEXT("В бою нельзя изменять группы и построения");
				else if (Layout.Button(Pointer) == 1) Hint = TEXT("Сменить построение");
				else if (Layout.Rows.Num() < 2) Hint = TEXT("В отряде один персонаж");
				else Hint = Team.GetOrder().Groups.Num() == 1 ? TEXT("Разделить отряд (G)") : TEXT("Объединить отряд (G)");
			}
			if (Hint != LastHint)
			{
				LastHint = Hint;
				SetToolTipText(FText::FromString(Hint));
			}
		}

		TWeakObjectPtr<APlayerController> PC;
		TWeakObjectPtr<UFOLDRetroTheme> Theme;
		FString LastHint;
		FVector2D Start = FVector2D::ZeroVector;
		FVector2D Pointer = FVector2D::ZeroVector;
		FGuid Pressed;
		uint64 Revision = 0;
		int32 PressedButton = INDEX_NONE;
		bool bDragging = false;
		float Scroll = 0.f;
	};
}

TSharedRef<SWidget> UFOLDPartyPanel::RebuildWidget()
{
	Super::RebuildWidget();
	return SNew(SFOLDPartyColumn,GetOwningPlayer());
}
