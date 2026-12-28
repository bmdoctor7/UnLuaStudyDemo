// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterPlayerController.h"
#include "GASBlaster/GASBlasterAbilitySystemComponent.h"
#include "GASBlaster/GASBlasterAttributeSet.h"
#include "GASBlaster/GASBlasterCharacter.h"
#include "GASBlaster/GASBlasterGameMode.h"
#include "GASBlaster/GASBlasterGameState.h"
#include "GASBlaster/GASBlasterGameplayTags.h"
#include "GASBlaster/GASBlasterHUDLayout.h"
#include "GASBlaster/GASBlasterPauseMenu.h"
#include "GASBlaster/GASBlasterPlayerState.h"
#include "GASBlaster/GASBlasterPrimaryLayout.h"
#include "GASBlaster/GASBlasterWeapon.h"
#include "Blueprint/UserWidget.h"
#include "CommonActivatableWidget.h"
#include "CommonInputSettings.h"
#include "Engine/World.h"
#include "ICommonInputModule.h"
#include "Net/UnrealNetwork.h"
#include "UnLuaModule.h"

AGASBlasterPlayerController::AGASBlasterPlayerController()
{
	bShowMouseCursor = false;
	PrimaryLayoutClass = UGASBlasterPrimaryLayout::StaticClass();
	HUDLayoutClass = UGASBlasterHUDLayout::StaticClass();
	PauseMenuClass = UGASBlasterPauseMenu::StaticClass();
}

void AGASBlasterPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGASBlasterPlayerController, MatchState);
}

void AGASBlasterPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IUnLuaModule::Get().IsActive())
	{
		if (UnLua::FLuaEnv* Env = IUnLuaModule::Get().GetEnv(this))
		{
			Env->TryBind(this);
		}
	}

	ServerCheckMatchState();

	if (IsLocalController())
	{
		SetShowMouseCursor(false);
		FInputModeGameOnly GameOnlyMode;
		SetInputMode(GameOnlyMode);

		InitializeCommonUI();
	}

	RefreshCachedBannerAndAnnouncements();
}

void AGASBlasterPlayerController::InitializeCommonUI()
{
	if (PrimaryLayout || !PrimaryLayoutClass)
	{
		return;
	}

	// Ensure CommonInput settings data is loaded even in headless test worlds without a LocalPlayerSubsystem
	ICommonInputModule::GetSettings().LoadData();

	PrimaryLayout = CreateWidget<UGASBlasterPrimaryLayout>(this, PrimaryLayoutClass);
	if (!PrimaryLayout)
	{
		return;
	}

	// AddToPlayerScreen attaches cleanly to THIS LocalPlayer's viewport (Multi-PIE safe).
	// In headless automation tests without a GameViewport, construct and pin the Slate tree directly
	// so CommonUI's UCommonActivatableWidgetStack (MySwitcher) activates/deactivates identically.
	if (GetLocalPlayer() && GetWorld() && GetWorld()->GetGameViewport())
	{
		PrimaryLayout->AddToPlayerScreen(20);
	}
	else
	{
		HeadlessPrimaryLayoutSlate = PrimaryLayout->TakeWidget();
	}

	if (HUDLayoutClass)
	{
		ActiveHUDLayout = PrimaryLayout->PushWidgetToLayerStack<UGASBlasterHUDLayout>(
			GASBlasterTags::UI_Layer_Game.GetTag(),
			HUDLayoutClass);
		if (ActiveHUDLayout)
		{
			ActiveHUDLayout->RefreshFromViewData(BuildHUDViewData());
		}
	}
}

void AGASBlasterPlayerController::TogglePauseMenu()
{
	if (!PrimaryLayout)
	{
		InitializeCommonUI();
	}
	if (!PrimaryLayout || !PauseMenuClass)
	{
		return;
	}

	if (UCommonActivatableWidget* ExistingMenu = PrimaryLayout->GetActiveWidgetInLayer(GASBlasterTags::UI_Layer_Menu.GetTag()))
	{
		ExistingMenu->DeactivateWidget();
	}
	else
	{
		PrimaryLayout->PushWidgetToLayerStack<UGASBlasterPauseMenu>(
			GASBlasterTags::UI_Layer_Menu.GetTag(),
			PauseMenuClass);
	}
}

