// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Actor.h"
#include "GASBlaster/GASBlasterDamageableInterface.h"
#include "GASBlasterTargetDummy.generated.h"

class UGASBlasterAbilitySystemComponent;
class UGASBlasterAttributeSet;
class UMaterialInstanceDynamic;
class USceneComponent;
class UStaticMeshComponent;

/**
 * Geometric training target dummy with its own GAS AbilitySystemComponent + AttributeSet.
 * Allows solo developers to immediately test HitScan, Headshots, Plasma/Grenade splash,
 * Shield absorption, and Elimination/Respawn inside the FFA arena.
 */
UCLASS()
class STUDYDEMO_API AGASBlasterTargetDummy : public AActor, public IAbilitySystemInterface, public IGASBlasterDamageable
{
	GENERATED_BODY()

public:
	AGASBlasterTargetDummy();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual bool IsEliminated() const override { return bEliminated; }
	virtual void OnGASDamageTaken(AController* InstigatorController, AActor* DamageCauser, float DamageApplied, bool bHeadshot) override;
	virtual void OnGASEliminated(AController* InstigatorController, AActor* DamageCauser, bool bHeadshot) override;

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Dummy")
	void RespawnDummy();

	FORCEINLINE UGASBlasterAttributeSet* GetAttributeSet() const { return AttributeSet; }
	FORCEINLINE UStaticMeshComponent* GetHeadMesh() const { return HeadMesh; }
	FORCEINLINE UStaticMeshComponent* GetBodyMesh() const { return BodyMesh; }

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_Eliminated();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHitFlash(bool bHeadshot);

	void ResetHitFlash();
	void UpdateElimVisuals();

private:
	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Dummy")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Dummy")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Dummy")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Dummy")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|GAS")
	TObjectPtr<UGASBlasterAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UGASBlasterAttributeSet> AttributeSet;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BodyMat;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> HeadMat;

	UPROPERTY(ReplicatedUsing = OnRep_Eliminated)
	bool bEliminated = false;

	UPROPERTY(EditAnywhere, Category = "GASBlaster|Dummy")
	float RespawnDelay = 4.0f;

	FTimerHandle RespawnTimerHandle;
	FTimerHandle HitFlashTimerHandle;
};
