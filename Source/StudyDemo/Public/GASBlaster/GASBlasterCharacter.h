// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "GameplayEffectTypes.h"
#include "GASBlaster/GASBlasterDamageableInterface.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "InputActionValue.h"
#include "UnLuaInterface.h"
#include "GASBlasterCharacter.generated.h"

class AGASBlasterWeapon;
class UCameraComponent;
class UGASBlasterAbilitySystemComponent;
class UGASBlasterAttributeSet;
class UInputAction;
class UInputMappingContext;
class UMaterialInstanceDynamic;
class USceneComponent;
class USpringArmComponent;
class UStaticMeshComponent;

UCLASS()
class STUDYDEMO_API AGASBlasterCharacter
	: public ACharacter
	, public IAbilitySystemInterface
	, public IGASBlasterDamageable
	, public IUnLuaInterface
{
	GENERATED_BODY()

public:
	AGASBlasterCharacter();

	virtual FString GetModuleName_Implementation() const override
	{
		return TEXT("GASBlaster.Character.BlasterCharacter");
	}

	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;

	// IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	// IGASBlasterDamageable
	virtual bool IsEliminated() const override { return bEliminated; }
	virtual void OnGASDamageTaken(AController* InstigatorController, AActor* DamageCauser, float DamageApplied, bool bHeadshot) override;
	virtual void OnGASEliminated(AController* InstigatorController, AActor* DamageCauser, bool bHeadshot) override;

	// Combat Actions (callable from EnhancedInput, Lua, or Automation Tests)
	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Combat")
	void FireButtonPressed();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Combat")
	void FireButtonReleased();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Combat")
	void AimButtonPressed();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Combat")
	void AimButtonReleased();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Combat")
	void ReloadButtonPressed();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Combat")
	void GrenadeButtonPressed();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Combat")
	void EquipOrSwapButtonPressed();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Combat")
	void CrouchButtonPressed();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Combat")
	void JumpButtonPressed();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Camera")
	void ViewTogglePressed();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Camera")
	void SwitchViewMode(EGASBlasterViewMode NewMode);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|UI")
	void PauseMenuPressed();

	// Weapons & Ammo
	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	void SpawnDefaultWeapon();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	void EquipWeapon(AGASBlasterWeapon* WeaponToEquip);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	void SwapWeapons();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	void SetOverlappingWeapon(AGASBlasterWeapon* Weapon);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Weapon")
	void AddCarriedAmmo(int32 AmmoAmount);

	void FinishReloadAuthoritative();

	// Elimination & Match State
	void Elim(float InRespawnDelay);
	void SetGameplayDisabled(bool bDisabled);
	bool IsGameplayDisabled() const;
	void SetLeaderCrown(bool bShowCrown);

	// Aiming & Visual RPCs
	FVector GetAimHitTarget() const;
	void NotifyLocalShotFired();
	void PushHUDUpdate();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayFireVisual(const FVector& Start, const FVector& End, bool bHit, FLinearColor Color);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHitFlash(bool bHeadshot);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastElim();

	// UnLua hooks (BlueprintImplementableEvent per UE 5.9 + UnLua native rule)
	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaCharacterReady();

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaAttributeChanged(const FString& AttrName, float NewValue, float OldValue);

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaWeaponEquipped(const FString& WeaponDisplayName, int32 Ammo, int32 MagCapacity);

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaLeaderStateChanged(bool bIsLeader);

	// Getters
	FORCEINLINE AGASBlasterWeapon* GetEquippedWeapon() const { return EquippedWeapon; }
	FORCEINLINE AGASBlasterWeapon* GetSecondaryWeapon() const { return SecondaryWeapon; }
	FORCEINLINE AGASBlasterWeapon* GetOverlappingWeapon() const { return OverlappingWeapon; }
	FORCEINLINE int32 GetCarriedAmmo() const { return CarriedAmmo; }
	FORCEINLINE bool IsFireButtonHeld() const { return bFireButtonHeld; }
	FORCEINLINE bool IsLocallyAiming() const { return bLocalAiming; }
	FORCEINLINE bool IsCrosshairOnTarget() const { return bCrosshairOnTarget; }
	FORCEINLINE float GetCrosshairSpreadPx() const { return CrosshairSpreadPx; }
	FORCEINLINE EGASBlasterViewMode GetViewMode() const { return CurrentViewMode; }
	FORCEINLINE bool HasLeaderCrown() const { return bLeaderCrownVisible; }
	FORCEINLINE UStaticMeshComponent* GetHeadMesh() const { return HeadMesh; }
	FORCEINLINE UStaticMeshComponent* GetTorsoMesh() const { return TorsoMesh; }
	UGASBlasterAttributeSet* GetAttributeSet() const;

protected:
	virtual void BeginPlay() override;

	void InitAbilitySystem();
	void GrantDefaultAbilitiesAndAttributes();
	void BindAttributeDelegates();
	void SetupInputAssets();
	void UpdateCarriedAmmoForEquippedWeapon();
	void ApplyBodyPalette();
	void ResetHitFlash();
	void UpdateCameraAndCrosshair(float DeltaTime);
	void UpdateWeaponAttachments();
	void SyncLeaderCrownFromGameState();
	void ApplyLeaderCrownVisual();
	void ApplyElimVisuals();

	void MoveInput(const FInputActionValue& Value);
	void LookInput(const FInputActionValue& Value);

	UFUNCTION(Server, Reliable)
	void ServerEquipOrSwapWeapon();

	UFUNCTION()
	void OnRep_EquippedWeapon();

	UFUNCTION()
	void OnRep_SecondaryWeapon();

	UFUNCTION()
	void OnRep_OverlappingWeapon();

	UFUNCTION()
	void OnRep_CarriedAmmo();

	UFUNCTION()
	void OnRep_LeaderCrown();

	UFUNCTION()
	void OnRep_Eliminated();

	void OnHealthChanged(const FOnAttributeChangeData& Data);
	void OnShieldChanged(const FOnAttributeChangeData& Data);
	void OnMoveSpeedChanged(const FOnAttributeChangeData& Data);
	void OnJumpZVelocityChanged(const FOnAttributeChangeData& Data);

	void OnElimTimerFinished();
	void DropOrDestroyWeapons();

private:
	// Geometric body components (no SkeletalMesh dependency)
	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Visuals")
	TObjectPtr<UStaticMeshComponent> TorsoMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Visuals")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Visuals")
	TObjectPtr<UStaticMeshComponent> VisorMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Visuals")
	TObjectPtr<UStaticMeshComponent> BackpackMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Visuals")
	TObjectPtr<UStaticMeshComponent> CrownMesh;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Weapon")
	TObjectPtr<USceneComponent> WeaponRightHandPoint;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Weapon")
	TObjectPtr<USceneComponent> WeaponBackPoint;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> TorsoDynMat;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> HeadDynMat;

	FLinearColor BaseBodyColor = FLinearColor(0.18f, 0.56f, 0.92f, 1.0f);

	// Replicated combat state
	UPROPERTY(ReplicatedUsing = OnRep_EquippedWeapon)
	TObjectPtr<AGASBlasterWeapon> EquippedWeapon;

	UPROPERTY(ReplicatedUsing = OnRep_SecondaryWeapon)
	TObjectPtr<AGASBlasterWeapon> SecondaryWeapon;

	UPROPERTY(ReplicatedUsing = OnRep_OverlappingWeapon)
	TObjectPtr<AGASBlasterWeapon> OverlappingWeapon;

	UPROPERTY(ReplicatedUsing = OnRep_CarriedAmmo)
	int32 CarriedAmmo = 90;

	UPROPERTY(ReplicatedUsing = OnRep_Eliminated)
	bool bEliminated = false;

	UPROPERTY(ReplicatedUsing = OnRep_LeaderCrown)
	bool bLeaderCrownVisible = false;

	TMap<EGASBlasterWeaponType, int32> ServerCarriedAmmoMap;

	// Input assets (loaded from /Game/GASBlaster/Input/ or runtime fallback)
	UPROPERTY()
	TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Move;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Look;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Jump;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Crouch;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Fire;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Aim;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Reload;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Equip;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Grenade;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_ViewToggle;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_PauseMenu;

	EGASBlasterViewMode CurrentViewMode = EGASBlasterViewMode::ThirdPerson;
	bool bAbilitiesGranted = false;
	bool bAttributesBound = false;
	bool bFireButtonHeld = false;
	bool bLocalAiming = false;
	bool bCrosshairOnTarget = false;
	float AimTargetSyncAccumulator = 0.0f;

	float DefaultFOV = 85.0f;
	float CurrentFOV = 85.0f;
	float CrosshairSpreadPx = 12.0f;
	float CrosshairShootBoost = 0.0f;

	FTimerHandle ElimTimerHandle;
	FTimerHandle HitFlashTimerHandle;
};
