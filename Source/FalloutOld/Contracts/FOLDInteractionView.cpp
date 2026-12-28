#include "Contracts/FOLDInteractionView.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IFOLDInteractionView* IFOLDInteractionView::Find(const UWorld* World)
{
	auto* Controller = World ? World->GetFirstPlayerController() : nullptr;
	return IsValid(Controller) && Controller->IsLocalController() ? Cast<IFOLDInteractionView>(Controller) : nullptr;
}

bool IFOLDInteractionView::BlocksCommands(const UWorld* World)
{
	auto* View = Find(World);
	return View && View->IsInteractionBlocked();
}
