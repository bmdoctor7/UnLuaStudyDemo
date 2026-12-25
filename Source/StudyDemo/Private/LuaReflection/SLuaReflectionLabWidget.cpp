// Copyright Epic Games, Inc. All Rights Reserved.

#include "LuaReflection/SLuaReflectionLabWidget.h"
#include "LuaReflection/AstroBotState.h"
#include "LuaReflection/LuaReflectionLabActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace LuaReflectionWidgetDefaults
{
	static const FVector DefaultFocusTarget(165.0f, 35.0f, 20.0f);
	static constexpr float DefaultOrbitYaw = -125.0f;
	static constexpr float DefaultOrbitPitch = 46.0f;
	static constexpr float DefaultOrbitDistance = 1220.0f;
	static constexpr float DefaultFOV = 54.0f;
}

void SLuaReflectionLabWidget::Construct(const FArguments& InArgs)
{
	LabActor = InArgs._LabActor;

	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FLinearColor PanelBg(0.05f, 0.07f, 0.11f, 0.86f);
	const FLinearColor CardBg(0.08f, 0.11f, 0.17f, 0.94f);

	ChildSlot
	[
		SNew(SOverlay)

		// Slot 0: Full-screen transparent hit layer for 3D viewport Orbit/Pan/Zoom
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f))
			.Visibility(EVisibility::Visible)
		]

		// Slot 1: Compact left-top telemetry HUD card
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(FMargin(14.0f, 14.0f, 0.0f, 0.0f))
		[
			SNew(SBox)
			.WidthOverride(360.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(PanelBg)
				.Padding(FMargin(12.0f))
				[
					SNew(SVerticalBox)

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("UE 5.9 反射与 Lua 双向绑定实验室")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
						.ColorAndOpacity(FLinearColor(0.35f, 0.85f, 1.0f))
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FMargin(0.0f, 5.0f, 0.0f, 8.0f))
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(CardBg)
						.Padding(FMargin(8.0f, 5.0f))
						[
							SNew(STextBlock)
							.Text(this, &SLuaReflectionLabWidget::GetPhaseText)
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
							.ColorAndOpacity(FLinearColor(0.95f, 0.92f, 0.72f))
							.AutoWrapText(true)
						]
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						MakeTelemetryRow(TEXT("设备状态"),
							TAttribute<FText>::CreateSP(this, &SLuaReflectionLabWidget::GetDeviceStatusText),
							TAttribute<FSlateColor>::CreateSP(this, &SLuaReflectionLabWidget::GetDeviceStatusColor))
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FMargin(0.0f, 3.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.FillWidth(0.36f)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("维修进度")))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
							.ColorAndOpacity(FLinearColor(0.62f, 0.69f, 0.80f))
						]
						+ SHorizontalBox::Slot()
						.FillWidth(0.46f)
						.VAlign(VAlign_Center)
						.Padding(FMargin(0.0f, 0.0f, 8.0f, 0.0f))
						[
							SNew(SBox)
							.HeightOverride(10.0f)
							[
								SNew(SProgressBar)
								.Percent(this, &SLuaReflectionLabWidget::GetRepairProgressFraction)
								.FillColorAndOpacity(FLinearColor(0.14f, 0.88f, 0.82f))
							]
						]
						+ SHorizontalBox::Slot()
						.FillWidth(0.18f)
						.HAlign(HAlign_Right)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(this, &SLuaReflectionLabWidget::GetRepairProgressPercentText)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FLinearColor(0.90f, 0.95f, 1.0f))
						]
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						MakeTelemetryRow(TEXT("移动速度 (bot.MoveSpeed)"),
							TAttribute<FText>::CreateSP(this, &SLuaReflectionLabWidget::GetMoveSpeedText))
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						MakeTelemetryRow(TEXT("宇航员位置 (PosX, PosY)"),
							TAttribute<FText>::CreateSP(this, &SLuaReflectionLabWidget::GetBotPosText))
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						MakeTelemetryRow(TEXT("目标维修点"),
							TAttribute<FText>::CreateSP(this, &SLuaReflectionLabWidget::GetTargetPosText))
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						MakeTelemetryRow(TEXT("Lua -> C++ 返回"),
							TAttribute<FText>::CreateSP(this, &SLuaReflectionLabWidget::GetLastLuaReturnText),
							FSlateColor(FLinearColor(0.50f, 0.95f, 0.72f)))
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						MakeTelemetryRow(TEXT("最近拦截 / 错误"),
							TAttribute<FText>::CreateSP(this, &SLuaReflectionLabWidget::GetLastErrorText),
							FSlateColor(FLinearColor(1.0f, 0.56f, 0.48f)))
					]
				]
			]
		]

		// Slot 2: Bottom-left camera controls hint bar
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(18.0f, 0.0f, 0.0f, 16.0f))
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(PanelBg)
			.Padding(FMargin(12.0f, 6.0f))
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("视角操作：左/右键拖动旋转 · 中键 / WASD 平移 · Q/E 转向 · 滚轮缩放 · R 重置视角")))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.ColorAndOpacity(FLinearColor(0.76f, 0.84f, 0.95f))
			]
		]

		// Slot 3: Right-side docked Lua editor & reflection trace console
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Fill)
		.Padding(FMargin(0.0f, 14.0f, 14.0f, 14.0f))
		[
			SNew(SBox)
			.WidthOverride(470.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(PanelBg)
				.Padding(FMargin(14.0f))
				[
					SNew(SVerticalBox)

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("Lua 脚本（可直接修改后点“开始维修演示”）")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
						.ColorAndOpacity(FLinearColor(0.88f, 0.93f, 1.0f))
					]

					+ SVerticalBox::Slot()
					.FillHeight(0.46f)
					.Padding(FMargin(0.0f, 6.0f, 0.0f, 8.0f))
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(CardBg)
						.Padding(FMargin(4.0f))
						[
							SAssignNew(ScriptEditorBox, SMultiLineEditableTextBox)
							.Text(FText::FromString(ALuaReflectionLabActor::GetDefaultLuaScript()))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
							.BackgroundColor(FLinearColor(0.04f, 0.06f, 0.10f, 1.0f))
							.ForegroundColor(FLinearColor(0.90f, 0.94f, 0.98f))
							.AutoWrapText(false)
						]
					]

					// Primary controls
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FMargin(0.0f, 0.0f, 0.0f, 6.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.FillWidth(0.34f)
						.Padding(FMargin(0.0f, 0.0f, 5.0f, 0.0f))
						[
							MakeActionButton(TEXT("开始维修演示"), FLinearColor(0.10f, 0.52f, 0.90f),
								FOnClicked::CreateSP(this, &SLuaReflectionLabWidget::OnStartDemoClicked))
						]
						+ SHorizontalBox::Slot()
						.FillWidth(0.22f)
						.Padding(FMargin(0.0f, 0.0f, 5.0f, 0.0f))
						[
							MakeActionButton(TEXT("重置场景"), FLinearColor(0.22f, 0.27f, 0.36f),
								FOnClicked::CreateSP(this, &SLuaReflectionLabWidget::OnResetDemoClicked))
						]
						+ SHorizontalBox::Slot()
						.FillWidth(0.22f)
						.Padding(FMargin(0.0f, 0.0f, 5.0f, 0.0f))
						[
							MakeActionButton(TEXT("重置视角"), FLinearColor(0.22f, 0.27f, 0.36f),
								FOnClicked::CreateSP(this, &SLuaReflectionLabWidget::OnResetCameraClicked))
						]
						+ SHorizontalBox::Slot()
						.FillWidth(0.22f)
						[
							MakeActionButton(TEXT("恢复脚本"), FLinearColor(0.22f, 0.27f, 0.36f),
								FOnClicked::CreateSP(this, &SLuaReflectionLabWidget::OnRestoreDefaultScriptClicked))
						]
					]

					// Principle experiment buttons
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FMargin(0.0f, 0.0f, 0.0f, 8.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.FillWidth(0.25f)
						.Padding(FMargin(0.0f, 0.0f, 4.0f, 0.0f))
						[
							MakeActionButton(TEXT("死循环预算"), FLinearColor(0.55f, 0.24f, 0.24f),
								FOnClicked::CreateSP(this, &SLuaReflectionLabWidget::OnInfiniteLoopTestClicked))
						]
						+ SHorizontalBox::Slot()
						.FillWidth(0.25f)
						.Padding(FMargin(0.0f, 0.0f, 4.0f, 0.0f))
						[
							MakeActionButton(TEXT("非法参数拦截"), FLinearColor(0.55f, 0.38f, 0.16f),
								FOnClicked::CreateSP(this, &SLuaReflectionLabWidget::OnInvalidTypeTestClicked))
						]
						+ SHorizontalBox::Slot()
						.FillWidth(0.25f)
						.Padding(FMargin(0.0f, 0.0f, 4.0f, 0.0f))
						[
							MakeActionButton(TEXT("GC 悬空保护"), FLinearColor(0.40f, 0.26f, 0.58f),
								FOnClicked::CreateSP(this, &SLuaReflectionLabWidget::OnGCGuardTestClicked))
						]
						+ SHorizontalBox::Slot()
						.FillWidth(0.25f)
						[
							MakeActionButton(TEXT("反射元数据"), FLinearColor(0.14f, 0.45f, 0.45f),
								FOnClicked::CreateSP(this, &SLuaReflectionLabWidget::OnDumpReflectionClicked))
						]
					]

					// Trace header
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("实时反射与调用链追踪 (C++ <-> Lua Trace)")))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
							.ColorAndOpacity(FLinearColor(0.88f, 0.93f, 1.0f))
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						[
							MakeActionButton(TEXT("清空日志"), FLinearColor(0.20f, 0.24f, 0.30f),
								FOnClicked::CreateSP(this, &SLuaReflectionLabWidget::OnClearLogClicked))
						]
					]

					// Trace log output
					+ SVerticalBox::Slot()
					.FillHeight(0.54f)
					.Padding(FMargin(0.0f, 6.0f, 0.0f, 6.0f))
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(CardBg)
						.Padding(FMargin(4.0f))
						[
							SAssignNew(TraceLogBox, SMultiLineEditableTextBox)
							.IsReadOnly(true)
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
							.BackgroundColor(FLinearColor(0.03f, 0.05f, 0.08f, 1.0f))
							.ForegroundColor(FLinearColor(0.75f, 0.90f, 0.85f))
							.AutoWrapText(true)
						]
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("原理：lua_pcall 栈平衡 · userdata+metatable · FProperty 偏移 · UFunction+ProcessEvent · TWeakObjectPtr")))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.ColorAndOpacity(FLinearColor(0.58f, 0.66f, 0.78f))
						.AutoWrapText(true)
					]
				]
			]
		]
	];

	if (LabActor.IsValid())
	{
		UpdateDelegateHandle = LabActor->OnStateOrLogUpdated.AddSP(this, &SLuaReflectionLabWidget::HandleLabUpdated);
		HandleLabUpdated();
	}

	ResetCameraView();
}