bool AGASBlasterPlayerController::IsPauseMenuOpen() const
{
	return PrimaryLayout != nullptr && PrimaryLayout->HasActiveMenuWidget();
}

void AGASBlasterPlayerController::NotifyPauseMenuStateChanged(bool bIsOpen)
{
	if (ActiveHUDLayout)
	{
		ActiveHUDLayout->SetCrosshairSuppressed(bIsOpen);
	}

	if (IsLocalController())
	{
		SetShowMouseCursor(bIsOpen);
	}

	if (IUnLuaModule::Get().IsActive())
	{
		OnLuaPauseMenuToggled(bIsOpen);
	}
}

void AGASBlasterPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PrimaryLayout)
	{
		PrimaryLayout->RemoveFromParent();
	}
	HeadlessPrimaryLayoutSlate.Reset();
	PrimaryLayout = nullptr;
	ActiveHUDLayout = nullptr;

	Super::EndPlay(EndPlayReason);
}

void AGASBlasterPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// Sync authoritative MatchState from GameMode so StartMatch() -> RestartPlayer -> OnPossess never sees stale WaitingToStart
	if (HasAuthority())
	{
		if (AGASBlasterGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGASBlasterGameMode>() : nullptr)
		{
			MatchState = GM->GetMatchState();
		}
	}

	if (AGASBlasterCharacter* BlasterChar = Cast<AGASBlasterCharacter>(InPawn))
	{
		const bool bDisable = (MatchState == GASBlasterMatchState::Cooldown || MatchState == MatchState::WaitingToStart);
		BlasterChar->SetGameplayDisabled(bDisable);
	}
}

void AGASBlasterPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();
	if (IsLocalController() && GetWorld())
	{
		ServerRequestServerTime(GetWorld()->GetTimeSeconds());
	}
}

void AGASBlasterPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	CheckTimeSync(DeltaTime);

	// Expire old kill feed entries
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	KillFeedEntries.RemoveAll([Now](const FGASBlasterKillFeedEntry& Entry)
	{
		return Entry.ExpireWorldTime <= Now;
	});

	// Refresh Lua-formatted match banner only when countdown second or state changes
	const int32 CountdownInt = FMath::Max(0, FMath::CeilToInt(ComputeCountdownSeconds()));
	if (CountdownInt != LastFormattedCountdownInt || MatchState != LastFormattedState)
	{
		LastFormattedCountdownInt = CountdownInt;
		LastFormattedState = MatchState;
		RefreshCachedBannerAndAnnouncements();
	}

	// Push one consolidated snapshot per frame into CommonUI HUDLayout
	if (ActiveHUDLayout)
	{
		ActiveHUDLayout->RefreshFromViewData(BuildHUDViewData());
	}
}

void AGASBlasterPlayerController::CheckTimeSync(float DeltaTime)
{
	if (!IsLocalController() || HasAuthority() || !GetWorld())
	{
		return;
	}

	TimeSyncRunningTime += DeltaTime;
	if (TimeSyncRunningTime >= TimeSyncFrequency)
	{
		ServerRequestServerTime(GetWorld()->GetTimeSeconds());
		TimeSyncRunningTime = 0.0f;
	}
}

void AGASBlasterPlayerController::ServerRequestServerTime_Implementation(float TimeOfClientRequest)
{
	const float ServerTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	ClientReportServerTime(TimeOfClientRequest, ServerTime);
}

void AGASBlasterPlayerController::ClientReportServerTime_Implementation(float TimeOfClientRequest, float TimeServerReceivedClientRequest)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	const float RoundTripTime = FMath::Max(0.0f, Now - TimeOfClientRequest);
	SingleTripTime = 0.5f * RoundTripTime;
	const float CurrentServerTime = TimeServerReceivedClientRequest + SingleTripTime;
	ClientServerDelta = CurrentServerTime - Now;
}

