// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterGameState.h"
#include "GASBlaster/GASBlasterPlayerState.h"
#include "Net/UnrealNetwork.h"

void AGASBlasterGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AGASBlasterGameState, TopScoringPlayers);
	DOREPLIFETIME(AGASBlasterGameState, TopScore);
	DOREPLIFETIME(AGASBlasterGameState, WarmupTime);
	DOREPLIFETIME(AGASBlasterGameState, MatchTime);
	DOREPLIFETIME(AGASBlasterGameState, CooldownTime);
	DOREPLIFETIME(AGASBlasterGameState, LevelStartingTime);
}

void AGASBlasterGameState::UpdateTopScore(AGASBlasterPlayerState* ScoringPlayer)
{
	if (!ScoringPlayer)
	{
		return;
	}

	const float PlayerScore = ScoringPlayer->GetScore();
	if (TopScoringPlayers.Num() == 0)
	{
		TopScoringPlayers.Add(ScoringPlayer);
		TopScore = PlayerScore;
	}
	else if (FMath::IsNearlyEqual(PlayerScore, TopScore))
	{
		TopScoringPlayers.AddUnique(ScoringPlayer);
	}
	else if (PlayerScore > TopScore)
	{
		TopScoringPlayers.Empty();
		TopScoringPlayers.Add(ScoringPlayer);
		TopScore = PlayerScore;
	}
}

void AGASBlasterGameState::RemovePlayerFromTopScore(AGASBlasterPlayerState* LeavingPlayer)
{
	if (!LeavingPlayer)
	{
		return;
	}
	TopScoringPlayers.Remove(LeavingPlayer);
	if (TopScoringPlayers.Num() == 0)
	{
		TopScore = 0.0f;
		for (APlayerState* PS : PlayerArray)
		{
			if (AGASBlasterPlayerState* BlasterPS = Cast<AGASBlasterPlayerState>(PS))
			{
				if (BlasterPS != LeavingPlayer && BlasterPS->GetScore() > 0.0f)
				{
					UpdateTopScore(BlasterPS);
				}
			}
		}
	}
}
