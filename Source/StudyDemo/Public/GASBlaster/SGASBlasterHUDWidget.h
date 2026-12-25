// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "Widgets/SCompoundWidget.h"

struct FGASBlasterHUDViewData
{
	float Health = 100.0f;
	float MaxHealth = 100.0f;
	float Shield = 0.0f;
	float MaxShield = 100.0f;

	FString WeaponName = TEXT("None");
	int32 WeaponAmmo = 0;
	int32 WeaponMagCapacity = 0;
	int32 CarriedAmmo = 0;
	FString OverlapWeaponPrompt;

	int32 Kills = 0;
	int32 Defeats = 0;

	FString MatchBanner = TEXT("FFA | WAITING");
	FString CountdownText = TEXT("00:00");
	FString LeaderText = TEXT("Leader: None");
	FString CenterAnnouncement;
	bool bShowCenterAnnouncement = false;

	FString ActiveGASTagsText = TEXT("GAS Tags: Ready");
	FString LuaStatusText = TEXT("UnLua: Active");
	FString ViewModeText = TEXT("3P");

	float CrosshairSpreadPx = 12.0f;
	bool bCrosshairOnTarget = false;
	bool bIsEliminated = false;

	TArray<FString> KillFeedLines;
	TArray<FGASBlasterLeaderboardRow> LeaderboardRows;
};

class AGASBlasterPlayerController;

class STUDYDEMO_API SGASBlasterHUDWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SGASBlasterHUDWidget) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AGASBlasterPlayerController>, OwnerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

private:
	const FGASBlasterHUDViewData& GetViewData() const { return CachedViewData; }

	TWeakObjectPtr<AGASBlasterPlayerController> OwnerController;
	FGASBlasterHUDViewData CachedViewData;
};
