// Copyright Epic Games, Inc. All Rights Reserved.

#include "LuaReflection/AstroBotState.h"

UAstroBotState::UAstroBotState()
{
	ResetToDefault();
}

FString UAstroBotState::MoveTo(float X, float Y)
{
	TargetX = FMath::Clamp(X, -350.0f, 350.0f);
	TargetY = FMath::Clamp(Y, -260.0f, 260.0f);
	bMoving = true;
	bRepairing = false;
	StatusText = FString::Printf(TEXT("移动中 -> (%.0f, %.0f)"), TargetX, TargetY);
	return FString::Printf(TEXT("已下达移动命令 -> (%.0f, %.0f)"), TargetX, TargetY);
}

FString UAstroBotState::Repair()
{
	const float Dist = FVector2D::Distance(FVector2D(PosX, PosY), FVector2D(TerminalX, TerminalY));
	if (Dist <= RepairRange)
	{
		bMoving = false;
		bRepairing = true;
		StatusText = TEXT("维修中");
		return TEXT("开始维修终端设备");
	}

	return TEXT("距离终端过远，请先 MoveTo(240, 160)");
}

FString UAstroBotState::ResetState()
{
	ResetToDefault();
	return TEXT("状态已重置");
}

void UAstroBotState::ResetToDefault()
{
	MoveSpeed = 120.0f;
	bMoving = false;
	bRepairing = false;
	bRepaired = false;
	RepairProgress = 0.0f;
	PosX = StartX;
	PosY = StartY;
	TargetX = TerminalX;
	TargetY = TerminalY;
	StatusText = TEXT("设备故障 · 等待指令");
}

bool UAstroBotState::StepMove(float DeltaTime)
{
	if (!bMoving)
	{
		return false;
	}

	const FVector2D Current(PosX, PosY);
	const FVector2D Target(TargetX, TargetY);
	const FVector2D Delta = Target - Current;
	const float Dist = Delta.Size();

	if (Dist <= ArrivalTolerance)
	{
		PosX = TargetX;
		PosY = TargetY;
		bMoving = false;
		StatusText = TEXT("已抵达目标点");
		return true;
	}

	const float ClampedSpeed = FMath::Clamp(MoveSpeed, 10.0f, 800.0f);
	const float StepDist = ClampedSpeed * DeltaTime;
	if (StepDist >= Dist)
	{
		PosX = TargetX;
		PosY = TargetY;
		bMoving = false;
		StatusText = TEXT("已抵达目标点");
		return true;
	}

	const FVector2D Next = Current + (Delta / Dist) * StepDist;
	PosX = Next.X;
	PosY = Next.Y;
	return false;
}

bool UAstroBotState::StepRepair(float DeltaTime)
{
	if (!bRepairing)
	{
		return false;
	}

	RepairProgress = FMath::Clamp(RepairProgress + RepairRatePerSec * DeltaTime, 0.0f, 100.0f);
	if (RepairProgress >= 100.0f)
	{
		RepairProgress = 100.0f;
		bRepairing = false;
		bRepaired = true;
		StatusText = TEXT("设备已恢复");
		return true;
	}

	return false;
}
