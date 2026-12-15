// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LuaReflection/LuaReflectionBridge.h"
#include "LuaReflectionLabActor.generated.h"

class UAstroBotState;
class UCameraComponent;
class UDirectionalLightComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

UENUM()
enum class ELuaMissionPhase : uint8
{
	Idle,
	Moving,
	Repairing,
	Completed,
	Error
};

/**
 * Self-contained 3D diorama and mission controller for the UE Reflection & Lua Lab.
 */
UCLASS()
class STUDYDEMO_API ALuaReflectionLabActor : public AActor
{
	GENERATED_BODY()

public:
	ALuaReflectionLabActor();

	static FString GetDefaultLuaScript();

	void StartRepairDemo(const FString& ScriptCode);
	void ResetDemo();
	void RunInfiniteLoopTest();
	void RunInvalidTypeTest();
	void RunDanglingGCGuardTest();
	void DumpReflectionMetadata();
	void ClearTraceLog();

	UAstroBotState* GetBotState() const { return BotState; }
	ELuaMissionPhase GetMissionPhase() const { return MissionPhase; }
	FString GetPhaseDescription() const;
	const FString& GetLastLuaReturn() const { return LastLuaReturn; }
	const FString& GetLastErrorText() const { return LastErrorText; }
	FString GetTraceLogText() const;

	FSimpleMulticastDelegate OnStateOrLogUpdated;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<UAstroBotState> BotState;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> LabCamera;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UDirectionalLightComponent> KeyLight;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> FillLight;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> TerminalLight;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> BotLight;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> BotPivot;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> TerminalBeaconMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> TargetRingMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BeaconDynMat;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> TargetRingDynMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseShapeMat;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> SphereMesh;

	FLuaReflectionBridge Bridge;
	ELuaMissionPhase MissionPhase = ELuaMissionPhase::Idle;
	FString LastLuaReturn;
	FString LastErrorText;
	TArray<FString> TraceLines;
	float VisualTime = 0.0f;

	void BuildDioramaMeshes();
	UStaticMeshComponent* CreateShapeComponent(const FName& Name, UStaticMesh* Mesh, USceneComponent* Parent,
		const FVector& RelLoc, const FVector& RelScale, const FLinearColor& Color, TObjectPtr<UMaterialInstanceDynamic>* OutDynMat = nullptr);
	void AppendTraceLine(const FString& Line);
	void UpdateVisuals(float DeltaTime);
};
