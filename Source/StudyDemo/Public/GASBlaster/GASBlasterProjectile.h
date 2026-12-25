// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GASBlasterProjectile.generated.h"

class AController;
class UGASBlasterAbilitySystemComponent;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

UCLASS()
class STUDYDEMO_API AGASBlasterProjectile : public AActor
{
	GENERATED_BODY()

public:
	AGASBlasterProjectile();

	void ConfigureProjectile(
		float InBaseDamage,
		float InSplashRadius,
		float InSpeed,
		bool bInIsGrenade,
		const FLinearColor& InColor);

	void TriggerExplosionNow();
	FORCEINLINE bool IsGrenade() const { return bIsGrenade; }
	FORCEINLINE bool IsFuseTimerActive() const { return bFuseArmed && !bHasExploded; }
	FORCEINLINE float GetGrenadeFuseTime() const { return GrenadeFuseTime; }

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnProjectileHit(
		UPrimitiveComponent* HitComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		FVector NormalImpulse,
		const FHitResult& Hit);

	UFUNCTION()
	void OnRep_VisualColor();

	UFUNCTION()
	void OnRep_IsGrenade();

	UFUNCTION()
	void OnRep_ProjectileSpeed();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSpawnExplosionVisual(const FVector& Location, float Radius, FLinearColor Color);

	void Explode();
	void ApplyProjectileVisualColor();
	void ApplyProjectileMovementConfig();
	void CacheInstigatorReferences();
	void ArmGrenadeFuseIfNeeded();

private:
	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Projectile")
	TObjectPtr<USphereComponent> CollisionSphere;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Projectile")
	TObjectPtr<UStaticMeshComponent> ProjectileMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	UPROPERTY(ReplicatedUsing = OnRep_VisualColor)
	FLinearColor VisualColor = FLinearColor(1.0f, 0.45f, 0.08f, 1.0f);

	UPROPERTY(ReplicatedUsing = OnRep_IsGrenade)
	bool bIsGrenade = false;

	UPROPERTY(ReplicatedUsing = OnRep_ProjectileSpeed)
	float ProjectileSpeed = 2400.0f;

	TWeakObjectPtr<UGASBlasterAbilitySystemComponent> CachedInstigatorASC;
	TWeakObjectPtr<AController> CachedInstigatorController;

	float BaseDamage = 55.0f;
	float SplashRadius = 320.0f;
	float GrenadeFuseTime = 2.2f;
	bool bFuseArmed = false;
	bool bHasExploded = false;
	FTimerHandle FuseTimerHandle;
};
