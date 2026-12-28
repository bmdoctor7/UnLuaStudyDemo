// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterGameplayTags.h"
#include "GASBlaster/GASBlasterTypes.h"

DEFINE_LOG_CATEGORY(LogGASBlaster);

namespace GASBlasterMatchState
{
	const FName Cooldown = FName(TEXT("Cooldown"));
}

namespace GASBlasterTags
{
	UE_DEFINE_GAMEPLAY_TAG(Ability_Combat_Fire, "Ability.Combat.Fire");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Combat_Reload, "Ability.Combat.Reload");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Combat_Aim, "Ability.Combat.Aim");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Combat_ThrowGrenade, "Ability.Combat.ThrowGrenade");

	UE_DEFINE_GAMEPLAY_TAG(State_Combat_Aiming, "State.Combat.Aiming");
	UE_DEFINE_GAMEPLAY_TAG(State_Combat_Reloading, "State.Combat.Reloading");
	UE_DEFINE_GAMEPLAY_TAG(State_Dead, "State.Dead");
	UE_DEFINE_GAMEPLAY_TAG(State_Disabled, "State.Disabled");
	UE_DEFINE_GAMEPLAY_TAG(State_Leader, "State.Leader");

	UE_DEFINE_GAMEPLAY_TAG(State_Buff_Speed, "State.Buff.Speed");
	UE_DEFINE_GAMEPLAY_TAG(State_Buff_Jump, "State.Buff.Jump");

	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Combat_Grenade, "Cooldown.Combat.Grenade");

	UE_DEFINE_GAMEPLAY_TAG(Data_Damage, "Data.Damage");
	UE_DEFINE_GAMEPLAY_TAG(Data_Heal, "Data.Heal");
	UE_DEFINE_GAMEPLAY_TAG(Data_Shield, "Data.Shield");

	UE_DEFINE_GAMEPLAY_TAG(UI_Layer_Game, "UI.Layer.Game");
	UE_DEFINE_GAMEPLAY_TAG(UI_Layer_Menu, "UI.Layer.Menu");
}