float AGASBlasterPlayerController::GetServerTime() const
{
	const float LocalTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	return HasAuthority() ? LocalTime : (LocalTime + ClientServerDelta);
}

void AGASBlasterPlayerController::ServerCheckMatchState_Implementation()
{
	if (AGASBlasterGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGASBlasterGameMode>() : nullptr)
	{
		WarmupTime = GM->WarmupTime;
		MatchTime = GM->MatchTime;
		CooldownTime = GM->CooldownTime;
		LevelStartingTime = GM->LevelStartingTime;
		MatchState = GM->GetMatchState();
		ClientJoinMidgame(MatchState, WarmupTime, MatchTime, CooldownTime, LevelStartingTime);
	}
}

void AGASBlasterPlayerController::ClientJoinMidgame_Implementation(
	FName StateOfMatch,
	float InWarmup,
	float InMatch,
	float InCooldown,
	float InStartingTime)
{
	WarmupTime = InWarmup;
	MatchTime = InMatch;
	CooldownTime = InCooldown;
	LevelStartingTime = InStartingTime;
	MatchState = StateOfMatch;
	HandleMatchStateApplied();
}

void AGASBlasterPlayerController::OnMatchStateSet(FName State)
{
	MatchState = State;
	HandleMatchStateApplied();
}

void AGASBlasterPlayerController::OnRep_MatchState()
{
	HandleMatchStateApplied();
}

void AGASBlasterPlayerController::HandleMatchStateApplied()
{
	if (AGASBlasterCharacter* BlasterChar = Cast<AGASBlasterCharacter>(GetPawn()))
	{
		const bool bDisable = (MatchState == GASBlasterMatchState::Cooldown || MatchState == MatchState::WaitingToStart);
		BlasterChar->SetGameplayDisabled(bDisable);
	}
	RefreshCachedBannerAndAnnouncements();
}

void AGASBlasterPlayerController::BroadcastElim(APlayerState* Attacker, APlayerState* Victim, const FString& FormattedAnnouncement)
{
	ClientElimAnnouncement(Attacker, Victim, FormattedAnnouncement);
}

void AGASBlasterPlayerController::ClientElimAnnouncement_Implementation(
	APlayerState* Attacker,
	APlayerState* Victim,
	const FString& FormattedAnnouncement)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	FGASBlasterKillFeedEntry Entry;
	Entry.FormattedText = FormattedAnnouncement;
	Entry.ExpireWorldTime = Now + 6.0f;
	KillFeedEntries.Add(Entry);
	while (KillFeedEntries.Num() > 4)
	{
		KillFeedEntries.RemoveAt(0);
	}

	OnLuaKillFeedReceived(FormattedAnnouncement);
}

void AGASBlasterPlayerController::SetLuaStatusText(const FString& InStatusText)
{
	CachedLuaStatusText = InStatusText;
}

void AGASBlasterPlayerController::ClientNotifyHitConfirmed_Implementation(const FString& TargetName, float FinalDamage, bool bHeadshot)
{
	if (IUnLuaModule::Get().IsActive())
	{
		OnLuaHitConfirmedNotification(TargetName, FinalDamage, bHeadshot);
	}
	else
	{
		CachedLuaStatusText = bHeadshot
			? FString::Printf(TEXT("Hit: HEADSHOT! %.0f dmg -> %s"), FinalDamage, *TargetName)
			: FString::Printf(TEXT("Hit: %.0f dmg -> %s"), FinalDamage, *TargetName);
	}
}

void AGASBlasterPlayerController::RefreshHUDFromPlayerState()
{
	if (MatchState == GASBlasterMatchState::Cooldown)
	{
		RefreshCachedBannerAndAnnouncements();
	}
	if (ActiveHUDLayout)
	{
		ActiveHUDLayout->RefreshFromViewData(BuildHUDViewData());
	}
}

