// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "UnLuaInterface.h"
#include "GASBlasterGameplayAbilities.generated.h"

class AGASBlasterCharacter;

UCLASS(Abstract)
class STUDYDEMO_API UGASBlasterGameplayAbility : public UGameplayAbility, public IUnLuaInterface
{
	GENERATED_BODY()

public:
	UGASBlasterGameplayAbility();

	virtual FString GetModuleName_Implementation() const override
	{
		return TEXT("GASBlaster.GAS.BaseAbility");
	}

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaAbilityActivated();

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaAbilityEnded(bool bWasCancelled);

protected:
	void EnsureLuaBound();
	AGASBlasterCharacter* GetBlasterCharacterFromActorInfo() const;
};

/**
 * GAS Ability: Fire currently equipped weapon (HitScan, Shotgun, or Projectile).
 * Blocked by State.Dead, State.Disabled, and State.Combat.Reloading.
 */
UCLASS()
class STUDYDEMO_API UGA_BlasterFire : public UGASBlasterGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_BlasterFire();

	virtual FString GetModuleName_Implementation() const override
	{
		return TEXT("GASBlaster.GAS.FireAbility");
	}

	virtual bool CanActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags,
		const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility,
		bool bWasCancelled) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	float GetLuaDamageMultiplier(bool bIsHeadshot, float WeaponHeadshotMult);

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaHitConfirmed(AActor* HitActor, float FinalDamage, bool bIsHeadshot);

	float ResolveDamageMultiplier(bool bIsHeadshot, float WeaponHeadshotMult);

private:
	bool ExecuteSingleFireBurst();
	FVector ResolveFireHitTarget(AGASBlasterCharacter* Character) const;
	void ExecuteHitScanShot(AGASBlasterCharacter* Character, class AGASBlasterWeapon* Weapon, const FVector& HitTarget, bool bUseScatter);
	void ExecuteProjectileShot(AGASBlasterCharacter* Character, class AGASBlasterWeapon* Weapon, const FVector& HitTarget);
	void OnAutoFireTick();

	FTimerHandle FireDelayTimerHandle;
};

/**
 * GAS Ability: Reload current weapon magazine from CarriedAmmo.
 * Applies UGE_BlasterReloading (State.Combat.Reloading) while active.
 */
UCLASS()
class STUDYDEMO_API UGA_BlasterReload : public UGASBlasterGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_BlasterReload();

	virtual FString GetModuleName_Implementation() const override
	{
		return TEXT("GASBlaster.GAS.ReloadAbility");
	}

	virtual bool CanActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags,
		const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility,
		bool bWasCancelled) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	float GetLuaReloadDuration();

	float ResolveReloadDuration();

	void CompleteReloadNow();

private:
	void OnReloadTimerFinished();

	FActiveGameplayEffectHandle ActiveReloadEffectHandle;
	FTimerHandle ReloadTimerHandle;
};

/**
 * GAS Ability: Hold-to-Aim. Applies UGE_BlasterAimSlow (0.6x MoveSpeed + State.Combat.Aiming).
 */
UCLASS()
class STUDYDEMO_API UGA_BlasterAim : public UGASBlasterGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_BlasterAim();

	virtual FString GetModuleName_Implementation() const override
	{
		return TEXT("GASBlaster.GAS.AimAbility");
	}

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility,
		bool bWasCancelled) override;

private:
	FActiveGameplayEffectHandle ActiveAimEffectHandle;
};

/**
 * GAS Ability: Throw bouncing grenade with GAS Cooldown (Cooldown.Combat.Grenade).
 */
UCLASS()
class STUDYDEMO_API UGA_BlasterThrowGrenade : public UGASBlasterGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_BlasterThrowGrenade();

	virtual FString GetModuleName_Implementation() const override
	{
		return TEXT("GASBlaster.GAS.GrenadeAbility");
	}

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	float GetLuaGrenadeDamage();

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	float GetLuaGrenadeSplashRadius();

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	float GetLuaGrenadeThrowSpeed();

	float ResolveGrenadeDamage();
	float ResolveGrenadeSplashRadius();
	float ResolveGrenadeThrowSpeed();
};
