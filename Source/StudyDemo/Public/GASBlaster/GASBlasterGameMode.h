// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "UnLuaInterface.h"
#include "GASBlasterGameMode.generated.h"

class AGASBlasterCharacter;
class AGASBlasterPlayerController;
class AGASBlasterPlayerState;

/**
 * Free-For-All (FFA) multiplayer shooter GameMode inspired by Blaster (MultiPlayerNetGame),
 * integrated with UE GAS & UnLua.
 */
UCLASS()
class STUDYDEMO_API AGASBlasterGameMode : public AGameMode, public IUnLuaInterface
{
	GENERATED_BODY()

public:
	AGASBlasterGameMode();

	virtual FString GetModuleName_Implementation() const override
	{
		return TEXT("GASBlaster.GameMode.BlasterGameMode");
	}

	virtual void Tick(float DeltaTime) override;
	virtual void Logout(AController* Exiting) override;

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Match")
	float CalculateDamage(AController* Attacker, AController* Victim, float BaseDamage, bool bHeadshot);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Match")
	void PlayerEliminated(
		AGASBlasterCharacter* ElimmedCharacter,
		AGASBlasterPlayerController* VictimController,
		AGASBlasterPlayerController* AttackerController,
		const FString& WeaponName,
		bool bHeadshot);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Match")
	void RequestRespawn(ACharacter* ElimmedCharacter, AController* ElimmedController);

	// UnLua hooks (BlueprintImplementableEvent per UE 5.9 + UnLua native rule)
	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	FGASBlasterMatchConfig GetLuaMatchConfig();

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	float GetLuaCalculatedDamage(float BaseDamage, bool bHeadshot, int32 AttackerKills, int32 VictimKills);

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaMatchStateChanged(const FString& NewStateName);

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	FString FormatLuaElimAnnouncement(const FString& AttackerName, const FString& VictimName, const FString& WeaponName, bool bHeadshot);

	FGASBlasterMatchConfig ResolveMatchConfig();
	FString ResolveElimAnnouncement(const FString& AttackerName, const FString& VictimName, const FString& WeaponName, bool bHeadshot);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "GASBlaster|Match")
	float WarmupTime = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "GASBlaster|Match")
	float MatchTime = 180.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "GASBlaster|Match")
	float CooldownTime = 10.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "GASBlaster|Match")
	float RespawnDelay = 3.0f;

	UPROPERTY(BlueprintReadOnly, Category = "GASBlaster|Match")
	float LevelStartingTime = 0.0f;

	FORCEINLINE float GetCountdownTime() const { return CountdownTime; }

protected:
	virtual void BeginPlay() override;
	virtual void OnMatchStateSet() override;

private:
	float CountdownTime = 0.0f;
	bool bCooldownRestartRequested = false;
};
