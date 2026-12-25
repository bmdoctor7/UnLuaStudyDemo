// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterGameplayAbilities.h"
#include "GASBlaster/GASBlasterAbilitySystemComponent.h"
#include "GASBlaster/GASBlasterCharacter.h"
#include "GASBlaster/GASBlasterGameMode.h"
#include "GASBlaster/GASBlasterGameplayEffects.h"
#include "GASBlaster/GASBlasterGameplayTags.h"
#include "GASBlaster/GASBlasterPlayerController.h"
#include "GASBlaster/GASBlasterProjectile.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "GASBlaster/GASBlasterWeapon.h"
#include "AbilitySystemInterface.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UnLuaModule.h"

// ============================================================================
// UGASBlasterGameplayAbility
// ============================================================================

UGASBlasterGameplayAbility::UGASBlasterGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

void UGASBlasterGameplayAbility::EnsureLuaBound()
{
	if (IUnLuaModule::Get().IsActive())
	{
		if (UnLua::FLuaEnv* Env = IUnLuaModule::Get().GetEnv(this))
		{
			Env->TryBind(this);
		}
	}
}

AGASBlasterCharacter* UGASBlasterGameplayAbility::GetBlasterCharacterFromActorInfo() const
{
	return CurrentActorInfo ? Cast<AGASBlasterCharacter>(CurrentActorInfo->AvatarActor.Get()) : nullptr;
}

// ============================================================================
// UGA_BlasterFire
// ============================================================================

UGA_BlasterFire::UGA_BlasterFire()
{
	FGameplayTagContainer Tags;
	Tags.AddTag(GASBlasterTags::Ability_Combat_Fire.GetTag());
	SetAssetTags(Tags);

	ActivationBlockedTags.AddTag(GASBlasterTags::State_Dead.GetTag());
	ActivationBlockedTags.AddTag(GASBlasterTags::State_Disabled.GetTag());
	ActivationBlockedTags.AddTag(GASBlasterTags::State_Combat_Reloading.GetTag());
}

bool UGA_BlasterFire::CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const AGASBlasterCharacter* Character = ActorInfo ? Cast<AGASBlasterCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!Character || Character->IsEliminated())
	{
		return false;
	}

	const AGASBlasterWeapon* Weapon = Character->GetEquippedWeapon();
	return Weapon != nullptr && !Weapon->IsEmpty() && Weapon->CanFireNow();
}

void UGA_BlasterFire::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	EnsureLuaBound();
	OnLuaAbilityActivated();

	AGASBlasterCharacter* Character = GetBlasterCharacterFromActorInfo();
	AGASBlasterWeapon* Weapon = Character ? Character->GetEquippedWeapon() : nullptr;
	if (!Character || !Weapon || Weapon->IsEmpty())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const bool bAutomatic = Weapon->GetWeaponSpec().bAutomatic;
	const float Delay = FMath::Max(0.05f, Weapon->GetWeaponSpec().FireDelay);

	if (!ExecuteSingleFireBurst())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Non-automatic weapons finish immediately (Weapon->CanFireNow enforces FireDelay cleanly without timer races).
	// Automatic weapons hold this ability active with a looping timer until FireButtonReleased cancels it or mag empties.
	if (!bAutomatic)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	if (UWorld* World = Character->GetWorld())
	{
		World->GetTimerManager().SetTimer(
			FireDelayTimerHandle,
			this,
			&UGA_BlasterFire::OnAutoFireTick,
			Delay,
			true);
	}
	else
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	}
}

