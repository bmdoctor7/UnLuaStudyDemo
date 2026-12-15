// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LuaReflectionGameMode.generated.h"

class ALuaReflectionLabActor;
class SLuaReflectionLabWidget;

/**
 * Dedicated GameMode that spawns the 3D Lua Reflection Lab and attaches its Slate UI.
 */
UCLASS()
class STUDYDEMO_API ALuaReflectionGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALuaReflectionGameMode();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY()
	TObjectPtr<ALuaReflectionLabActor> LabActor;

	TSharedPtr<SLuaReflectionLabWidget> LabWidget;
};
