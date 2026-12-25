// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterGameMode.h"
#include "GASBlaster/GASBlasterCharacter.h"
#include "GASBlaster/GASBlasterGameState.h"
#include "GASBlaster/GASBlasterPlayerController.h"
#include "GASBlaster/GASBlasterPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "UnLuaModule.h"

AGASBlasterGameMode::AGASBlasterGameMode()
{
	bDelayedStart = true;

	DefaultPawnClass = AGASBlasterCharacter::StaticClass();
	PlayerControllerClass = AGASBlasterPlayerController::StaticClass();
	PlayerStateClass = AGASBlasterPlayerState::StaticClass();
	GameStateClass = AGASBlasterGameState::StaticClass();
}

void AGASBlasterGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (IUnLuaModule::Get().IsActive())
	{
		if (UnLua::FLuaEnv* Env = IUnLuaModule::Get().GetEnv(this))
		{
			Env->TryBind(this);
		}
	}

	const FGASBlasterMatchConfig Config = ResolveMatchConfig();
	WarmupTime = FMath::Max(0.5f, Config.WarmupTime);
	MatchTime = FMath::Max(10.0f, Config.MatchTime);
	CooldownTime = FMath::Max(2.0f, Config.CooldownTime);
	RespawnDelay = FMath::Max(0.5f, Config.RespawnDelay);

	LevelStartingTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;

	if (AGASBlasterGameState* GS = GetGameState<AGASBlasterGameState>())
	{
		GS->WarmupTime = WarmupTime;
		GS->MatchTime = MatchTime;
		GS->CooldownTime = CooldownTime;
		GS->LevelStartingTime = LevelStartingTime;
	}

	UE_LOG(LogGASBlaster, Log, TEXT("[GameMode] FFA Match initialized (Warmup=%.1fs Match=%.1fs Cooldown=%.1fs Respawn=%.1fs)"),
		WarmupTime, MatchTime, CooldownTime, RespawnDelay);
}

void AGASBlasterGameMode::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float WorldSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (MatchState == MatchState::WaitingToStart)
	{
		CountdownTime = WarmupTime - (WorldSeconds - LevelStartingTime);
		if (CountdownTime <= 0.0f)
		{
			StartMatch();
		}
	}
	else if (MatchState == MatchState::InProgress)
	{
		CountdownTime = WarmupTime + MatchTime - (WorldSeconds - LevelStartingTime);
		if (CountdownTime <= 0.0f)
		{
			SetMatchState(GASBlasterMatchState::Cooldown);
		}
	}
	else if (MatchState == GASBlasterMatchState::Cooldown)
	{
		CountdownTime = WarmupTime + MatchTime + CooldownTime - (WorldSeconds - LevelStartingTime);
		if (CountdownTime <= 0.0f && !bCooldownRestartRequested)
		{
			bCooldownRestartRequested = true;
			RestartGame();
		}
	}
}

void AGASBlasterGameMode::OnMatchStateSet()
{
	Super::OnMatchStateSet();

	OnLuaMatchStateChanged(MatchState.ToString());

	if (UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (AGASBlasterPlayerController* BlasterPC = Cast<AGASBlasterPlayerController>(*It))
			{
				BlasterPC->OnMatchStateSet(MatchState);
			}
		}
	}
}

void AGASBlasterGameMode::Logout(AController* Exiting)
{
	if (Exiting)
	{
		if (AGASBlasterPlayerState* LeavingPS = Exiting->GetPlayerState<AGASBlasterPlayerState>())
		{
			if (AGASBlasterGameState* GS = GetGameState<AGASBlasterGameState>())
			{
				GS->RemovePlayerFromTopScore(LeavingPS);

				// Grant leader crown to newly promoted leader(s) after previous leader disconnected
				for (AGASBlasterPlayerState* NewLeaderPS : GS->TopScoringPlayers)
				{
					if (NewLeaderPS)
					{
						if (AGASBlasterCharacter* LeaderChar = Cast<AGASBlasterCharacter>(NewLeaderPS->GetPawn()))
						{
							LeaderChar->SetLeaderCrown(true);
						}
					}
				}
			}
		}
	}
	Super::Logout(Exiting);
}

float AGASBlasterGameMode::CalculateDamage(AController* Attacker, AController* Victim, float BaseDamage, bool bHeadshot)
{
	int32 AttackerKills = 0;
	int32 VictimKills = 0;
	if (Attacker)
	{
		if (AGASBlasterPlayerState* AttackerPS = Attacker->GetPlayerState<AGASBlasterPlayerState>())
		{
			AttackerKills = AttackerPS->GetKillsInt();
		}
	}
	if (Victim)
	{
		if (AGASBlasterPlayerState* VictimPS = Victim->GetPlayerState<AGASBlasterPlayerState>())
		{
			VictimKills = VictimPS->GetKillsInt();
		}
	}
	if (IUnLuaModule::Get().IsActive())
	{
		const float LuaDmg = GetLuaCalculatedDamage(BaseDamage, bHeadshot, AttackerKills, VictimKills);
		if (LuaDmg > 0.0f)
		{
			return LuaDmg;
		}
	}
	return BaseDamage;
}

