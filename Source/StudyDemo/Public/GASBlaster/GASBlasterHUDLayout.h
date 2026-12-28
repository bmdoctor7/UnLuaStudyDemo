// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "GASBlasterHUDLayout.generated.h"

class UBorder;
class UCommonTextBlock;
class UProgressBar;

/**
 * CommonUI Combat HUD widget pushed onto UI.Layer.Game.
 * Mirrors Lyra's HUDLayout: establishes Game input mode via GetDesiredInputConfig(),
 * renders all FFA telemetry (health/shield, ammo, leaderboard, kill feed, GAS tags, UnLua status),
 * and draws the dynamic crosshair in NativePaint().
 */
UCLASS(BlueprintType, Blueprintable)
class STUDYDEMO_API UGASBlasterHUDLayout : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UGASBlasterHUDLayout(const FObjectInitializer& ObjectInitializer);

	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

	void RefreshFromViewData(const FGASBlasterHUDViewData& ViewData);

	void SetCrosshairSuppressed(bool bInSuppressed) { bCrosshairSuppressed = bInSuppressed; }

	const FGASBlasterHUDViewData& GetCachedViewData() const { return CachedViewData; }

protected:
	virtual void NativeOnInitialized() override;
	virtual int32 NativePaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

private:
	void BuildDefaultWidgetTree();

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> MatchBannerText;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> CountdownText;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> LeaderText;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> ScoreAndViewText;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> LuaStatusText;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> LeaderboardText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> KillFeedContainer;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> KillFeedText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CenterAnnouncementContainer;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> CenterAnnouncementText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> OverlapPromptContainer;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> OverlapPromptText;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> ShieldLabelText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> ShieldProgressBar;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> HealthLabelText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HealthProgressBar;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> GASTagsText;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> WeaponNameText;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> AmmoText;

	FGASBlasterHUDViewData CachedViewData;
	bool bCrosshairSuppressed = false;
};
