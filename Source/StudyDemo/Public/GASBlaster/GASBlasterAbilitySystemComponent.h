// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "GASBlasterAbilitySystemComponent.generated.h"

UCLASS()
class STUDYDEMO_API UGASBlasterAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UGASBlasterAbilitySystemComponent();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|GAS")
	bool TryActivateAbilityByTag(const FGameplayTag& AbilityTag, bool bAllowRemoteActivation = true);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|GAS")
	void CancelAbilitiesByTag(const FGameplayTag& AbilityTag);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|GAS")
	FActiveGameplayEffectHandle ApplySetByCallerGameplayEffectToTarget(
		UAbilitySystemComponent* TargetASC,
		TSubclassOf<UGameplayEffect> EffectClass,
		const FGameplayTag& SetByCallerTag,
		float Magnitude,
		AActor* EffectCauser = nullptr);

	FActiveGameplayEffectHandle ApplySetByCallerGameplayEffectToTargetWithHit(
		UAbilitySystemComponent* TargetASC,
		TSubclassOf<UGameplayEffect> EffectClass,
		const FGameplayTag& SetByCallerTag,
		float Magnitude,
		AActor* EffectCauser,
		const FHitResult* OptionalHitResult);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|GAS")
	FActiveGameplayEffectHandle ApplySimpleGameplayEffectToSelf(
		TSubclassOf<UGameplayEffect> EffectClass,
		AActor* EffectCauser = nullptr);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|GAS")
	float GetGrenadeCooldownRemaining() const;

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|GAS")
	FString GetActiveStateBadges() const;

	// Replicated client crosshair aim target sent on the same ActorChannel (PlayerState) as ServerTryActivateAbility
	void SetLocalAndReplicatedAimHitTarget(const FVector& InTarget);
	bool GetReplicatedAimHitTarget(FVector& OutTarget, float MaxAgeSeconds = 0.5f) const;

protected:
	UFUNCTION(Server, Reliable)
	void ServerSetAimHitTarget(FVector_NetQuantize InTarget);

private:
	FVector CachedAimHitTarget = FVector::ZeroVector;
	float CachedAimHitTargetWorldTime = -100.0f;
	bool bHasCachedAimHitTarget = false;
};