SLuaReflectionLabWidget::~SLuaReflectionLabWidget()
{
	if (LabActor.IsValid() && UpdateDelegateHandle.IsValid())
	{
		LabActor->OnStateOrLogUpdated.Remove(UpdateDelegateHandle);
	}
}

void SLuaReflectionLabWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	if (!LabActor.IsValid() || IsAnyTextBoxFocused())
	{
		return;
	}

	UWorld* World = LabActor->GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}

	if (PC->WasInputKeyJustPressed(EKeys::R))
	{
		ResetCameraView();
		return;
	}

	const float YawRad = FMath::DegreesToRadians(OrbitYaw);
	const FVector FlatForward(-FMath::Cos(YawRad), -FMath::Sin(YawRad), 0.0f);
	const FVector FlatRight(-FlatForward.Y, FlatForward.X, 0.0f);

	FVector MoveDelta = FVector::ZeroVector;
	if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up))
	{
		MoveDelta += FlatForward;
	}
	if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down))
	{
		MoveDelta -= FlatForward;
	}
	if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right))
	{
		MoveDelta += FlatRight;
	}
	if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left))
	{
		MoveDelta -= FlatRight;
	}

	bool bCameraChanged = false;
	if (!MoveDelta.IsNearlyZero())
	{
		FocusTarget += MoveDelta.GetSafeNormal() * (520.0f * InDeltaTime);
		FocusTarget.X = FMath::Clamp(FocusTarget.X, -500.0f, 650.0f);
		FocusTarget.Y = FMath::Clamp(FocusTarget.Y, -450.0f, 500.0f);
		bCameraChanged = true;
	}

	if (PC->IsInputKeyDown(EKeys::Q))
	{
		OrbitYaw -= 70.0f * InDeltaTime;
		bCameraChanged = true;
	}
	if (PC->IsInputKeyDown(EKeys::E))
	{
		OrbitYaw += 70.0f * InDeltaTime;
		bCameraChanged = true;
	}

	if (bCameraChanged)
	{
		ApplyCameraTransform();
	}
}

