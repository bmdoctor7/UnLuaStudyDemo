// Copyright Epic Games, Inc. All Rights Reserved.

#include "LuaReflection/LuaReflectionLabActor.h"
#include "LuaReflection/AstroBotState.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ALuaReflectionLabActor::ALuaReflectionLabActor()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	// Position camera so the full 3D lab sits cleanly in the left viewport area (right side hosts Slate UI).
	LabCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("LabCamera"));
	LabCamera->SetupAttachment(SceneRoot);
	const FVector LookTarget(165.0f, 35.0f, 20.0f);
	const float YawRad = FMath::DegreesToRadians(-125.0f);
	const float PitchRad = FMath::DegreesToRadians(46.0f);
	const float Dist = 1220.0f;
	const float HorizDist = Dist * FMath::Cos(PitchRad);
	const FVector InitialCamLoc = LookTarget + FVector(
		HorizDist * FMath::Cos(YawRad),
		HorizDist * FMath::Sin(YawRad),
		Dist * FMath::Sin(PitchRad));
	LabCamera->SetRelativeLocation(InitialCamLoc);
	LabCamera->SetRelativeRotation((LookTarget - InitialCamLoc).Rotation());
	LabCamera->SetFieldOfView(54.0f);

	KeyLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("KeyLight"));
	KeyLight->SetupAttachment(SceneRoot);
	KeyLight->SetRelativeRotation(FRotator(-55.0f, 35.0f, 0.0f));
	KeyLight->SetIntensity(2.6f);
	KeyLight->SetLightColor(FLinearColor(0.92f, 0.95f, 1.0f));

	FillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(SceneRoot);
	FillLight->SetRelativeLocation(FVector(-120.0f, -80.0f, 380.0f));
	FillLight->SetIntensity(6000.0f);
	FillLight->SetAttenuationRadius(1500.0f);
	FillLight->SetLightColor(FLinearColor(0.65f, 0.78f, 1.0f));

	TerminalLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TerminalLight"));
	TerminalLight->SetupAttachment(SceneRoot);
	TerminalLight->SetRelativeLocation(FVector(UAstroBotState::TerminalX, UAstroBotState::TerminalY, 130.0f));
	TerminalLight->SetIntensity(9000.0f);
	TerminalLight->SetAttenuationRadius(450.0f);
	TerminalLight->SetLightColor(FLinearColor(0.68f, 0.25f, 1.0f));

	BotPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BotPivot"));
	BotPivot->SetupAttachment(SceneRoot);
	BotPivot->SetRelativeLocation(FVector(UAstroBotState::StartX, UAstroBotState::StartY, 0.0f));

	BotLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BotLight"));
	BotLight->SetupAttachment(BotPivot);
	BotLight->SetRelativeLocation(FVector(0.0f, 0.0f, 95.0f));
	BotLight->SetIntensity(2200.0f);
	BotLight->SetAttenuationRadius(260.0f);
	BotLight->SetLightColor(FLinearColor(0.85f, 0.92f, 1.0f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		CubeMesh = CubeFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())
	{
		CylinderMesh = CylinderFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereFinder.Succeeded())
	{
		SphereMesh = SphereFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (MatFinder.Succeeded())
	{
		BaseShapeMat = MatFinder.Object;
	}
}

FString ALuaReflectionLabActor::GetDefaultLuaScript()
{
	return TEXT(
		"-- 直接修改这里的 Lua 脚本（例如把 MoveSpeed 改成 60 或 260），再点“开始维修演示”即可生效\n"
		"function OnMission(event)\n"
		"    if event == \"fault\" then\n"
		"        -- ① 通过 __newindex 写入 C++ FFloatProperty (MoveSpeed)\n"
		"        bot.MoveSpeed = 120\n"
		"        -- ② 通过 __index + UFunction::ProcessEvent 调用 C++ 方法\n"
		"        return bot:MoveTo(240, 160)\n"
		"    elseif event == \"arrived\" then\n"
		"        print(\"Lua 收到 arrived 回调，当前位置:\", bot.PosX, bot.PosY)\n"
		"        return bot:Repair()\n"
		"    elseif event == \"done\" then\n"
		"        print(\"维修完成，bRepaired =\", bot.bRepaired)\n"
		"        return \"设备已恢复，任务闭环\"\n"
		"    end\n"
		"    return \"未知事件: \" .. tostring(event)\n"
		"end\n"
	);
}

void ALuaReflectionLabActor::BeginPlay()
{
	Super::BeginPlay();

	BuildDioramaMeshes();

	BotState = NewObject<UAstroBotState>(this);

	Bridge.OnTraceLog = [this](const FString& Line)
	{
		AppendTraceLine(Line);
	};

	if (Bridge.Initialize())
	{
		Bridge.BindGlobalObject(TEXT("bot"), BotState);
	}

	LastLuaReturn = TEXT("等待运行");
	LastErrorText = TEXT("无");
	UpdateVisuals(0.0f);
	OnStateOrLogUpdated.Broadcast();
}

void ALuaReflectionLabActor::BuildDioramaMeshes()
{
	if (!CubeMesh || !CylinderMesh || !SphereMesh || !BaseShapeMat)
	{
		return;
	}

	// Dark lab floor
	CreateShapeComponent(TEXT("LabFloor"), CubeMesh, SceneRoot,
		FVector(40.0f, 20.0f, -10.0f), FVector(8.6f, 6.2f, 0.2f), FLinearColor(0.045f, 0.055f, 0.075f));

	// Subtle grid lines across the floor
	for (int32 i = -3; i <= 3; ++i)
	{
		const FName LineName(*FString::Printf(TEXT("GridX_%d"), i + 3));
		CreateShapeComponent(LineName, CubeMesh, SceneRoot,
			FVector(40.0f, 20.0f + i * 90.0f, 0.5f), FVector(8.4f, 0.025f, 0.01f), FLinearColor(0.09f, 0.13f, 0.19f));
	}
	for (int32 i = -4; i <= 4; ++i)
	{
		const FName LineName(*FString::Printf(TEXT("GridY_%d"), i + 4));
		CreateShapeComponent(LineName, CubeMesh, SceneRoot,
			FVector(40.0f + i * 95.0f, 20.0f, 0.5f), FVector(0.025f, 6.0f, 0.01f), FLinearColor(0.09f, 0.13f, 0.19f));
	}

	// Start pad
	CreateShapeComponent(TEXT("StartPad"), CylinderMesh, SceneRoot,
		FVector(UAstroBotState::StartX, UAstroBotState::StartY, 1.5f), FVector(0.75f, 0.75f, 0.03f), FLinearColor(0.14f, 0.20f, 0.28f));

	// Target glowing ring pad
	TargetRingMesh = CreateShapeComponent(TEXT("TargetRing"), CylinderMesh, SceneRoot,
		FVector(UAstroBotState::TerminalX, UAstroBotState::TerminalY, 2.0f), FVector(1.05f, 1.05f, 0.04f),
		FLinearColor(0.15f, 0.75f, 0.95f), &TargetRingDynMat);

	// Terminal console near target
	const FVector TermBaseLoc(UAstroBotState::TerminalX + 42.0f, UAstroBotState::TerminalY + 38.0f, 0.0f);
	CreateShapeComponent(TEXT("TerminalBase"), CubeMesh, SceneRoot,
		TermBaseLoc + FVector(0.0f, 0.0f, 10.0f), FVector(0.65f, 0.55f, 0.20f), FLinearColor(0.14f, 0.16f, 0.22f));
	CreateShapeComponent(TEXT("TerminalBody"), CubeMesh, SceneRoot,
		TermBaseLoc + FVector(0.0f, 0.0f, 52.0f), FVector(0.45f, 0.35f, 0.75f), FLinearColor(0.20f, 0.23f, 0.30f));
	CreateShapeComponent(TEXT("TerminalScreen"), CubeMesh, SceneRoot,
		TermBaseLoc + FVector(-16.0f, 0.0f, 62.0f), FVector(0.18f, 0.28f, 0.28f), FLinearColor(0.05f, 0.12f, 0.20f));
	TerminalBeaconMesh = CreateShapeComponent(TEXT("TerminalBeacon"), SphereMesh, SceneRoot,
		TermBaseLoc + FVector(0.0f, 0.0f, 102.0f), FVector(0.24f, 0.24f, 0.24f),
		FLinearColor(0.68f, 0.25f, 1.0f), &BeaconDynMat);

	// Stylized astronaut / bot attached to BotPivot
	CreateShapeComponent(TEXT("BotTorso"), CylinderMesh, BotPivot,
		FVector(0.0f, 0.0f, 24.0f), FVector(0.32f, 0.32f, 0.44f), FLinearColor(0.88f, 0.91f, 0.96f));
	CreateShapeComponent(TEXT("BotBackpack"), CubeMesh, BotPivot,
		FVector(-16.0f, 0.0f, 28.0f), FVector(0.16f, 0.24f, 0.30f), FLinearColor(0.55f, 0.62f, 0.72f));
	CreateShapeComponent(TEXT("BotHelmet"), SphereMesh, BotPivot,
		FVector(0.0f, 0.0f, 56.0f), FVector(0.28f, 0.28f, 0.28f), FLinearColor(0.95f, 0.97f, 1.0f));
	CreateShapeComponent(TEXT("BotVisor"), CubeMesh, BotPivot,
		FVector(12.0f, 0.0f, 57.0f), FVector(0.12f, 0.18f, 0.12f), FLinearColor(0.10f, 0.55f, 0.95f));
}

UStaticMeshComponent* ALuaReflectionLabActor::CreateShapeComponent(const FName& Name, UStaticMesh* Mesh, USceneComponent* Parent,
	const FVector& RelLoc, const FVector& RelScale, const FLinearColor& Color, TObjectPtr<UMaterialInstanceDynamic>* OutDynMat)
{
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, Name);
	Comp->SetStaticMesh(Mesh);
	Comp->SetupAttachment(Parent);
	Comp->SetRelativeLocation(RelLoc);
	Comp->SetRelativeScale3D(RelScale);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->RegisterComponent();

	UMaterialInstanceDynamic* DynMat = UMaterialInstanceDynamic::Create(BaseShapeMat, this);
	if (DynMat)
	{
		DynMat->SetVectorParameterValue(TEXT("Color"), Color);
		Comp->SetMaterial(0, DynMat);
	}

	if (OutDynMat)
	{
		*OutDynMat = DynMat;
	}
	return Comp;
}

