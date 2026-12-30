#include "Core/Misc/FOLDParty.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace
{
	// Freeze the exploration order in place. Turn ownership never writes to the roster.
	bool IsFrozen(const UFOLDParty& Party)
	{
		const auto* Instance = Party.GetTypedOuter<UGameInstance>();
		const auto* World = Instance ? Instance->GetWorld() : nullptr;
		const auto* Modes = World ? World->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr;
		return Modes && (Modes->IsInCombat() || Modes->IsApplyingMode());
	}
}

int32 FFOLDPartyOrder::Index(FGuid ID) const
{
	return Groups.IndexOfByPredicate([ID](const FFOLDSubgroup& Group) { return Group.Members.Contains(ID); });
}

const FFOLDSubgroup* FFOLDPartyOrder::Find(FGuid ID) const
{
	const int32 I = Index(ID);
	return Groups.IsValidIndex(I) ? &Groups[I] : nullptr;
}

TArray<FGuid> FFOLDPartyOrder::Portraits() const
{
	TArray<FGuid> IDs;
	for (const auto& Group : Groups) IDs.Append(Group.Members);
	return IDs;
}

bool FFOLDPartyOrder::Matches(const TArray<FGuid>& Roster) const
{
	TSet<FGuid> Seen;
	bool bActiveFound = false;
	for (const auto& Group : Groups)
	{
		if (Group.Members.IsEmpty() || Group.Formation > EFOLDFormation::Spread) return false;
		if (Group.Leader.IsValid() && !Group.Members.Contains(Group.Leader)) return false;
		if (Group.Leader.IsValid() && Group.Leader == Active) bActiveFound = true;
		for (FGuid ID : Group.Members)
		{
			if (!ID.IsValid() || !Roster.Contains(ID) || Seen.Contains(ID)) return false;
			Seen.Add(ID);
		}
	}
	return Seen.Num() == Roster.Num() && (bActiveFound || (!Active.IsValid() &&
		!Groups.ContainsByPredicate([](const FFOLDSubgroup& Group) { return Group.Leader.IsValid(); })));
}

bool FFOLDPartyOrder::HasValidLeaders(const TSet<FGuid>& Blocked) const
{
	for (const auto& Group : Groups)
	{
		const bool bCanLead = Group.Members.ContainsByPredicate([&Blocked](FGuid ID) { return !Blocked.Contains(ID); });
		if (bCanLead != Group.Leader.IsValid() || Blocked.Contains(Group.Leader)) return false;
	}
	return true;
}

bool UFOLDParty::RestoreOrder(const FFOLDPartyOrder& Saved, TSet<FGuid> Blocked)
{
	if (!Saved.Matches(Members) || !Saved.HasValidLeaders(Blocked)) return false;
	Unavailable = MoveTemp(Blocked);
	Publish(Saved,true);
	return true;
}

void UFOLDParty::Publish(FFOLDPartyOrder Next, bool bForce)
{
	Next.Groups.RemoveAll([](const FFOLDSubgroup& Group) { return Group.Members.IsEmpty(); });
	for (auto& Group : Next.Groups)
	{
		if (Available(Next.Active) && Group.Members.Contains(Next.Active)) Group.Leader = Next.Active;
		if (!Group.Members.Contains(Group.Leader) || !Available(Group.Leader))
		{
			const auto* First = Group.Members.FindByPredicate([this](FGuid ID) { return Available(ID); });
			Group.Leader = First ? *First : FGuid();
		}
	}
	if (!Available(Next.Active) || !Members.Contains(Next.Active))
	{
		const auto* Previous = Order.Find(Order.Active);
		const auto* SameGroup = Previous ? Previous->Members.FindByPredicate([this](FGuid ID)
			{ return Members.Contains(ID) && Available(ID); }) : nullptr;
		const auto* Replacement = SameGroup ? Next.Find(*SameGroup) :
			Next.Groups.FindByPredicate([](const FFOLDSubgroup& Group) { return Group.Leader.IsValid(); });
		Next.Active = Replacement ? Replacement->Leader : FGuid();
	}
	if (!bForce && Order == Next) return;
	check(Next.Matches(Members));
	Order = MoveTemp(Next);
	++Revision;
	Changed.Broadcast();
}

