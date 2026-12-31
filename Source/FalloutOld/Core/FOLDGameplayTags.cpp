#include "Core/FOLDGameplayTags.h"

namespace FOLDTags
{
	UE_DEFINE_GAMEPLAY_TAG(Arrival, "Actors.Spawn.Entrance");
	UE_DEFINE_GAMEPLAY_TAG(Cleared, "Quest.Supplies.Clearance");
	UE_DEFINE_GAMEPLAY_TAG(SupplyDelivery, "Quest.Supplies.Delivered");
	UE_DEFINE_GAMEPLAY_TAG(Travellers, "Faction.Travellers");
	UE_DEFINE_GAMEPLAY_TAG(Settlers, "Faction.Settlers");
	UE_DEFINE_GAMEPLAY_TAG(Wait, "Interaction.Type.Wait");
	UE_DEFINE_GAMEPLAY_TAG(Travel, "Interaction.Type.Travel");
	UE_DEFINE_GAMEPLAY_TAG(LeaveParty, "Interaction.Type.Dismiss");
	UE_DEFINE_GAMEPLAY_TAG(JoinParty, "Interaction.Type.Recruit");
	UE_DEFINE_GAMEPLAY_TAG(Trade, "Interaction.Type.Trade");
	UE_DEFINE_GAMEPLAY_TAG(Loot, "Interaction.Type.Loot");
	UE_DEFINE_GAMEPLAY_TAG(PickUp, "Interaction.Type.PickUp");
	UE_DEFINE_GAMEPLAY_TAG(CheckpointReward, "Dialogue.Reward.Checkpoint");
	UE_DEFINE_GAMEPLAY_TAG(Physical, "Damage.Physical");
	UE_DEFINE_GAMEPLAY_TAG(Headwear, "Equipment.Head");
	UE_DEFINE_GAMEPLAY_TAG(BodyArmor, "Equipment.Armor");
	UE_DEFINE_GAMEPLAY_TAG(OffHand, "Equipment.Hand.Off");
	UE_DEFINE_GAMEPLAY_TAG(MainHand, "Equipment.Hand.Main");
	UE_DEFINE_GAMEPLAY_TAG(LayerGame, "UI.Layer.Game");
	UE_DEFINE_GAMEPLAY_TAG(LayerGameMenu, "UI.Layer.GameMenu");
	UE_DEFINE_GAMEPLAY_TAG(LayerDialogue, "UI.Layer.Dialogue");
	UE_DEFINE_GAMEPLAY_TAG(LayerMenu, "UI.Layer.Menu");
	UE_DEFINE_GAMEPLAY_TAG(LayerModal, "UI.Layer.Modal");
	UE_DEFINE_GAMEPLAY_TAG(HUDRoot, "UI.Extension.HUD");
	UE_DEFINE_GAMEPLAY_TAG(HUDParty, "UI.Extension.HUD.Party");
	UE_DEFINE_GAMEPLAY_TAG(HUDStatus, "UI.Extension.HUD.Status");
	UE_DEFINE_GAMEPLAY_TAG(HUDActions, "UI.Extension.HUD.Actions");
	UE_DEFINE_GAMEPLAY_TAG(HUDNotices, "UI.Extension.HUD.Notices");

	UE_DEFINE_GAMEPLAY_TAG(Talk, "Interaction.Type.Talk");
	UE_DEFINE_GAMEPLAY_TAG(Attack, "GameplayAbilities.Ability.Attack");
	UE_DEFINE_GAMEPLAY_TAG(UnarmedAttack, "GameplayAbilities.Ability.Attack.Unarmed");
	UE_DEFINE_GAMEPLAY_TAG(WeaponAttack, "GameplayAbilities.Ability.Attack.Weapon");
	UE_DEFINE_GAMEPLAY_TAG(MoveToLocation, "GameplayAbilities.Ability.MoveToLocation");
	UE_DEFINE_GAMEPLAY_TAG(Interact, "GameplayAbilities.Ability.Interact");
	UE_DEFINE_GAMEPLAY_TAG(Player, "Actors.Player");
	UE_DEFINE_GAMEPLAY_TAG(Drop, "Interaction.Type.Drop");
	UE_DEFINE_GAMEPLAY_TAG(Give, "Interaction.Type.Give");
	UE_DEFINE_GAMEPLAY_TAG(UseOn, "Interaction.Type.UseOn");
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