void ALuaReflectionLabActor::StartRepairDemo(const FString& ScriptCode)
{
	if (!BotState)
	{
		return;
	}

	BotState->ResetToDefault();
	LastErrorText = TEXT("无");
	LastLuaReturn = TEXT("执行中...");
	MissionPhase = ELuaMissionPhase::Idle;

	AppendTraceLine(TEXT("----------------------------------------"));
	AppendTraceLine(TEXT("[Demo] 开始维修任务：重置状态 -> 加载脚本 -> 派发 'fault' 事件"));

	FString ErrorMsg;
	if (!Bridge.LoadScript(ScriptCode, ErrorMsg))
	{
		LastErrorText = ErrorMsg;
		LastLuaReturn = TEXT("<脚本加载失败>");
		MissionPhase = ELuaMissionPhase::Error;
		OnStateOrLogUpdated.Broadcast();
		return;
	}

	FString ReturnText;
	if (!Bridge.CallMissionEvent(TEXT("fault"), ReturnText, ErrorMsg))
	{
		LastErrorText = ErrorMsg;
		LastLuaReturn = TEXT("<调用失败>");
		MissionPhase = ELuaMissionPhase::Error;
		OnStateOrLogUpdated.Broadcast();
		return;
	}

	LastLuaReturn = ReturnText;
	if (BotState->bMoving)
	{
		MissionPhase = ELuaMissionPhase::Moving;
	}
	else if (BotState->bRepairing)
	{
		MissionPhase = ELuaMissionPhase::Repairing;
	}

	UpdateVisuals(0.0f);
	OnStateOrLogUpdated.Broadcast();
}

