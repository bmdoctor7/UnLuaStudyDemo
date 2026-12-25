// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "UnLuaInterface.h"
#include "GASBlasterWeapon.generated.h"

class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;

UCLASS()
class STUDYDEMO_API AGASBlasterWeapon : public AActor, public IUnLuaInterface
{
	GENERATED_BODY()

public:
	AGASBlasterWeapon();

	virtual FString GetModuleName_Implementation() const override
	{
		return TEXT("GASBlaster.Weapon.BlasterWeapon");
	}

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnRep_Owner() override;

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	void InitializeWeaponType(EGASBlasterWeaponType NewType, bool bIsDefaultStarterWeapon = false);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	void SetWeaponState(EGASBlasterWeaponState NewState);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	void Dropped();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	bool SpendRound();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	void AddAmmo(int32 AmmoToAdd);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	FVector GetMuzzleLocation() const;

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	FVector TraceEndWithScatter(const FVector& TraceStart, const FVector& HitTarget) const;

	// UnLua hooks (UE 5.9 + UnLua requires BlueprintImplementableEvent for C++ -> Lua calls)
	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	FGASBlasterWeaponSpec GetLuaWeaponSpec(EGASBlasterWeaponType InType);

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaWeaponFired(int32 RemainingAmmo);

	FGASBlasterWeaponSpec ResolveWeaponSpec(EGASBlasterWeaponType InType);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_WeaponType, Category = "GASBlaster|Weapon")
	EGASBlasterWeaponType WeaponType = EGASBlasterWeaponType::AssaultRifle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_WeaponState, Category = "GASBlaster|Weapon")
	EGASBlasterWeaponState WeaponState = EGASBlasterWeaponState::Initial;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_WeaponSpec, Category = "GASBlaster|Weapon")
	FGASBlasterWeaponSpec WeaponSpec;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Ammo, Category = "GASBlaster|Weapon")
	int32 Ammo = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GASBlaster|Weapon")
	bool bDestroyOnElim = false;

	bool CanFireNow() const;
	void MarkFired();

	FORCEINLINE bool IsEmpty() const { return Ammo <= 0; }
	FORCEINLINE bool IsFull() const { return Ammo >= WeaponSpec.MagCapacity; }
	FORCEINLINE int32 GetAmmo() const { return Ammo; }
	FORCEINLINE int32 GetMagCapacity() const { return WeaponSpec.MagCapacity; }
	FORCEINLINE const FGASBlasterWeaponSpec& GetWeaponSpec() const { return WeaponSpec; }
	FORCEINLINE EGASBlasterWeaponType GetWeaponType() const { return WeaponType; }
	FORCEINLINE EGASBlasterWeaponState GetWeaponState() const { return WeaponState; }
	FORCEINLINE bool CanBePickedUp() const { return WeaponState == EGASBlasterWeaponState::Initial || WeaponState == EGASBlasterWeaponState::Dropped; }

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnSphereOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void OnSphereEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);

	UFUNCTION()
	void OnRep_WeaponState();

	UFUNCTION()
	void OnRep_WeaponType();

	UFUNCTION()
	void OnRep_WeaponSpec();

	UFUNCTION()
	void OnRep_Ammo();

	void ApplyWeaponStateVisuals();
	void ApplyWeaponGeometryAndColor();
	void NotifyOwnerAmmoChanged();

private:
	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Weapon")
	TObjectPtr<USceneComponent> WeaponRoot;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Weapon")
	TObjectPtr<UStaticMeshComponent> ReceiverMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Weapon")
	TObjectPtr<UStaticMeshComponent> BarrelMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Weapon")
	TObjectPtr<UStaticMeshComponent> MagazineMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Weapon")
	TObjectPtr<UStaticMeshComponent> AccentMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Weapon")
	TObjectPtr<USceneComponent> MuzzlePoint;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Weapon")
	TObjectPtr<USphereComponent> AreaSphere;

	bool bSpecInitialized = false;
	double NextAllowedFireTime = -1.0;
};
