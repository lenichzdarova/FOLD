#include "Core/FOLDGameplayTags.h"

namespace FOLDTags
{
	UE_DEFINE_GAMEPLAY_TAG(Talk, "Interaction.Type.Talk");
	UE_DEFINE_GAMEPLAY_TAG(Attack, "GameplayAbilities.Ability.Attack");
	UE_DEFINE_GAMEPLAY_TAG(MoveToLocation, "GameplayAbilities.Ability.MoveToLocation");
	UE_DEFINE_GAMEPLAY_TAG(Interact, "GameplayAbilities.Ability.Interact");
	UE_DEFINE_GAMEPLAY_TAG(Player, "Actors.Player");
	UE_DEFINE_GAMEPLAY_TAG(Use, "Interaction.Type.Use");
	UE_DEFINE_GAMEPLAY_TAG(Inspect, "Interaction.Type.Inspect");
	UE_DEFINE_GAMEPLAY_TAG(OpenDoor, "Interaction.Type.OpenDoor");
	UE_DEFINE_GAMEPLAY_TAG(CloseDoor, "Interaction.Type.CloseDoor");
	UE_DEFINE_GAMEPLAY_TAG(Spawned, "InitState.Spawned");
	UE_DEFINE_GAMEPLAY_TAG(DataAvailable, "InitState.DataAvailable");
	UE_DEFINE_GAMEPLAY_TAG(DataInitialized, "InitState.DataInitialized");
	UE_DEFINE_GAMEPLAY_TAG(GameplayReady, "InitState.GameplayReady");
	UE_DEFINE_GAMEPLAY_TAG(Dead, "State.Character.Dead");
	UE_DEFINE_GAMEPLAY_TAG(CostAP, "Ability.Failure.ActionPoints");
	UE_DEFINE_GAMEPLAY_TAG(CostItem, "Ability.Failure.Item");
	UE_DEFINE_GAMEPLAY_TAG(CostAmmo, "Ability.Failure.Ammo");
	UE_DEFINE_GAMEPLAY_TAG(Damage, "Data.Damage");
	UE_DEFINE_GAMEPLAY_TAG(Healing, "Data.Healing");

	UE_DEFINE_GAMEPLAY_TAG(ExperienceReady, "Message.Experience.Ready");
	UE_DEFINE_GAMEPLAY_TAG(ModeExploration, "State.Mode.Exploration");
	UE_DEFINE_GAMEPLAY_TAG(ModeCombat, "State.Mode.Combat");
	UE_DEFINE_GAMEPLAY_TAG(InputToggleCombat, "Input.ToggleCombat");
	UE_DEFINE_GAMEPLAY_TAG(InputCursorAction, "Input.CursorAction");
	UE_DEFINE_GAMEPLAY_TAG(InputCursorContext, "Input.CursorContext");
	UE_DEFINE_GAMEPLAY_TAG(InputCancel, "Input.Cancel");
	UE_DEFINE_GAMEPLAY_TAG(InputCameraMove, "Input.CameraMove");
	UE_DEFINE_GAMEPLAY_TAG(InputCameraRotate, "Input.CameraRotate");
	UE_DEFINE_GAMEPLAY_TAG(DefaultCursor, "Interaction.Type.Default");

	const TArray<FGameplayTag>& InitChain()
	{
		static const TArray<FGameplayTag> States{Spawned, DataAvailable, DataInitialized, GameplayReady};
		return States;
	}
}