float AGASBlasterPlayerController::ComputeCountdownSeconds() const
{
	float UseWarmup = WarmupTime;
	float UseMatch = MatchTime;
	float UseCooldown = CooldownTime;
	float UseStart = LevelStartingTime;

	// Prefer replicated GameState match timers when available (immune to BeginPlay order)
	if (const AGASBlasterGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGASBlasterGameState>() : nullptr)
	{
		if (GS->MatchTime > 0.0f)
		{
			UseWarmup = GS->WarmupTime;
			UseMatch = GS->MatchTime;
			UseCooldown = GS->CooldownTime;
			UseStart = GS->LevelStartingTime;
		}
	}

	const float Elapsed = GetServerTime() - UseStart;
	if (MatchState == MatchState::WaitingToStart)
	{
		return FMath::Max(0.0f, UseWarmup - Elapsed);
	}
	if (MatchState == MatchState::InProgress)
	{
		return FMath::Max(0.0f, UseWarmup + UseMatch - Elapsed);
	}
	if (MatchState == GASBlasterMatchState::Cooldown)
	{
		return FMath::Max(0.0f, UseWarmup + UseMatch + UseCooldown - Elapsed);
	}
	return 0.0f;
}

void AGASBlasterPlayerController::RefreshCachedBannerAndAnnouncements()
{
	const int32 SecondsLeft = FMath::Max(0, FMath::CeilToInt(ComputeCountdownSeconds()));
	const FString StateStr = MatchState.IsNone() ? TEXT("WaitingToStart") : MatchState.ToString();
	CachedMatchBanner = ResolveMatchBanner(StateStr, SecondsLeft);

	if (MatchState == MatchState::WaitingToStart)
	{
		CachedCenterAnnouncement = FString::Printf(TEXT("FFA WARMUP\nMatch starts in %d s"), SecondsLeft);
	}
	else if (MatchState == GASBlasterMatchState::Cooldown)
	{
		FString LeaderNames = TEXT("No Winner");
		int32 TopKills = 0;
		if (AGASBlasterGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGASBlasterGameState>() : nullptr)
		{
			TopKills = FMath::RoundToInt(GS->TopScore);
			if (GS->TopScoringPlayers.Num() > 0)
			{
				TArray<FString> Names;
				for (AGASBlasterPlayerState* LeaderPS : GS->TopScoringPlayers)
				{
					if (LeaderPS)
					{
						Names.Add(LeaderPS->GetPlayerName());
					}
				}
				if (Names.Num() > 0)
				{
					LeaderNames = FString::Join(Names, TEXT(" & "));
				}
			}
		}
		CachedCenterAnnouncement = ResolveCooldownSummary(LeaderNames, TopKills);
	}
	else
	{
		CachedCenterAnnouncement.Reset();
	}
}

FString AGASBlasterPlayerController::ResolveMatchBanner(const FString& MatchStateText, int32 SecondsLeft)
{
	if (IUnLuaModule::Get().IsActive())
	{
		const FString LuaBanner = FormatLuaMatchBanner(MatchStateText, SecondsLeft);
		if (!LuaBanner.IsEmpty())
		{
			return LuaBanner;
		}
	}
	return FString::Printf(TEXT("FFA DEATHMATCH  |  %s"), *MatchStateText.ToUpper());
}

FString AGASBlasterPlayerController::ResolveCooldownSummary(const FString& LeaderNames, int32 TopKills)
{
	if (IUnLuaModule::Get().IsActive())
	{
		const FString LuaSummary = FormatLuaCooldownSummary(LeaderNames, TopKills);
		if (!LuaSummary.IsEmpty())
		{
			return LuaSummary;
		}
	}
	return FString::Printf(TEXT("MATCH COMPLETE!\nWinner: %s (%d Kills)\nNext match starting soon..."), *LeaderNames, TopKills);
}