void ALuaReflectionLabActor::ResetDemo()
{
	if (!BotState)
	{
		return;
	}

	BotState->ResetToDefault();
	MissionPhase = ELuaMissionPhase::Idle;
	LastLuaReturn = TEXT("已重置");
	LastErrorText = TEXT("无");
	AppendTraceLine(TEXT("[Demo] 场景已重置为初始故障状态。"));
	UpdateVisuals(0.0f);
	OnStateOrLogUpdated.Broadcast();
}

void ALuaReflectionLabActor::RunInfiniteLoopTest()
{
	AppendTraceLine(TEXT("----------------------------------------"));
	AppendTraceLine(TEXT("[Test] 注入死循环脚本: while true do end"));

	FString ErrorMsg;
	const bool bOk = Bridge.RunRawSnippet(TEXT("while true do end"), ErrorMsg);
	if (!bOk)
	{
		LastErrorText = ErrorMsg;
		AppendTraceLine(FString::Printf(TEXT("[Test Result] 成功拦截死循环: %s (StackTop=%d)"), *ErrorMsg, Bridge.GetStackTop()));
	}
	OnStateOrLogUpdated.Broadcast();
}

void ALuaReflectionLabActor::RunInvalidTypeTest()
{
	AppendTraceLine(TEXT("----------------------------------------"));
	AppendTraceLine(TEXT("[Test] 注入类型错误调用: bot:MoveTo(\"bad_x\", 160)"));

	FString ErrorMsg;
	const bool bOk = Bridge.RunRawSnippet(TEXT("bot:MoveTo(\"bad_x\", 160)"), ErrorMsg);
	if (!bOk)
	{
		LastErrorText = ErrorMsg;
		AppendTraceLine(FString::Printf(TEXT("[Test Result] 反射参数校验成功拦截: %s (StackTop=%d)"), *ErrorMsg, Bridge.GetStackTop()));
	}
	OnStateOrLogUpdated.Broadcast();
}