FReply SLuaReflectionLabWidget::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	const FKey Button = MouseEvent.GetEffectingButton();
	if (Button == EKeys::LeftMouseButton || Button == EKeys::RightMouseButton || Button == EKeys::MiddleMouseButton)
	{
		bIsPanning = (Button == EKeys::MiddleMouseButton) || MouseEvent.IsShiftDown();
		bIsOrbiting = !bIsPanning;
		ActiveDragButton = Button;
		LastMousePos = MouseEvent.GetScreenSpacePosition();

		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().ClearKeyboardFocus(EFocusCause::SetDirectly);
		}
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}

	return SCompoundWidget::OnMouseButtonDown(MyGeometry, MouseEvent);
}

FReply SLuaReflectionLabWidget::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if ((bIsOrbiting || bIsPanning) && MouseEvent.GetEffectingButton() == ActiveDragButton)
	{
		bIsOrbiting = false;
		bIsPanning = false;
		ActiveDragButton = EKeys::Invalid;
		return FReply::Handled().ReleaseMouseCapture();
	}

	return SCompoundWidget::OnMouseButtonUp(MyGeometry, MouseEvent);
}

FReply SLuaReflectionLabWidget::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!bIsOrbiting && !bIsPanning)
	{
		return SCompoundWidget::OnMouseMove(MyGeometry, MouseEvent);
	}

	const FVector2D CurrentPos = MouseEvent.GetScreenSpacePosition();
	const FVector2D Delta = CurrentPos - LastMousePos;
	LastMousePos = CurrentPos;

	if (bIsOrbiting)
	{
		OrbitYaw += Delta.X * 0.35f;
		OrbitPitch = FMath::Clamp(OrbitPitch + Delta.Y * 0.30f, 16.0f, 82.0f);
		ApplyCameraTransform();
		return FReply::Handled();
	}

	if (bIsPanning)
	{
		const float YawRad = FMath::DegreesToRadians(OrbitYaw);
		const FVector FlatForward(-FMath::Cos(YawRad), -FMath::Sin(YawRad), 0.0f);
		const FVector FlatRight(-FlatForward.Y, FlatForward.X, 0.0f);
		const float PanScale = OrbitDistance * 0.0014f;

		FocusTarget -= FlatRight * (Delta.X * PanScale);
		FocusTarget += FlatForward * (Delta.Y * PanScale);
		FocusTarget.X = FMath::Clamp(FocusTarget.X, -500.0f, 650.0f);
		FocusTarget.Y = FMath::Clamp(FocusTarget.Y, -450.0f, 500.0f);
		ApplyCameraTransform();
		return FReply::Handled();
	}

	return SCompoundWidget::OnMouseMove(MyGeometry, MouseEvent);
}

