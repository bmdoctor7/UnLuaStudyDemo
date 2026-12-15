// Copyright Epic Games, Inc. All Rights Reserved.

#include "LuaReflection/LuaReflectionGameMode.h"
#include "LuaReflection/LuaReflectionLabActor.h"
#include "LuaReflection/SLuaReflectionLabWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

ALuaReflectionGameMode::ALuaReflectionGameMode()
{
	DefaultPawnClass = nullptr;
}

void ALuaReflectionGameMode::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<ALuaReflectionLabActor> It(World); It; ++It)
	{
		LabActor = *It;
		break;
	}

	if (!LabActor)
	{
		LabActor = World->SpawnActor<ALuaReflectionLabActor>(ALuaReflectionLabActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	}

	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (LabActor)
		{
			PC->SetViewTarget(LabActor);
		}
		PC->SetShowMouseCursor(true);
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(InputMode);
	}

	if (GEngine && GEngine->GameViewport && LabActor)
	{
		LabWidget = SNew(SLuaReflectionLabWidget).LabActor(LabActor);
		GEngine->GameViewport->AddViewportWidgetContent(LabWidget.ToSharedRef(), 10);
	}
}

void ALuaReflectionGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GEngine && GEngine->GameViewport && LabWidget.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(LabWidget.ToSharedRef());
	}
	LabWidget.Reset();

	Super::EndPlay(EndPlayReason);
}
