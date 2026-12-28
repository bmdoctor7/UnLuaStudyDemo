// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "CommonButtonBase.h"
#include "GASBlasterPauseMenu.generated.h"

class UCommonTextBlock;

/**
 * Minimal native CommonButtonStyle so CommonUI buttons render cleanly with zero Blueprint asset requirement.
 */
UCLASS()
class STUDYDEMO_API UGASBlasterCommonButtonStyle : public UCommonButtonStyle
{
	GENERATED_BODY()

public:
	UGASBlasterCommonButtonStyle();
};

/**
 * Minimal native UCommonButtonBase wrapper that constructs its own WidgetTree label in NativeOnInitialized()
 * so UCommonButtonBase::Initialize() wraps it automatically and binds clicks/hover/focus.
 */
UCLASS(BlueprintType, Blueprintable)
class STUDYDEMO_API UGASBlasterCommonButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UGASBlasterCommonButton();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|UI")
	void SetButtonLabel(const FText& InLabel);

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> LabelText;

	FText PendingLabel;
};

/**
 * CommonUI Modal Pause Menu pushed onto UI.Layer.Menu (Lyra-style).
 * Demonstrates CommonUI Layer Stack push/pop, automatic Game <-> Menu input routing via GetDesiredInputConfig(),
 * bIsBackHandler deactivation, and UCommonButtonBase focus/navigation.
 */
UCLASS(BlueprintType, Blueprintable)
class STUDYDEMO_API UGASBlasterPauseMenu : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UGASBlasterPauseMenu(const FObjectInitializer& ObjectInitializer);

	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void BuildDefaultWidgetTree();
	void RefreshHeaderAndToggleText();
	void HandleResumeClicked();
	void HandleToggleViewClicked();
	void HandleQuitClicked();

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> StatsSummaryText;

	UPROPERTY(Transient)
	TObjectPtr<UGASBlasterCommonButton> ResumeButton;

	UPROPERTY(Transient)
	TObjectPtr<UGASBlasterCommonButton> ToggleViewButton;

	UPROPERTY(Transient)
	TObjectPtr<UGASBlasterCommonButton> QuitButton;
};
