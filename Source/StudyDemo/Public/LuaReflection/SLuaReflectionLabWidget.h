// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Widgets/SCompoundWidget.h"

class ALuaReflectionLabActor;
class SMultiLineEditableTextBox;

/**
 * Pure-Slate HUD & live Lua script / reflection trace panel,
 * with interactive Orbit / Pan / Zoom / WASD camera controls over the 3D lab viewport.
 */
class STUDYDEMO_API SLuaReflectionLabWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLuaReflectionLabWidget)
		: _LabActor(nullptr)
	{}
		SLATE_ARGUMENT(ALuaReflectionLabActor*, LabActor)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SLuaReflectionLabWidget() override;

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
	TWeakObjectPtr<ALuaReflectionLabActor> LabActor;
	TSharedPtr<SMultiLineEditableTextBox> ScriptEditorBox;
	TSharedPtr<SMultiLineEditableTextBox> TraceLogBox;
	FDelegateHandle UpdateDelegateHandle;

	// Camera orbit/pan/zoom state
	FVector FocusTarget = FVector(165.0f, 35.0f, 20.0f);
	float OrbitYaw = -125.0f;
	float OrbitPitch = 46.0f;
	float OrbitDistance = 1220.0f;
	bool bIsOrbiting = false;
	bool bIsPanning = false;
	FKey ActiveDragButton;
	FVector2D LastMousePos = FVector2D::ZeroVector;

	void HandleLabUpdated();
	void ResetCameraView();
	void ApplyCameraTransform() const;
	bool IsAnyTextBoxFocused() const;

	FText GetPhaseText() const;
	FText GetDeviceStatusText() const;
	FSlateColor GetDeviceStatusColor() const;
	TOptional<float> GetRepairProgressFraction() const;
	FText GetRepairProgressPercentText() const;
	FText GetMoveSpeedText() const;
	FText GetBotPosText() const;
	FText GetTargetPosText() const;
	FText GetLastLuaReturnText() const;
	FText GetLastErrorText() const;

	FReply OnStartDemoClicked();
	FReply OnResetDemoClicked();
	FReply OnResetCameraClicked();
	FReply OnRestoreDefaultScriptClicked();
	FReply OnInfiniteLoopTestClicked();
	FReply OnInvalidTypeTestClicked();
	FReply OnGCGuardTestClicked();
	FReply OnDumpReflectionClicked();
	FReply OnClearLogClicked();

	TSharedRef<SWidget> MakeTelemetryRow(const FString& Label, const TAttribute<FText>& ValueAttr,
		const TAttribute<FSlateColor>& ColorAttr = FSlateColor(FLinearColor(0.88f, 0.92f, 0.98f))) const;
	TSharedRef<SWidget> MakeActionButton(const FString& Caption, const FLinearColor& BgColor, FOnClicked OnClicked) const;
};
