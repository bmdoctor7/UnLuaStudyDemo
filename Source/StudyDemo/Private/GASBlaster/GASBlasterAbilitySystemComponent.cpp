// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterAbilitySystemComponent.h"
#include "GASBlaster/GASBlasterGameplayTags.h"
#include "Engine/World.h"

UGASBlasterAbilitySystemComponent::UGASBlasterAbilitySystemComponent()
{
	SetIsReplicated(true);
}

bool UGASBlasterAbilitySystemComponent::TryActivateAbilityByTag(const FGameplayTag& AbilityTag, bool bAllowRemoteActivation)
{
	if (!AbilityTag.IsValid())
	{
		return false;
	}
	FGameplayTagContainer TagContainer;
	TagContainer.AddTag(AbilityTag);
	return TryActivateAbilitiesByTag(TagContainer, bAllowRemoteActivation);
}

void UGASBlasterAbilitySystemComponent::CancelAbilitiesByTag(const FGameplayTag& AbilityTag)
{
	if (!AbilityTag.IsValid())
	{
		return;
	}
	FGameplayTagContainer TagContainer;
	TagContainer.AddTag(AbilityTag);
	CancelAbilities(&TagContainer);
}

FActiveGameplayEffectHandle UGASBlasterAbilitySystemComponent::ApplySetByCallerGameplayEffectToTarget(
	UAbilitySystemComponent* TargetASC,
	TSubclassOf<UGameplayEffect> EffectClass,
	const FGameplayTag& SetByCallerTag,
	float Magnitude,
	AActor* EffectCauser)
{
	return ApplySetByCallerGameplayEffectToTargetWithHit(TargetASC, EffectClass, SetByCallerTag, Magnitude, EffectCauser, nullptr);
}

FActiveGameplayEffectHandle UGASBlasterAbilitySystemComponent::ApplySetByCallerGameplayEffectToTargetWithHit(
	UAbilitySystemComponent* TargetASC,
	TSubclassOf<UGameplayEffect> EffectClass,
	const FGameplayTag& SetByCallerTag,
	float Magnitude,
	AActor* EffectCauser,
	const FHitResult* OptionalHitResult)
{
	if (!TargetASC || !EffectClass)
	{
		return FActiveGameplayEffectHandle();
	}

	FGameplayEffectContextHandle ContextHandle = MakeEffectContext();
	ContextHandle.AddSourceObject(EffectCauser ? EffectCauser : GetAvatarActor());
	if (EffectCauser)
	{
		ContextHandle.AddInstigator(GetOwnerActor(), EffectCauser);
	}
	if (OptionalHitResult)
	{
		ContextHandle.AddHitResult(*OptionalHitResult, true);
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(EffectClass, 1.0f, ContextHandle);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
	{
		return FActiveGameplayEffectHandle();
	}

	if (SetByCallerTag.IsValid())
	{
		SpecHandle.Data->SetSetByCallerMagnitude(SetByCallerTag, Magnitude);
	}

	return ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);
}

FActiveGameplayEffectHandle UGASBlasterAbilitySystemComponent::ApplySimpleGameplayEffectToSelf(
	TSubclassOf<UGameplayEffect> EffectClass,
	AActor* EffectCauser)
{
	if (!EffectClass)
	{
		return FActiveGameplayEffectHandle();
	}
	FGameplayEffectContextHandle ContextHandle = MakeEffectContext();
	ContextHandle.AddSourceObject(EffectCauser ? EffectCauser : GetAvatarActor());
	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(EffectClass, 1.0f, ContextHandle);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
	{
		return FActiveGameplayEffectHandle();
	}
	return ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

float UGASBlasterAbilitySystemComponent::GetGrenadeCooldownRemaining() const
{
	FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
		FGameplayTagContainer(GASBlasterTags::Cooldown_Combat_Grenade.GetTag()));
	TArray<float> RemainingTimes = GetActiveEffectsTimeRemaining(Query);
	float MaxRemaining = 0.0f;
	for (float TimeRem : RemainingTimes)
	{
		MaxRemaining = FMath::Max(MaxRemaining, TimeRem);
	}
	return MaxRemaining;
}

FString UGASBlasterAbilitySystemComponent::GetActiveStateBadges() const
{
	TArray<FString> Badges;
	if (HasMatchingGameplayTag(GASBlasterTags::State_Dead))
	{
		Badges.Add(TEXT("[ELIMINATED]"));
	}
	if (HasMatchingGameplayTag(GASBlasterTags::State_Disabled))
	{
		Badges.Add(TEXT("[MATCH LOCKED]"));
	}
	if (HasMatchingGameplayTag(GASBlasterTags::State_Buff_Speed))
	{
		Badges.Add(TEXT("[SPEED BUFF]"));
	}
	if (HasMatchingGameplayTag(GASBlasterTags::State_Buff_Jump))
	{
		Badges.Add(TEXT("[JUMP BUFF]"));
	}
	if (HasMatchingGameplayTag(GASBlasterTags::State_Combat_Aiming))
	{
		Badges.Add(TEXT("[AIMING]"));
	}
	if (HasMatchingGameplayTag(GASBlasterTags::State_Combat_Reloading))
	{
		Badges.Add(TEXT("[RELOADING]"));
	}
	const float GrenadeCD = GetGrenadeCooldownRemaining();
	if (GrenadeCD > 0.05f)
	{
		Badges.Add(FString::Printf(TEXT("[GRENADE CD %.1fs]"), GrenadeCD));
	}
	if (Badges.Num() == 0)
	{
		return TEXT("GAS Tags: Ready");
	}
	return FString::Printf(TEXT("GAS Tags: %s"), *FString::Join(Badges, TEXT(" ")));
}

void UGASBlasterAbilitySystemComponent::SetLocalAndReplicatedAimHitTarget(const FVector& InTarget)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	CachedAimHitTarget = InTarget;
	CachedAimHitTargetWorldTime = Now;
	bHasCachedAimHitTarget = true;

	if (!IsOwnerActorAuthoritative())
	{
		ServerSetAimHitTarget(InTarget);
	}
}

void UGASBlasterAbilitySystemComponent::ServerSetAimHitTarget_Implementation(FVector_NetQuantize InTarget)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	CachedAimHitTarget = FVector(InTarget);
	CachedAimHitTargetWorldTime = Now;
	bHasCachedAimHitTarget = true;
}

bool UGASBlasterAbilitySystemComponent::GetReplicatedAimHitTarget(FVector& OutTarget, float MaxAgeSeconds) const
{
	if (!bHasCachedAimHitTarget)
	{
		return false;
	}
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if ((Now - CachedAimHitTargetWorldTime) > MaxAgeSeconds)
	{
		return false;
	}
	OutTarget = CachedAimHitTarget;
	return true;
}