FReply SLuaReflectionLabWidget::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	OrbitDistance = FMath::Clamp(OrbitDistance - MouseEvent.GetWheelDelta() * 95.0f, 380.0f, 2200.0f);
	ApplyCameraTransform();
	return FReply::Handled();
}

void SLuaReflectionLabWidget::ResetCameraView()
{
	FocusTarget = LuaReflectionWidgetDefaults::DefaultFocusTarget;
	OrbitYaw = LuaReflectionWidgetDefaults::DefaultOrbitYaw;
	OrbitPitch = LuaReflectionWidgetDefaults::DefaultOrbitPitch;
	OrbitDistance = LuaReflectionWidgetDefaults::DefaultOrbitDistance;
	ApplyCameraTransform();
}

void SLuaReflectionLabWidget::ApplyCameraTransform() const
{
	if (!LabActor.IsValid())
	{
		return;
	}

	UCameraComponent* Cam = LabActor->FindComponentByClass<UCameraComponent>();
	if (!Cam)
	{
		return;
	}

	const float YawRad = FMath::DegreesToRadians(OrbitYaw);
	const float PitchRad = FMath::DegreesToRadians(OrbitPitch);
	const float HorizDist = OrbitDistance * FMath::Cos(PitchRad);

	const FVector CamLoc = FocusTarget + FVector(
		HorizDist * FMath::Cos(YawRad),
		HorizDist * FMath::Sin(YawRad),
		OrbitDistance * FMath::Sin(PitchRad));

	Cam->SetRelativeLocation(CamLoc);
	Cam->SetRelativeRotation((FocusTarget - CamLoc).Rotation());
	Cam->SetFieldOfView(LuaReflectionWidgetDefaults::DefaultFOV);
}

