// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GASBlasterGameplayEffects.generated.h"

/** Instant GE: initializes base attributes (Health=100, MaxHealth=100, Shield=0, MaxShield=100, MoveSpeed=600, JumpZ=600) */
UCLASS()
class STUDYDEMO_API UGE_BlasterInitAttributes : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterInitAttributes();
};

/** Instant GE: adds SetByCaller(Data.Damage) to IncomingDamage meta-attribute */
UCLASS()
class STUDYDEMO_API UGE_BlasterDamage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterDamage();
};

/** Instant GE: adds SetByCaller(Data.Heal) to Health */
UCLASS()
class STUDYDEMO_API UGE_BlasterHeal : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterHeal();
};

/** Instant GE: adds SetByCaller(Data.Shield) to Shield */
UCLASS()
class STUDYDEMO_API UGE_BlasterShield : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterShield();
};

/** Duration GE (8s): +280 MoveSpeed & grants State.Buff.Speed */
UCLASS()
class STUDYDEMO_API UGE_BlasterSpeedBuff : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterSpeedBuff();
};

/** Duration GE (8s): +320 JumpZVelocity & grants State.Buff.Jump */
UCLASS()
class STUDYDEMO_API UGE_BlasterJumpBuff : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterJumpBuff();
};

/** Infinite GE: multiplies MoveSpeed by 0.6 & grants State.Combat.Aiming */
UCLASS()
class STUDYDEMO_API UGE_BlasterAimSlow : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterAimSlow();
};

/** Infinite GE: grants State.Combat.Reloading while reload is active */
UCLASS()
class STUDYDEMO_API UGE_BlasterReloading : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterReloading();
};

/** Duration GE (5s): grants Cooldown.Combat.Grenade */
UCLASS()
class STUDYDEMO_API UGE_BlasterGrenadeCooldown : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterGrenadeCooldown();
};

/** Infinite GE: grants State.Dead while character is eliminated */
UCLASS()
class STUDYDEMO_API UGE_BlasterEliminated : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterEliminated();
};

/** Infinite GE: grants State.Disabled during Warmup / Cooldown (replicated via GAS) */
UCLASS()
class STUDYDEMO_API UGE_BlasterDisabled : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_BlasterDisabled();
};