FVector UGA_BlasterFire::ResolveFireHitTarget(AGASBlasterCharacter* Character) const
{
	if (!Character)
	{
		return FVector::ZeroVector;
	}

	// On Server for a remote client, prefer the client's replicated crosshair raycast target (eliminates 3P parallax)
	if (HasAuthority(&CurrentActivationInfo) && !Character->IsLocallyControlled())
	{
		if (const UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
		{
			FVector ClientAimTarget = FVector::ZeroVector;
			if (ASC->GetReplicatedAimHitTarget(ClientAimTarget, 0.5f))
			{
				return ClientAimTarget;
			}
		}
	}

	return Character->GetAimHitTarget();
}

bool UGA_BlasterFire::ExecuteSingleFireBurst()
{
	AGASBlasterCharacter* Character = GetBlasterCharacterFromActorInfo();
	AGASBlasterWeapon* Weapon = Character ? Character->GetEquippedWeapon() : nullptr;
	if (!Character || Character->IsEliminated() || !Weapon || Weapon->IsEmpty())
	{
		return false;
	}

	const FGASBlasterWeaponSpec& Spec = Weapon->GetWeaponSpec();
	const FVector HitTarget = ResolveFireHitTarget(Character);

	if (HasAuthority(&CurrentActivationInfo))
	{
		if (!Weapon->SpendRound())
		{
			return false;
		}
		Weapon->MarkFired();

		if (Spec.FireType == EGASBlasterFireType::Projectile)
		{
			ExecuteProjectileShot(Character, Weapon, HitTarget);
		}
		else if (Spec.FireType == EGASBlasterFireType::Shotgun)
		{
			const int32 Pellets = FMath::Max(1, Spec.PelletCount);
			for (int32 i = 0; i < Pellets; ++i)
			{
				ExecuteHitScanShot(Character, Weapon, HitTarget, true);
			}
		}
		else
		{
			ExecuteHitScanShot(Character, Weapon, HitTarget, Spec.bUseScatter);
		}
	}
	else
	{
		Weapon->MarkFired();
	}

	Character->NotifyLocalShotFired();
	return true;
}

void UGA_BlasterFire::OnAutoFireTick()
{
	AGASBlasterCharacter* Character = GetBlasterCharacterFromActorInfo();
	AGASBlasterWeapon* Weapon = Character ? Character->GetEquippedWeapon() : nullptr;

	// If locally controlled and user released fire button, cancel cleanly
	if (Character && Character->IsLocallyControlled() && !Character->IsFireButtonHeld())
	{
		CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
		return;
	}

	if (!Character || Character->IsEliminated() || !Weapon || Weapon->IsEmpty() || !Weapon->GetWeaponSpec().bAutomatic)
	{
		if (HasAuthority(&CurrentActivationInfo))
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
		}
		return;
	}

	if (!ExecuteSingleFireBurst())
	{
		if (HasAuthority(&CurrentActivationInfo))
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
		}
	}
}