void ALuaReflectionLabActor::RunDanglingGCGuardTest()
{
	AppendTraceLine(TEXT("----------------------------------------"));
	AppendTraceLine(TEXT("[Test] 创建临时 UAstroBotState -> 绑定为 expired_bot -> MarkAsGarbage() -> 调用 expired_bot:Repair()"));

	UAstroBotState* TempState = NewObject<UAstroBotState>(this);
	Bridge.BindGlobalObject(TEXT("expired_bot"), TempState);
	TempState->MarkAsGarbage();

	FString ErrorMsg;
	const bool bOk = Bridge.RunRawSnippet(TEXT("expired_bot:Repair()"), ErrorMsg);
	if (!bOk)
	{
		LastErrorText = ErrorMsg;
		AppendTraceLine(FString::Printf(TEXT("[Test Result] TWeakObjectPtr 成功拦截悬空对象访问: %s (StackTop=%d)"), *ErrorMsg, Bridge.GetStackTop()));
	}
	OnStateOrLogUpdated.Broadcast();
}

void ALuaReflectionLabActor::DumpReflectionMetadata()
{
	AppendTraceLine(TEXT("----------------------------------------"));
	const FString Report = Bridge.DumpClassReflectionInfo(UAstroBotState::StaticClass());
	TArray<FString> Lines;
	Report.ParseIntoArrayLines(Lines);
	for (const FString& Line : Lines)
	{
		AppendTraceLine(Line);
	}
	OnStateOrLogUpdated.Broadcast();
}

void ALuaReflectionLabActor::ClearTraceLog()
{
	TraceLines.Reset();
	OnStateOrLogUpdated.Broadcast();
}

FString ALuaReflectionLabActor::GetPhaseDescription() const
{
	switch (MissionPhase)
	{
	case ELuaMissionPhase::Idle:
		return TEXT("① 待机：C++ 等待向 Lua 派发故障事件 OnMission(\"fault\")");
	case ELuaMissionPhase::Moving:
		return TEXT("② 执行中：Lua -> C++ MoveTo() 已下达，Tick 驱动角色前往终端");
	case ELuaMissionPhase::Repairing:
		return TEXT("④ 维修中：到达触发 OnMission(\"arrived\") -> Lua 调 Repair()");
	case ELuaMissionPhase::Completed:
		return TEXT("⑤ 已完成：C++ 派发 OnMission(\"done\") -> 设备已恢复");
	case ELuaMissionPhase::Error:
		return TEXT("错误：Lua 执行或反射校验拦截到异常（查看右侧日志）");
	default:
		return TEXT("");
	}
}

FString ALuaReflectionLabActor::GetTraceLogText() const
{
	return FString::Join(TraceLines, TEXT("\n"));
}

void ALuaReflectionLabActor::AppendTraceLine(const FString& Line)
{
	constexpr int32 MaxTraceLines = 220;
	TraceLines.Add(Line);
	if (TraceLines.Num() > MaxTraceLines)
	{
		TraceLines.RemoveAt(0, TraceLines.Num() - MaxTraceLines);
	}
}

void ALuaReflectionLabActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!BotState)
	{
		return;
	}

	bool bChanged = false;
	if (MissionPhase == ELuaMissionPhase::Moving)
	{
		bChanged = true;
		if (BotState->StepMove(DeltaTime))
		{
			FString ReturnText;
			FString ErrorMsg;
			if (Bridge.CallMissionEvent(TEXT("arrived"), ReturnText, ErrorMsg))
			{
				LastLuaReturn = ReturnText;
				MissionPhase = BotState->bRepairing ? ELuaMissionPhase::Repairing : ELuaMissionPhase::Idle;
			}
			else
			{
				LastErrorText = ErrorMsg;
				MissionPhase = ELuaMissionPhase::Error;
			}
		}
	}
	else if (MissionPhase == ELuaMissionPhase::Repairing)
	{
		bChanged = true;
		if (BotState->StepRepair(DeltaTime))
		{
			FString ReturnText;
			FString ErrorMsg;
			if (Bridge.CallMissionEvent(TEXT("done"), ReturnText, ErrorMsg))
			{
				LastLuaReturn = ReturnText;
				MissionPhase = ELuaMissionPhase::Completed;
			}
			else
			{
				LastErrorText = ErrorMsg;
				MissionPhase = ELuaMissionPhase::Error;
			}
		}
	}

	UpdateVisuals(DeltaTime);

	if (bChanged)
	{
		OnStateOrLogUpdated.Broadcast();
	}
}

void ALuaReflectionLabActor::UpdateVisuals(float DeltaTime)
{
	VisualTime += DeltaTime;

	if (!BotState)
	{
		return;
	}

	const float BobZ = (MissionPhase == ELuaMissionPhase::Moving || MissionPhase == ELuaMissionPhase::Repairing)
		? FMath::Abs(FMath::Sin(VisualTime * 7.0f)) * 5.0f
		: 0.0f;

	BotPivot->SetRelativeLocation(FVector(BotState->PosX, BotState->PosY, BobZ));

	if (BotState->bMoving)
	{
		const FVector2D Dir(BotState->TargetX - BotState->PosX, BotState->TargetY - BotState->PosY);
		if (!Dir.IsNearlyZero())
		{
			const float TargetYaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
			const FRotator CurrentRot = BotPivot->GetRelativeRotation();
			const FRotator DesiredRot(0.0f, TargetYaw, 0.0f);
			BotPivot->SetRelativeRotation(FMath::RInterpTo(CurrentRot, DesiredRot, FMath::Max(DeltaTime, 0.016f), 10.0f));
		}
	}

	FLinearColor BeaconColor(0.68f, 0.25f, 1.0f); // Purple fault
	if (BotState->bRepaired)
	{
		BeaconColor = FLinearColor(0.10f, 0.92f, 0.85f); // Bright cyan restored
	}
	else if (BotState->bRepairing)
	{
		const float Pulse = 0.5f + 0.5f * FMath::Sin(VisualTime * 8.0f);
		BeaconColor = FMath::Lerp(FLinearColor(0.95f, 0.65f, 0.15f), FLinearColor(0.15f, 0.88f, 0.95f), Pulse);
	}

	if (BeaconDynMat)
	{
		BeaconDynMat->SetVectorParameterValue(TEXT("Color"), BeaconColor);
	}
	if (TerminalLight)
	{
		TerminalLight->SetLightColor(BeaconColor);
	}

	if (TargetRingMesh)
	{
		TargetRingMesh->SetRelativeLocation(FVector(BotState->TargetX, BotState->TargetY, 2.0f));
		const float RingPulse = 1.0f + (MissionPhase == ELuaMissionPhase::Moving ? 0.08f * FMath::Sin(VisualTime * 6.0f) : 0.0f);
		TargetRingMesh->SetRelativeScale3D(FVector(1.05f * RingPulse, 1.05f * RingPulse, 0.04f));
	}
	if (TargetRingDynMat)
	{
		const FLinearColor RingColor = BotState->bRepaired
			? FLinearColor(0.10f, 0.92f, 0.85f)
			: FLinearColor(0.20f, 0.70f, 1.0f);
		TargetRingDynMat->SetVectorParameterValue(TEXT("Color"), RingColor);
	}
}
