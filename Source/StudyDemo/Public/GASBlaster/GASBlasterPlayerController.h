// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "UnLuaInterface.h"
#include "GASBlasterPlayerController.generated.h"

class AGASBlasterGameMode;
class AGASBlasterPlayerState;
class UGASBlasterHUDLayout;
class UGASBlasterPauseMenu;
class UGASBlasterPrimaryLayout;

UCLASS()
class STUDYDEMO_API AGASBlasterPlayerController : public APlayerController, public IUnLuaInterface
{
	GENERATED_BODY()

public:
	AGASBlasterPlayerController();

	virtual FString GetModuleName_Implementation() const override
	{
		return TEXT("GASBlaster.UI.BlasterHUDController");
	}

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void ReceivedPlayer() override;

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Match")
	void OnMatchStateSet(FName State);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Match")
	void BroadcastElim(APlayerState* Attacker, APlayerState* Victim, const FString& FormattedAnnouncement);

	UFUNCTION(BlueprintPure, Category = "GASBlaster|Time")
	float GetServerTime() const;

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|HUD")
	void SetLuaStatusText(const FString& InStatusText);

	UFUNCTION(Client, Unreliable)
	void ClientNotifyHitConfirmed(const FString& TargetName, float FinalDamage, bool bHeadshot);

	// Lyra-style CommonUI lifecycle & menu routing
	UFUNCTION(BlueprintCallable, Category = "GASBlaster|UI")
	void InitializeCommonUI();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|UI")
	void TogglePauseMenu();

	UFUNCTION(BlueprintPure, Category = "GASBlaster|UI")
	bool IsPauseMenuOpen() const;

	void NotifyPauseMenuStateChanged(bool bIsOpen);

	FORCEINLINE UGASBlasterPrimaryLayout* GetPrimaryLayout() const { return PrimaryLayout; }
	FORCEINLINE UGASBlasterHUDLayout* GetActiveHUDLayout() const { return ActiveHUDLayout; }

	void RefreshHUDFromPlayerState();
	FGASBlasterHUDViewData BuildHUDViewData() const;

	// UnLua hooks (BlueprintImplementableEvent per UE 5.9 + UnLua native rule)
	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	FString FormatLuaMatchBanner(const FString& MatchStateText, int32 SecondsLeft);

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	FString FormatLuaCooldownSummary(const FString& LeaderNames, int32 TopKills);

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaKillFeedReceived(const FString& AnnouncementText);

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaHitConfirmedNotification(const FString& TargetName, float FinalDamage, bool bHeadshot);

	UFUNCTION(BlueprintImplementableEvent, Category = "GASBlaster|Lua")
	void OnLuaPauseMenuToggled(bool bIsOpen);

	FString ResolveMatchBanner(const FString& MatchStateText, int32 SecondsLeft);
	FString ResolveCooldownSummary(const FString& LeaderNames, int32 TopKills);

	UPROPERTY(BlueprintReadOnly, Category = "GASBlaster|Time")
	float SingleTripTime = 0.0f;

	FORCEINLINE FName GetCurrentMatchState() const { return MatchState; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPossess(APawn* InPawn) override;

	UFUNCTION(Client, Reliable)
	void ClientElimAnnouncement(APlayerState* Attacker, APlayerState* Victim, const FString& FormattedAnnouncement);

	UFUNCTION(Server, Reliable)
	void ServerRequestServerTime(float TimeOfClientRequest);

	UFUNCTION(Client, Reliable)
	void ClientReportServerTime(float TimeOfClientRequest, float TimeServerReceivedClientRequest);

	UFUNCTION(Server, Reliable)
	void ServerCheckMatchState();

	UFUNCTION(Client, Reliable)
	void ClientJoinMidgame(FName StateOfMatch, float InWarmup, float InMatch, float InCooldown, float InStartingTime);

	UFUNCTION()
	void OnRep_MatchState();

	void HandleMatchStateApplied();
	void CheckTimeSync(float DeltaTime);
	float ComputeCountdownSeconds() const;
	void RefreshCachedBannerAndAnnouncements();

private:
	UPROPERTY(ReplicatedUsing = OnRep_MatchState)
	FName MatchState = NAME_None;

	float WarmupTime = 5.0f;
	float MatchTime = 180.0f;
	float CooldownTime = 10.0f;
	float LevelStartingTime = 0.0f;

	float ClientServerDelta = 0.0f;
	float TimeSyncFrequency = 5.0f;
	float TimeSyncRunningTime = 0.0f;

	FString CachedMatchBanner = TEXT("FFA | WAITING");
	FString CachedCenterAnnouncement;
	FString CachedLuaStatusText = TEXT("UnLua + GAS Ready");
	int32 LastFormattedCountdownInt = -1;
	FName LastFormattedState = NAME_None;

	TArray<FGASBlasterKillFeedEntry> KillFeedEntries;

	// CommonUI widget classes (C++ defaults work out-of-the-box; overrideable by Blueprint subclasses)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GASBlaster|UI", meta = (AllowPrivateAccess = "true"))
	TSubclassOf<UGASBlasterPrimaryLayout> PrimaryLayoutClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GASBlaster|UI", meta = (AllowPrivateAccess = "true"))
	TSubclassOf<UGASBlasterHUDLayout> HUDLayoutClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GASBlaster|UI", meta = (AllowPrivateAccess = "true"))
	TSubclassOf<UGASBlasterPauseMenu> PauseMenuClass;

	UPROPERTY(Transient)
	TObjectPtr<UGASBlasterPrimaryLayout> PrimaryLayout;

	UPROPERTY(Transient)
	TObjectPtr<UGASBlasterHUDLayout> ActiveHUDLayout;

	// Holds PrimaryLayout's Slate tree alive only in headless automation tests where no GameViewport exists
	TSharedPtr<SWidget> HeadlessPrimaryLayoutSlate;
};