void UGA_BlasterFire::ExecuteHitScanShot(
	AGASBlasterCharacter* Character,
	AGASBlasterWeapon* Weapon,
	const FVector& HitTarget,
	bool bUseScatter)
{
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	if (!World || !Weapon)
	{
		return;
	}

	const FVector MuzzleLoc = Weapon->GetMuzzleLocation();
	const FVector TraceEnd = bUseScatter
		? Weapon->TraceEndWithScatter(MuzzleLoc, HitTarget)
		: (MuzzleLoc + (HitTarget - MuzzleLoc).GetSafeNormal() * 15000.0f);

	FHitResult FireHit;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Character);
	QueryParams.AddIgnoredActor(Weapon);
	QueryParams.bReturnPhysicalMaterial = false;

	const bool bHit = World->LineTraceSingleByChannel(FireHit, MuzzleLoc, TraceEnd, ECC_Visibility, QueryParams);
	const FVector BeamEnd = bHit ? FireHit.ImpactPoint : TraceEnd;

	Character->MulticastPlayFireVisual(MuzzleLoc, BeamEnd, bHit, Weapon->GetWeaponSpec().AccentColor);

	if (!bHit || !FireHit.GetActor())
	{
		return;
	}

	AActor* HitActor = FireHit.GetActor();
	IAbilitySystemInterface* TargetASI = Cast<IAbilitySystemInterface>(HitActor);
	UAbilitySystemComponent* TargetASC = TargetASI ? TargetASI->GetAbilitySystemComponent() : nullptr;
	UGASBlasterAbilitySystemComponent* SourceASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());

	if (TargetASC && SourceASC)
	{
		const bool bHitHeadComponent = FireHit.Component.IsValid() && FireHit.Component->ComponentHasTag(TEXT("Head"));
		const bool bHitHeadBone = FireHit.BoneName.ToString().Equals(TEXT("head"), ESearchCase::IgnoreCase);
		const bool bIsHeadshot = bHitHeadComponent || bHitHeadBone;

		const FGASBlasterWeaponSpec& Spec = Weapon->GetWeaponSpec();
		const float Mult = ResolveDamageMultiplier(bIsHeadshot, Spec.HeadshotMultiplier);
		float FinalDamage = Spec.Damage * Mult;

		if (AGASBlasterGameMode* GM = World->GetAuthGameMode<AGASBlasterGameMode>())
		{
			AController* VictimController = Cast<APawn>(HitActor) ? Cast<APawn>(HitActor)->GetController() : nullptr;
			FinalDamage = GM->CalculateDamage(Character->GetController(), VictimController, FinalDamage, bIsHeadshot);
		}

		SourceASC->ApplySetByCallerGameplayEffectToTargetWithHit(
			TargetASC,
			UGE_BlasterDamage::StaticClass(),
			GASBlasterTags::Data_Damage.GetTag(),
			FinalDamage,
			Weapon,
			&FireHit);

		OnLuaHitConfirmed(HitActor, FinalDamage, bIsHeadshot);

		// Forward hit confirmation to remote owning client so their HUD shows UnLua hit/headshot status too
		if (!Character->IsLocallyControlled())
		{
			if (AGASBlasterPlayerController* AttackerPC = Cast<AGASBlasterPlayerController>(Character->GetController()))
			{
				AttackerPC->ClientNotifyHitConfirmed(HitActor->GetName(), FinalDamage, bIsHeadshot);
			}
		}
	}
}

void UGA_BlasterFire::ExecuteProjectileShot(
	AGASBlasterCharacter* Character,
	AGASBlasterWeapon* Weapon,
	const FVector& HitTarget)
{
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	if (!World || !Weapon)
	{
		return;
	}

	const FVector MuzzleLoc = Weapon->GetMuzzleLocation();
	const FVector ToTarget = (HitTarget - MuzzleLoc).GetSafeNormal();
	const FRotator SpawnRot = ToTarget.IsNearlyZero() ? Character->GetBaseAimRotation() : ToTarget.Rotation();
	const FGASBlasterWeaponSpec& Spec = Weapon->GetWeaponSpec();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Character;
	SpawnParams.Instigator = Character;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AGASBlasterProjectile* Projectile = World->SpawnActor<AGASBlasterProjectile>(
		AGASBlasterProjectile::StaticClass(),
		MuzzleLoc + ToTarget * 28.0f,
		SpawnRot,
		SpawnParams);

	if (Projectile)
	{
		Projectile->ConfigureProjectile(Spec.Damage, Spec.SplashRadius, Spec.ProjectileSpeed, false, Spec.AccentColor);
	}

	Character->MulticastPlayFireVisual(MuzzleLoc, MuzzleLoc + ToTarget * 160.0f, false, Spec.AccentColor);
}

void UGA_BlasterFire::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (AGASBlasterCharacter* Character = GetBlasterCharacterFromActorInfo())
	{
		if (UWorld* World = Character->GetWorld())
		{
			World->GetTimerManager().ClearTimer(FireDelayTimerHandle);
		}
	}

	OnLuaAbilityEnded(bWasCancelled);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