void UFOLDParty::BindPlayer(FGuid ID)
{
	if (!ID.IsValid() || PlayerID == ID) return;
	Members.Remove(PlayerID);
	Members.Remove(ID);
	PlayerID = ID;
	Members.Insert(ID, 0);
	Unavailable.Reset();
	FFOLDPartyOrder Next;
	Next.Groups.AddDefaulted_GetRef().Members = Members;
	Next.Active = ID;
	Publish(MoveTemp(Next), true);
}

bool UFOLDParty::CanChangeCompanion(FGuid ID, bool bRecruit, int32 Limit) const
{
	if (!PlayerID.IsValid() || !ID.IsValid() || ID == PlayerID) return false;
	if (bRecruit) return !Members.Contains(ID) && Members.Num() - 1 < Limit;
	return Members.Contains(ID);
}

void UFOLDParty::AddMember(FGuid ID)
{
	if (!ID.IsValid() || Members.Contains(ID)) return;
	Members.Add(ID);
	auto Next = Order;
	if (Next.Groups.IsEmpty()) Next.Groups.AddDefaulted();
	Next.Groups[FMath::Max(Next.Index(Next.Active), 0)].Members.Add(ID);
	Publish(MoveTemp(Next));
}

void UFOLDParty::RemoveMember(FGuid ID)
{
	if (ID == PlayerID || !Members.Remove(ID)) return;
	Unavailable.Remove(ID);
	auto Next = Order;
	Next.Groups[Next.Index(ID)].Members.Remove(ID);
	Publish(MoveTemp(Next));
}

void UFOLDParty::UpdateUnavailable(TSet<FGuid> Blocked)
{
	if (Unavailable.Includes(Blocked) && Blocked.Includes(Unavailable)) return;
	Unavailable = MoveTemp(Blocked);
	Publish(Order, true);
}

bool UFOLDParty::Select(FGuid ID)
{
	if (IsFrozen(*this)) return false;
	if (!Available(ID) || !Members.Contains(ID)) return false;
	auto Next = Order;
	Next.Active = ID;
	Publish(MoveTemp(Next));
	return Order.Active == ID;
}

bool UFOLDParty::Detach(FGuid ID)
{
	if (IsFrozen(*this)) return false;
	const int32 From = Order.Index(ID);
	if (From == INDEX_NONE || Order.Groups[From].Members.Num() == 1) return false;
	auto Next = Order;
	Next.Groups[From].Members.Remove(ID);
	auto& Solo = Next.Groups.AddDefaulted_GetRef();
	Solo.Members.Add(ID);
	Solo.Formation = Order.Groups[From].Formation;
	Publish(MoveTemp(Next));
	return true;
}

bool UFOLDParty::Insert(FGuid ID, FGuid Target, bool bAfter)
{
	if (IsFrozen(*this)) return false;
	const int32 From = Order.Index(ID);
	const int32 To = Order.Index(Target);
	if (ID == Target || From == INDEX_NONE || To == INDEX_NONE) return false;
	auto Next = Order;
	Next.Groups[From].Members.Remove(ID);
	auto& Dest = Next.Groups[To].Members;
	Dest.Insert(ID, Dest.IndexOfByKey(Target) + int32(bAfter));
	Publish(MoveTemp(Next));
	return true;
}

bool UFOLDParty::ToggleLinks()
{
	if (IsFrozen(*this)) return false;
	const auto* Current = Order.Find(Order.Active);
	if (!Current || Members.Num() < 2) return false;
	FFOLDPartyOrder Next;
	Next.Active = Order.Active;
	if (Order.Groups.Num() == 1)
	{
		for (FGuid ID : Current->Members)
		{
			auto& Solo = Next.Groups.AddDefaulted_GetRef();
			Solo.Members.Add(ID);
			Solo.Formation = Current->Formation;
		}
	}
	else
	{
		auto& Together = Next.Groups.AddDefaulted_GetRef();
		Together.Members = Order.Portraits();
		Together.Formation = Current->Formation;
	}
	Publish(MoveTemp(Next));
	return true;
}

bool UFOLDParty::SetFormation(EFOLDFormation Formation)
{
	if (IsFrozen(*this)) return false;
	const int32 I = Order.Index(Order.Active);
	if (I == INDEX_NONE || Formation > EFOLDFormation::Spread) return false;
	auto Next = Order;
	Next.Groups[I].Formation = Formation;
	Publish(MoveTemp(Next));
	return true;
}
