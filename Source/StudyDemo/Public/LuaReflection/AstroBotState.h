// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "AstroBotState.generated.h"

/**
 * Reflected UObject subject manipulated by Lua via FProperty and UFunction/ProcessEvent.
 */
UCLASS()
class STUDYDEMO_API UAstroBotState : public UObject
{
	GENERATED_BODY()

public:
	static constexpr float TerminalX = 240.0f;
	static constexpr float TerminalY = 160.0f;
	static constexpr float StartX = -180.0f;
	static constexpr float StartY = -120.0f;
	static constexpr float ArrivalTolerance = 8.0f;
	static constexpr float RepairRange = 65.0f;
	static constexpr float RepairRatePerSec = 38.0f;

	UAstroBotState();

	UPROPERTY()
	float MoveSpeed = 120.0f;

	UPROPERTY()
	bool bMoving = false;

	UPROPERTY()
	bool bRepairing = false;

	UPROPERTY()
	bool bRepaired = false;

	UPROPERTY()
	float RepairProgress = 0.0f;

	UPROPERTY()
	float PosX = StartX;

	UPROPERTY()
	float PosY = StartY;

	UPROPERTY()
	float TargetX = TerminalX;

	UPROPERTY()
	float TargetY = TerminalY;

	UPROPERTY()
	FString StatusText;

	UFUNCTION()
	FString MoveTo(float X, float Y);

	UFUNCTION()
	FString Repair();

	UFUNCTION()
	FString ResetState();

	void ResetToDefault();
	bool StepMove(float DeltaTime);
	bool StepRepair(float DeltaTime);
};