float UGA_BlasterFire::ResolveDamageMultiplier(bool bIsHeadshot, float WeaponHeadshotMult)
{
	if (IUnLuaModule::Get().IsActive())
	{
		const float LuaMult = GetLuaDamageMultiplier(bIsHeadshot, WeaponHeadshotMult);
		if (LuaMult > 0.0f)
		{
			return LuaMult;
		}
	}
	return bIsHeadshot ? WeaponHeadshotMult : 1.0f;
}

// ============================================================================
// UGA_BlasterReload
// ============================================================================

UGA_BlasterReload::UGA_BlasterReload()
{
	FGameplayTagContainer Tags;
	Tags.AddTag(GASBlasterTags::Ability_Combat_Reload.GetTag());
	SetAssetTags(Tags);

	CancelAbilitiesWithTag.AddTag(GASBlasterTags::Ability_Combat_Fire.GetTag());

	ActivationBlockedTags.AddTag(GASBlasterTags::State_Dead.GetTag());
	ActivationBlockedTags.AddTag(GASBlasterTags::State_Disabled.GetTag());
	ActivationBlockedTags.AddTag(GASBlasterTags::State_Combat_Reloading.GetTag());
}

bool UGA_BlasterReload::CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const AGASBlasterCharacter* Character = ActorInfo ? Cast<AGASBlasterCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!Character || Character->IsEliminated())
	{
		return false;
	}

	const AGASBlasterWeapon* Weapon = Character->GetEquippedWeapon();
	return Weapon != nullptr && !Weapon->IsFull() && Character->GetCarriedAmmo() > 0;
}

void UGA_BlasterReload::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	EnsureLuaBound();
	OnLuaAbilityActivated();

	// Only the authoritative server drives the reload completion timer & EndAbility replication.
	// Running a competing timer on a remote client would send ServerEndAbility early (by HalfRTT)
	// and clear the server timer before FinishReloadAuthoritative() ever refills the magazine!
	if (HasAuthority(&ActivationInfo))
	{
		if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
		{
			ActiveReloadEffectHandle = ASC->ApplySimpleGameplayEffectToSelf(UGE_BlasterReloading::StaticClass(), GetAvatarActorFromActorInfo());
		}

		AGASBlasterCharacter* Character = GetBlasterCharacterFromActorInfo();
		const float ReloadSeconds = FMath::Max(0.1f, ResolveReloadDuration());
		if (Character && Character->GetWorld())
		{
			Character->GetWorld()->GetTimerManager().SetTimer(
				ReloadTimerHandle,
				this,
				&UGA_BlasterReload::OnReloadTimerFinished,
				ReloadSeconds,
				false);
		}
		else
		{
			CompleteReloadNow();
		}
	}
}

float UGA_BlasterReload::ResolveReloadDuration()
{
	if (IUnLuaModule::Get().IsActive())
	{
		const float LuaDuration = GetLuaReloadDuration();
		if (LuaDuration > 0.0f)
		{
			return LuaDuration;
		}
	}
	return 1.3f;
}

void UGA_BlasterReload::CompleteReloadNow()
{
	OnReloadTimerFinished();
}

void UGA_BlasterReload::OnReloadTimerFinished()
{
	AGASBlasterCharacter* Character = GetBlasterCharacterFromActorInfo();
	if (Character && HasAuthority(&CurrentActivationInfo))
	{
		Character->FinishReloadAuthoritative();
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_BlasterReload::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (AGASBlasterCharacter* Character = GetBlasterCharacterFromActorInfo())
	{
		if (UWorld* World = Character->GetWorld())
		{
			World->GetTimerManager().ClearTimer(ReloadTimerHandle);
		}
	}

	if (ActiveReloadEffectHandle.IsValid())
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveActiveGameplayEffect(ActiveReloadEffectHandle);
		}
		ActiveReloadEffectHandle.Invalidate();
	}

	OnLuaAbilityEnded(bWasCancelled);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ============================================================================
// UGA_BlasterAim
// ============================================================================