void AGASBlasterGameMode::PlayerEliminated(
	AGASBlasterCharacter* ElimmedCharacter,
	AGASBlasterPlayerController* VictimController,
	AGASBlasterPlayerController* AttackerController,
	const FString& WeaponName,
	bool bHeadshot)
{
	AGASBlasterPlayerState* AttackerPS = AttackerController ? AttackerController->GetPlayerState<AGASBlasterPlayerState>() : nullptr;
	AGASBlasterPlayerState* VictimPS = VictimController ? VictimController->GetPlayerState<AGASBlasterPlayerState>() : nullptr;
	AGASBlasterGameState* BlasterGS = GetGameState<AGASBlasterGameState>();

	if (AttackerPS && AttackerPS != VictimPS && BlasterGS)
	{
		TArray<AGASBlasterPlayerState*> PreviousLeaders;
		for (AGASBlasterPlayerState* LeadPS : BlasterGS->TopScoringPlayers)
		{
			PreviousLeaders.Add(LeadPS);
		}

		AttackerPS->AddToScore(1.0f);
		BlasterGS->UpdateTopScore(AttackerPS);

		// Grant crown to new leader(s)
		if (BlasterGS->TopScoringPlayers.Contains(AttackerPS))
		{
			if (AGASBlasterCharacter* LeaderChar = Cast<AGASBlasterCharacter>(AttackerPS->GetPawn()))
			{
				LeaderChar->SetLeaderCrown(true);
			}
		}

		// Remove crown from players who lost the lead
		for (AGASBlasterPlayerState* PrevLeader : PreviousLeaders)
		{
			if (PrevLeader && !BlasterGS->TopScoringPlayers.Contains(PrevLeader))
			{
				if (AGASBlasterCharacter* LoserChar = Cast<AGASBlasterCharacter>(PrevLeader->GetPawn()))
				{
					LoserChar->SetLeaderCrown(false);
				}
			}
		}
	}

	if (VictimPS)
	{
		VictimPS->AddToDefeats(1);
	}

	if (ElimmedCharacter)
	{
		ElimmedCharacter->Elim(RespawnDelay);
	}

	const FString AttackerName = AttackerPS ? AttackerPS->GetPlayerName() : TEXT("Arena");
	const FString VictimName = VictimPS ? VictimPS->GetPlayerName() : (ElimmedCharacter ? ElimmedCharacter->GetName() : TEXT("Player"));
	const FString FormattedAnnouncement = ResolveElimAnnouncement(AttackerName, VictimName, WeaponName, bHeadshot);

	if (UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (AGASBlasterPlayerController* BlasterPC = Cast<AGASBlasterPlayerController>(*It))
			{
				BlasterPC->BroadcastElim(AttackerPS, VictimPS, FormattedAnnouncement);
			}
		}
	}
}

void AGASBlasterGameMode::RequestRespawn(ACharacter* ElimmedCharacter, AController* ElimmedController)
{
	if (ElimmedCharacter)
	{
		ElimmedCharacter->Reset();
		ElimmedCharacter->Destroy();
	}

	if (!ElimmedController)
	{
		return;
	}

	TArray<AActor*> PlayerStarts;
	UGameplayStatics::GetAllActorsOfClass(this, APlayerStart::StaticClass(), PlayerStarts);
	if (PlayerStarts.Num() > 0)
	{
		const int32 Selection = FMath::RandRange(0, PlayerStarts.Num() - 1);
		RestartPlayerAtPlayerStart(ElimmedController, PlayerStarts[Selection]);
	}
	else
	{
		RestartPlayer(ElimmedController);
	}
}

FGASBlasterMatchConfig AGASBlasterGameMode::ResolveMatchConfig()
{
	if (IUnLuaModule::Get().IsActive())
	{
		const FGASBlasterMatchConfig LuaCfg = GetLuaMatchConfig();
		if (LuaCfg.bFromLua)
		{
			return LuaCfg;
		}
	}
	return FGASBlasterMatchConfig();
}

FString AGASBlasterGameMode::ResolveElimAnnouncement(
	const FString& AttackerName,
	const FString& VictimName,
	const FString& WeaponName,
	bool bHeadshot)
{
	if (IUnLuaModule::Get().IsActive())
	{
		const FString LuaText = FormatLuaElimAnnouncement(AttackerName, VictimName, WeaponName, bHeadshot);
		if (!LuaText.IsEmpty())
		{
			return LuaText;
		}
	}
	if (AttackerName == VictimName)
	{
		return FString::Printf(TEXT("%s eliminated themselves"), *VictimName);
	}
	return FString::Printf(TEXT("%s [%s%s] %s"),
		*AttackerName,
		*WeaponName,
		bHeadshot ? TEXT(" HEADSHOT") : TEXT(""),
		*VictimName);
}