FGASBlasterHUDViewData AGASBlasterPlayerController::BuildHUDViewData() const
{
	FGASBlasterHUDViewData Data;

	const int32 SecLeft = FMath::Max(0, FMath::CeilToInt(ComputeCountdownSeconds()));
	Data.CountdownText = FString::Printf(TEXT("%02d:%02d"), SecLeft / 60, SecLeft % 60);
	Data.MatchBanner = CachedMatchBanner;
	Data.CenterAnnouncement = CachedCenterAnnouncement;
	Data.bShowCenterAnnouncement = !CachedCenterAnnouncement.IsEmpty();
	Data.LuaStatusText = CachedLuaStatusText;

	// PlayerState & GAS Attributes
	if (AGASBlasterPlayerState* PS = GetPlayerState<AGASBlasterPlayerState>())
	{
		Data.Kills = PS->GetKillsInt();
		Data.Defeats = PS->GetDefeats();

		if (UGASBlasterAttributeSet* Attrs = PS->GetAttributeSet())
		{
			Data.Health = Attrs->GetHealth();
			Data.MaxHealth = Attrs->GetMaxHealth();
			Data.Shield = Attrs->GetShield();
			Data.MaxShield = Attrs->GetMaxShield();
		}

		if (UGASBlasterAbilitySystemComponent* ASC = PS->GetGASBlasterASC())
		{
			Data.ActiveGASTagsText = ASC->GetActiveStateBadges();
		}
	}

	// Character & Weapon
	if (AGASBlasterCharacter* Char = Cast<AGASBlasterCharacter>(GetPawn()))
	{
		Data.CarriedAmmo = Char->GetCarriedAmmo();
		Data.CrosshairSpreadPx = Char->GetCrosshairSpreadPx();
		Data.bCrosshairOnTarget = Char->IsCrosshairOnTarget();
		Data.bIsEliminated = Char->IsEliminated();
		Data.ViewModeText = (Char->GetViewMode() == EGASBlasterViewMode::FirstPerson) ? TEXT("1P") : TEXT("3P");

		if (AGASBlasterWeapon* Weapon = Char->GetEquippedWeapon())
		{
			Data.WeaponName = Weapon->GetWeaponSpec().DisplayName;
			Data.WeaponAmmo = Weapon->GetAmmo();
			Data.WeaponMagCapacity = Weapon->GetMagCapacity();
		}
		if (AGASBlasterWeapon* OverlapWeapon = Char->GetOverlappingWeapon())
		{
			Data.OverlapWeaponPrompt = FString::Printf(TEXT("[E] Equip %s"), *OverlapWeapon->GetWeaponSpec().DisplayName);
		}
	}

	// Kill feed
	for (const FGASBlasterKillFeedEntry& Entry : KillFeedEntries)
	{
		Data.KillFeedLines.Add(Entry.FormattedText);
	}

	// Leaderboard & Leader text from GameState
	if (AGASBlasterGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGASBlasterGameState>() : nullptr)
	{
		if (GS->TopScoringPlayers.Num() > 0)
		{
			TArray<FString> LeaderNames;
			for (AGASBlasterPlayerState* LeaderPS : GS->TopScoringPlayers)
			{
				if (LeaderPS)
				{
					LeaderNames.Add(LeaderPS->GetPlayerName());
				}
			}
			Data.LeaderText = FString::Printf(TEXT("Leader: %s (%d Kills)"),
				*FString::Join(LeaderNames, TEXT(", ")),
				FMath::RoundToInt(GS->TopScore));
		}

		for (APlayerState* PS : GS->PlayerArray)
		{
			if (AGASBlasterPlayerState* BlasterPS = Cast<AGASBlasterPlayerState>(PS))
			{
				FGASBlasterLeaderboardRow Row;
				Row.PlayerName = BlasterPS->GetPlayerName();
				Row.Score = BlasterPS->GetKillsInt();
				Row.Defeats = BlasterPS->GetDefeats();
				Row.bIsLeader = GS->TopScoringPlayers.Contains(BlasterPS);
				Row.bIsLocalPlayer = (BlasterPS == PlayerState);
				Data.LeaderboardRows.Add(Row);
			}
		}

		Data.LeaderboardRows.Sort([](const FGASBlasterLeaderboardRow& A, const FGASBlasterLeaderboardRow& B)
		{
			if (A.Score != B.Score)
			{
				return A.Score > B.Score;
			}
			return A.Defeats < B.Defeats;
		});
	}

	return Data;
}