UGA_BlasterAim::UGA_BlasterAim()
{
	FGameplayTagContainer Tags;
	Tags.AddTag(GASBlasterTags::Ability_Combat_Aim.GetTag());
	SetAssetTags(Tags);

	ActivationBlockedTags.AddTag(GASBlasterTags::State_Dead.GetTag());
	ActivationBlockedTags.AddTag(GASBlasterTags::State_Disabled.GetTag());
}

void UGA_BlasterAim::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	EnsureLuaBound();
	OnLuaAbilityActivated();

	if (HasAuthority(&ActivationInfo))
	{
		if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
		{
			ActiveAimEffectHandle = ASC->ApplySimpleGameplayEffectToSelf(UGE_BlasterAimSlow::StaticClass(), GetAvatarActorFromActorInfo());
		}
	}
}

void UGA_BlasterAim::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (ActiveAimEffectHandle.IsValid())
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveActiveGameplayEffect(ActiveAimEffectHandle);
		}
		ActiveAimEffectHandle.Invalidate();
	}

	OnLuaAbilityEnded(bWasCancelled);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ============================================================================
// UGA_BlasterThrowGrenade
// ============================================================================

UGA_BlasterThrowGrenade::UGA_BlasterThrowGrenade()
{
	FGameplayTagContainer Tags;
	Tags.AddTag(GASBlasterTags::Ability_Combat_ThrowGrenade.GetTag());
	SetAssetTags(Tags);

	CooldownGameplayEffectClass = UGE_BlasterGrenadeCooldown::StaticClass();

	ActivationBlockedTags.AddTag(GASBlasterTags::State_Dead.GetTag());
	ActivationBlockedTags.AddTag(GASBlasterTags::State_Disabled.GetTag());
}

void UGA_BlasterThrowGrenade::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	EnsureLuaBound();
	OnLuaAbilityActivated();

	AGASBlasterCharacter* Character = GetBlasterCharacterFromActorInfo();
	if (Character && HasAuthority(&ActivationInfo))
	{
		if (UWorld* World = Character->GetWorld())
		{
			const FVector AimDir = Character->GetBaseAimRotation().Vector();
			const FVector ThrowDir = (AimDir + FVector(0.0f, 0.0f, 0.25f)).GetSafeNormal();
			const FVector SpawnLoc = Character->GetActorLocation() + FVector(0.0f, 0.0f, 55.0f) + AimDir * 70.0f;

			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = Character;
			SpawnParams.Instigator = Character;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

			AGASBlasterProjectile* Grenade = World->SpawnActor<AGASBlasterProjectile>(
				AGASBlasterProjectile::StaticClass(),
				SpawnLoc,
				ThrowDir.Rotation(),
				SpawnParams);

			if (Grenade)
			{
				Grenade->ConfigureProjectile(
					ResolveGrenadeDamage(),
					ResolveGrenadeSplashRadius(),
					ResolveGrenadeThrowSpeed(),
					true,
					FLinearColor(0.25f, 0.95f, 0.35f, 1.0f));
			}
		}
	}

	OnLuaAbilityEnded(false);
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

float UGA_BlasterThrowGrenade::ResolveGrenadeDamage()
{
	if (IUnLuaModule::Get().IsActive())
	{
		const float Val = GetLuaGrenadeDamage();
		if (Val > 0.0f)
		{
			return Val;
		}
	}
	return 75.0f;
}

float UGA_BlasterThrowGrenade::ResolveGrenadeSplashRadius()
{
	if (IUnLuaModule::Get().IsActive())
	{
		const float Val = GetLuaGrenadeSplashRadius();
		if (Val > 0.0f)
		{
			return Val;
		}
	}
	return 380.0f;
}

float UGA_BlasterThrowGrenade::ResolveGrenadeThrowSpeed()
{
	if (IUnLuaModule::Get().IsActive())
	{
		const float Val = GetLuaGrenadeThrowSpeed();
		if (Val > 0.0f)
		{
			return Val;
		}
	}
	return 1350.0f;
}
