// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ALuaReflectionLabActor;
class SMultiLineEditableTextBox;

/**
 * Pure-Slate HUD & live Lua script / reflection trace panel.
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

private:
	TWeakObjectPtr<ALuaReflectionLabActor> LabActor;
	TSharedPtr<SMultiLineEditableTextBox> ScriptEditorBox;
	TSharedPtr<SMultiLineEditableTextBox> TraceLogBox;
	FDelegateHandle UpdateDelegateHandle;

	void HandleLabUpdated();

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
