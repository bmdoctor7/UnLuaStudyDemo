// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "GASBlasterGameState.generated.h"

class AGASBlasterPlayerState;

UCLASS()
class STUDYDEMO_API AGASBlasterGameState : public AGameState
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void UpdateTopScore(AGASBlasterPlayerState* ScoringPlayer);
	void RemovePlayerFromTopScore(AGASBlasterPlayerState* LeavingPlayer);

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "GASBlaster|Match")
	TArray<TObjectPtr<AGASBlasterPlayerState>> TopScoringPlayers;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "GASBlaster|Match")
	float TopScore = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "GASBlaster|Match")
	float WarmupTime = 5.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "GASBlaster|Match")
	float MatchTime = 180.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "GASBlaster|Match")
	float CooldownTime = 10.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "GASBlaster|Match")
	float LevelStartingTime = 0.0f;
};