bool SLuaReflectionLabWidget::IsAnyTextBoxFocused() const
{
	if (!FSlateApplication::IsInitialized())
	{
		return false;
	}

	const FSlateApplication& SlateApp = FSlateApplication::Get();
	const bool bScriptFocused = ScriptEditorBox.IsValid() && SlateApp.HasFocusedDescendants(ScriptEditorBox.ToSharedRef());
	const bool bTraceFocused = TraceLogBox.IsValid() && SlateApp.HasFocusedDescendants(TraceLogBox.ToSharedRef());
	return bScriptFocused || bTraceFocused;
}

void SLuaReflectionLabWidget::HandleLabUpdated()
{
	if (LabActor.IsValid() && TraceLogBox.IsValid())
	{
		TraceLogBox->SetText(FText::FromString(LabActor->GetTraceLogText()));
	}
}

FText SLuaReflectionLabWidget::GetPhaseText() const
{
	return LabActor.IsValid() ? FText::FromString(LabActor->GetPhaseDescription()) : FText::GetEmpty();
}

FText SLuaReflectionLabWidget::GetDeviceStatusText() const
{
	if (!LabActor.IsValid() || !LabActor->GetBotState())
	{
		return FText::FromString(TEXT("-"));
	}
	return FText::FromString(LabActor->GetBotState()->StatusText);
}

FSlateColor SLuaReflectionLabWidget::GetDeviceStatusColor() const
{
	if (!LabActor.IsValid() || !LabActor->GetBotState())
	{
		return FLinearColor::White;
	}

	const UAstroBotState* State = LabActor->GetBotState();
	if (State->bRepaired)
	{
		return FLinearColor(0.20f, 0.95f, 0.85f);
	}
	if (State->bRepairing)
	{
		return FLinearColor(0.98f, 0.75f, 0.25f);
	}
	return FLinearColor(0.75f, 0.45f, 1.0f);
}

TOptional<float> SLuaReflectionLabWidget::GetRepairProgressFraction() const
{
	if (!LabActor.IsValid() || !LabActor->GetBotState())
	{
		return 0.0f;
	}
	return LabActor->GetBotState()->RepairProgress / 100.0f;
}

FText SLuaReflectionLabWidget::GetRepairProgressPercentText() const
{
	if (!LabActor.IsValid() || !LabActor->GetBotState())
	{
		return FText::FromString(TEXT("0%"));
	}
	return FText::FromString(FString::Printf(TEXT("%.0f%%"), LabActor->GetBotState()->RepairProgress));
}

FText SLuaReflectionLabWidget::GetMoveSpeedText() const
{
	if (!LabActor.IsValid() || !LabActor->GetBotState())
	{
		return FText::FromString(TEXT("-"));
	}
	return FText::FromString(FString::Printf(TEXT("%.0f"), LabActor->GetBotState()->MoveSpeed));
}

