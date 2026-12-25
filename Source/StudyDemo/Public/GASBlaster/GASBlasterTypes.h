// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GASBlasterTypes.generated.h"

STUDYDEMO_API DECLARE_LOG_CATEGORY_EXTERN(LogGASBlaster, Log, All);

namespace GASBlasterMatchState
{
	extern STUDYDEMO_API const FName Cooldown;
}

UENUM(BlueprintType)
enum class EGASBlasterWeaponType : uint8
{
	AssaultRifle   UMETA(DisplayName = "Assault Rifle"),
	PlasmaLauncher UMETA(DisplayName = "Plasma Launcher"),
	Shotgun        UMETA(DisplayName = "Shotgun")
};

UENUM(BlueprintType)
enum class EGASBlasterWeaponState : uint8
{
	Initial           UMETA(DisplayName = "Initial"),
	Equipped          UMETA(DisplayName = "Equipped"),
	EquippedSecondary UMETA(DisplayName = "Equipped Secondary"),
	Dropped           UMETA(DisplayName = "Dropped")
};

UENUM(BlueprintType)
enum class EGASBlasterFireType : uint8
{
	HitScan    UMETA(DisplayName = "HitScan"),
	Projectile UMETA(DisplayName = "Projectile"),
	Shotgun    UMETA(DisplayName = "Shotgun")
};

UENUM(BlueprintType)
enum class EGASBlasterViewMode : uint8
{
	ThirdPerson UMETA(DisplayName = "Third Person"),
	FirstPerson UMETA(DisplayName = "First Person")
};

UENUM(BlueprintType)
enum class EGASBlasterPickupType : uint8
{
	Health UMETA(DisplayName = "Health"),
	Shield UMETA(DisplayName = "Shield"),
	Speed  UMETA(DisplayName = "Speed"),
	Jump   UMETA(DisplayName = "Jump"),
	Ammo   UMETA(DisplayName = "Ammo")
};

USTRUCT(BlueprintType)
struct STUDYDEMO_API FGASBlasterWeaponSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	FString DisplayName = TEXT("Assault Rifle");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EGASBlasterFireType FireType = EGASBlasterFireType::HitScan;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float Damage = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float HeadshotMultiplier = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float FireDelay = 0.14f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	int32 MagCapacity = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	int32 DefaultCarriedAmmo = 90;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	bool bAutomatic = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	bool bUseScatter = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float ScatterSphereRadius = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	int32 PelletCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float ZoomedFOV = 52.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float ProjectileSpeed = 2400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float SplashRadius = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	FLinearColor AccentColor = FLinearColor(0.15f, 0.78f, 0.95f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	bool bFromLua = false;
};

USTRUCT(BlueprintType)
struct STUDYDEMO_API FGASBlasterMatchConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match")
	float WarmupTime = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match")
	float MatchTime = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match")
	float CooldownTime = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match")
	float RespawnDelay = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match")
	bool bFromLua = false;
};

USTRUCT(BlueprintType)
struct STUDYDEMO_API FGASBlasterKillFeedEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	FString FormattedText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	float ExpireWorldTime = 0.0f;
};

USTRUCT(BlueprintType)
struct STUDYDEMO_API FGASBlasterLeaderboardRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	FString PlayerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	int32 Score = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	int32 Defeats = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	bool bIsLeader = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	bool bIsLocalPlayer = false;
};
