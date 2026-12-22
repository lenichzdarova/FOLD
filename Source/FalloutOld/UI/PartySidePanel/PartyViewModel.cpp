// Fill out your copyright notice in the Description page of Project Settings.


#include "FalloutOld/UI/PartySidePanel/PartyViewModel.h"

void UPartyViewModel::SetPlayerParty(UPlayerParty* PlayerParty)
{
	if (!IsValid(PlayerParty)) return;
	if (Party.IsValid()) Party->Changed.Remove(DelegateHandle);
	Party = PlayerParty;
	DelegateHandle = Party->Changed.AddUObject(this, &UPartyViewModel::OnPlayerPartyUpdate);
	OnPlayerPartyUpdate();	
}

void UPartyViewModel::BeginDestroy()
{
	UObject::BeginDestroy();
	if (DelegateHandle.IsValid())
	{
		if (Party.IsValid())
		{
			Party->Changed.Remove(DelegateHandle);	
		}		
	}	
}

void UPartyViewModel::OnPlayerPartyUpdate()
{
	CharactersID.Reset();
	if (Party.IsValid())
	{
		for (FGuid ID : Party->GetMembers()) CharactersID.Add(ID.ToString());
	}
	OnPlayerPartyUpdated.Broadcast();
}