FText SLuaReflectionLabWidget::GetBotPosText() const
{
	if (!LabActor.IsValid() || !LabActor->GetBotState())
	{
		return FText::FromString(TEXT("-"));
	}
	const UAstroBotState* State = LabActor->GetBotState();
	return FText::FromString(FString::Printf(TEXT("(%.0f, %.0f)"), State->PosX, State->PosY));
}

FText SLuaReflectionLabWidget::GetTargetPosText() const
{
	if (!LabActor.IsValid() || !LabActor->GetBotState())
	{
		return FText::FromString(TEXT("-"));
	}
	const UAstroBotState* State = LabActor->GetBotState();
	return FText::FromString(FString::Printf(TEXT("(%.0f, %.0f)"), State->TargetX, State->TargetY));
}

FText SLuaReflectionLabWidget::GetLastLuaReturnText() const
{
	return LabActor.IsValid() ? FText::FromString(LabActor->GetLastLuaReturn()) : FText::GetEmpty();
}

FText SLuaReflectionLabWidget::GetLastErrorText() const
{
	return LabActor.IsValid() ? FText::FromString(LabActor->GetLastErrorText()) : FText::GetEmpty();
}

FReply SLuaReflectionLabWidget::OnStartDemoClicked()
{
	if (LabActor.IsValid() && ScriptEditorBox.IsValid())
	{
		LabActor->StartRepairDemo(ScriptEditorBox->GetText().ToString());
	}
	return FReply::Handled();
}

FReply SLuaReflectionLabWidget::OnResetDemoClicked()
{
	if (LabActor.IsValid())
	{
		LabActor->ResetDemo();
	}
	return FReply::Handled();
}

FReply SLuaReflectionLabWidget::OnResetCameraClicked()
{
	ResetCameraView();
	return FReply::Handled();
}

FReply SLuaReflectionLabWidget::OnRestoreDefaultScriptClicked()
{
	if (ScriptEditorBox.IsValid())
	{
		ScriptEditorBox->SetText(FText::FromString(ALuaReflectionLabActor::GetDefaultLuaScript()));
	}
	return FReply::Handled();
}

FReply SLuaReflectionLabWidget::OnInfiniteLoopTestClicked()
{
	if (LabActor.IsValid())
	{
		LabActor->RunInfiniteLoopTest();
	}
	return FReply::Handled();
}

FReply SLuaReflectionLabWidget::OnInvalidTypeTestClicked()
{
	if (LabActor.IsValid())
	{
		LabActor->RunInvalidTypeTest();
	}
	return FReply::Handled();
}

FReply SLuaReflectionLabWidget::OnGCGuardTestClicked()
{
	if (LabActor.IsValid())
	{
		LabActor->RunDanglingGCGuardTest();
	}
	return FReply::Handled();
}

FReply SLuaReflectionLabWidget::OnDumpReflectionClicked()
{
	if (LabActor.IsValid())
	{
		LabActor->DumpReflectionMetadata();
	}
	return FReply::Handled();
}

FReply SLuaReflectionLabWidget::OnClearLogClicked()
{
	if (LabActor.IsValid())
	{
		LabActor->ClearTraceLog();
	}
	return FReply::Handled();
}

TSharedRef<SWidget> SLuaReflectionLabWidget::MakeTelemetryRow(const FString& Label, const TAttribute<FText>& ValueAttr,
	const TAttribute<FSlateColor>& ColorAttr) const
{
	return SNew(SBox)
		.Padding(FMargin(0.0f, 2.5f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.FillWidth(0.45f)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.ColorAndOpacity(FLinearColor(0.62f, 0.69f, 0.80f))
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.55f)
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(ValueAttr)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(ColorAttr)
				.AutoWrapText(true)
			]
		];
}

TSharedRef<SWidget> SLuaReflectionLabWidget::MakeActionButton(const FString& Caption, const FLinearColor& BgColor, FOnClicked OnClicked) const
{
	return SNew(SButton)
		.OnClicked(OnClicked)
		.ButtonColorAndOpacity(BgColor)
		.ContentPadding(FMargin(6.0f, 5.0f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(FText::FromString(Caption))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
			.ColorAndOpacity(FLinearColor::White)
		];
}
