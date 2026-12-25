// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterAttributeSet.h"
#include "GASBlaster/GASBlasterDamageableInterface.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "Components/PrimitiveComponent.h"
#include "GameplayEffectExtension.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

UGASBlasterAttributeSet::UGASBlasterAttributeSet()
{
	InitMaxHealth(100.0f);
	InitHealth(100.0f);
	InitMaxShield(100.0f);
	InitShield(0.0f);
	InitMoveSpeed(600.0f);
	InitJumpZVelocity(600.0f);
	InitIncomingDamage(0.0f);
}

void UGASBlasterAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UGASBlasterAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UGASBlasterAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UGASBlasterAttributeSet, Shield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UGASBlasterAttributeSet, MaxShield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UGASBlasterAttributeSet, MoveSpeed, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UGASBlasterAttributeSet, JumpZVelocity, COND_None, REPNOTIFY_Always);
}

void UGASBlasterAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetShieldAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxShield());
	}
	else if (Attribute == GetMoveSpeedAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 150.0f, 1400.0f);
	}
	else if (Attribute == GetJumpZVelocityAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 200.0f, 1400.0f);
	}
}

void UGASBlasterAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));
		return;
	}

	if (Data.EvaluatedData.Attribute == GetShieldAttribute())
	{
		SetShield(FMath::Clamp(GetShield(), 0.0f, GetMaxShield()));
		return;
	}

	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		const float LocalDamage = GetIncomingDamage();
		SetIncomingDamage(0.0f);

		if (LocalDamage <= 0.0f)
		{
			return;
		}

		AActor* TargetAvatar = Data.Target.AbilityActorInfo.IsValid() ? Data.Target.AbilityActorInfo->AvatarActor.Get() : nullptr;
		IGASBlasterDamageable* Damageable = Cast<IGASBlasterDamageable>(TargetAvatar);
		if (Damageable && Damageable->IsEliminated())
		{
			return;
		}

		// Blaster rule: Shield absorbs damage before Health
		const float OldShield = GetShield();
		const float ShieldAbsorbed = FMath::Min(OldShield, LocalDamage);
		if (ShieldAbsorbed > 0.0f)
		{
			SetShield(FMath::Clamp(OldShield - ShieldAbsorbed, 0.0f, GetMaxShield()));
		}

		const float RemainingDamage = LocalDamage - ShieldAbsorbed;
		const float OldHealth = GetHealth();
		const float NewHealth = FMath::Clamp(OldHealth - RemainingDamage, 0.0f, GetMaxHealth());
		if (RemainingDamage > 0.0f)
		{
			SetHealth(NewHealth);
		}

		const FGameplayEffectContextHandle& ContextHandle = Data.EffectSpec.GetContext();
		AController* InstigatorController = nullptr;
		if (UAbilitySystemComponent* InstigatorASC = ContextHandle.GetInstigatorAbilitySystemComponent())
		{
			if (InstigatorASC->AbilityActorInfo.IsValid())
			{
				InstigatorController = InstigatorASC->AbilityActorInfo->PlayerController.Get();
			}
		}
		if (!InstigatorController)
		{
			if (AActor* OriginalInstigator = ContextHandle.GetOriginalInstigator())
			{
				if (APawn* InstigatorPawn = Cast<APawn>(OriginalInstigator))
				{
					InstigatorController = InstigatorPawn->GetController();
				}
				else if (AController* DirectController = Cast<AController>(OriginalInstigator))
				{
					InstigatorController = DirectController;
				}
				else if (APlayerState* InstigatorPS = Cast<APlayerState>(OriginalInstigator))
				{
					InstigatorController = InstigatorPS->GetPlayerController();
				}
			}
		}

		AActor* DamageCauser = ContextHandle.GetEffectCauser();
		bool bHeadshot = false;
		if (const FHitResult* HitResult = ContextHandle.GetHitResult())
		{
			const bool bHitHeadComponent = HitResult->Component.IsValid() && HitResult->Component->ComponentHasTag(TEXT("Head"));
			const bool bHitHeadBone = HitResult->BoneName.ToString().Equals(TEXT("head"), ESearchCase::IgnoreCase);
			bHeadshot = bHitHeadComponent || bHitHeadBone;
		}

		if (Damageable)
		{
			Damageable->OnGASDamageTaken(InstigatorController, DamageCauser, LocalDamage, bHeadshot);
			if (NewHealth <= 0.0f)
			{
				Damageable->OnGASEliminated(InstigatorController, DamageCauser, bHeadshot);
			}
		}
	}
}

void UGASBlasterAttributeSet::OnRep_Health(const FGameplayAttributeData& OldHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UGASBlasterAttributeSet, Health, OldHealth);
}

void UGASBlasterAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UGASBlasterAttributeSet, MaxHealth, OldMaxHealth);
}

void UGASBlasterAttributeSet::OnRep_Shield(const FGameplayAttributeData& OldShield)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UGASBlasterAttributeSet, Shield, OldShield);
}

void UGASBlasterAttributeSet::OnRep_MaxShield(const FGameplayAttributeData& OldMaxShield)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UGASBlasterAttributeSet, MaxShield, OldMaxShield);
}

void UGASBlasterAttributeSet::OnRep_MoveSpeed(const FGameplayAttributeData& OldMoveSpeed)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UGASBlasterAttributeSet, MoveSpeed, OldMoveSpeed);
}

void UGASBlasterAttributeSet::OnRep_JumpZVelocity(const FGameplayAttributeData& OldJumpZVelocity)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UGASBlasterAttributeSet, JumpZVelocity, OldJumpZVelocity);
}
