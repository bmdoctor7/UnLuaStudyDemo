// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/SGASBlasterHUDWidget.h"
#include "GASBlaster/GASBlasterPlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SGASBlasterHUDWidget::Construct(const FArguments& InArgs)
{
	OwnerController = InArgs._OwnerController;
	if (OwnerController.IsValid())
	{
		CachedViewData = OwnerController->BuildHUDViewData();
	}

	// Never absorb mouse clicks from viewport shooting
	SetVisibility(EVisibility::HitTestInvisible);

	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox"));

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)

		// Top Center: Match Banner + Countdown + Leader
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.0f, 16.0f, 0.0f, 0.0f))
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(FLinearColor(0.04f, 0.06f, 0.10f, 0.78f))
			.Padding(FMargin(20.0f, 10.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return FText::FromString(GetViewData().MatchBanner); })
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
					.ColorAndOpacity(FLinearColor(0.95f, 0.85f, 0.30f, 1.0f))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return FText::FromString(GetViewData().CountdownText); })
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 24))
					.ColorAndOpacity(FLinearColor::White)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return FText::FromString(GetViewData().LeaderText); })
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 11))
					.ColorAndOpacity(FLinearColor(0.75f, 0.90f, 1.0f, 1.0f))
				]
			]
		]

		// Top Left: Personal Score + UnLua & GAS Status
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(FMargin(20.0f, 16.0f, 0.0f, 0.0f))
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(FLinearColor(0.04f, 0.06f, 0.10f, 0.74f))
			.Padding(FMargin(14.0f, 10.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						const FGASBlasterHUDViewData Data = GetViewData();
						return FText::FromString(FString::Printf(TEXT("KILLS: %d   |   DEFEATS: %d   |   VIEW: %s"),
							Data.Kills, Data.Defeats, *Data.ViewModeText));
					})
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
					.ColorAndOpacity(FLinearColor(0.92f, 0.96f, 1.0f, 1.0f))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(0.0f, 4.0f, 0.0f, 0.0f))
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return FText::FromString(GetViewData().LuaStatusText); })
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
					.ColorAndOpacity(FLinearColor(0.55f, 0.95f, 0.72f, 1.0f))
				]
			]
		]

		// Top Right: Kill Feed & FFA Leaderboard
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.0f, 16.0f, 20.0f, 0.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.04f, 0.06f, 0.10f, 0.74f))
				.Padding(FMargin(14.0f, 10.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("FFA LEADERBOARD")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
						.ColorAndOpacity(FLinearColor(1.0f, 0.82f, 0.25f, 1.0f))
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FMargin(0.0f, 4.0f, 0.0f, 0.0f))
					[
						SNew(STextBlock)
						.Text_Lambda([this]()
						{
							const FGASBlasterHUDViewData Data = GetViewData();
							if (Data.LeaderboardRows.Num() == 0)
							{
								return FText::FromString(TEXT("Waiting for players..."));
							}
							TArray<FString> Lines;
							for (int32 Idx = 0; Idx < FMath::Min(6, Data.LeaderboardRows.Num()); ++Idx)
							{
								const FGASBlasterLeaderboardRow& Row = Data.LeaderboardRows[Idx];
								Lines.Add(FString::Printf(TEXT("%s%s%d. %s  [%d K / %d D]"),
									Row.bIsLeader ? TEXT("* ") : TEXT("  "),
									Row.bIsLocalPlayer ? TEXT("[YOU] ") : TEXT(""),
									Idx + 1,
									*Row.PlayerName,
									Row.Score,
									Row.Defeats));
							}
							return FText::FromString(FString::Join(Lines, TEXT("\n")));
						})
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
						.ColorAndOpacity(FLinearColor(0.90f, 0.93f, 0.98f, 1.0f))
					]
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(FMargin(0.0f, 8.0f, 0.0f, 0.0f))
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.08f, 0.04f, 0.05f, 0.72f))
				.Padding(FMargin(12.0f, 8.0f))
				.Visibility_Lambda([this]()
				{
					return GetViewData().KillFeedLines.Num() > 0 ? EVisibility::Visible : EVisibility::Collapsed;
				})
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						return FText::FromString(FString::Join(GetViewData().KillFeedLines, TEXT("\n")));
					})
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
					.ColorAndOpacity(FLinearColor(1.0f, 0.72f, 0.62f, 1.0f))
				]
			]
		]

		// Center Overlay: Warmup / Cooldown Winner / Pickup Prompt
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.04f, 0.05f, 0.09f, 0.85f))
				.Padding(FMargin(28.0f, 18.0f))
				.Visibility_Lambda([this]()
				{
					return GetViewData().bShowCenterAnnouncement ? EVisibility::Visible : EVisibility::Collapsed;
				})
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return FText::FromString(GetViewData().CenterAnnouncement); })
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 18))
					.ColorAndOpacity(FLinearColor(1.0f, 0.90f, 0.38f, 1.0f))
					.Justification(ETextJustify::Center)
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(FMargin(0.0f, 90.0f, 0.0f, 0.0f))
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.05f, 0.12f, 0.18f, 0.82f))
				.Padding(FMargin(14.0f, 6.0f))
				.Visibility_Lambda([this]()
				{
					return !GetViewData().OverlapWeaponPrompt.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed;
				})
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return FText::FromString(GetViewData().OverlapWeaponPrompt); })
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
					.ColorAndOpacity(FLinearColor(0.35f, 0.95f, 1.0f, 1.0f))
				]
			]
		]

		// Bottom Left: Health, Shield & Active GAS Tags
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(20.0f, 0.0f, 0.0f, 20.0f))
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(FLinearColor(0.04f, 0.06f, 0.10f, 0.78f))
			.Padding(FMargin(16.0f, 12.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						const FGASBlasterHUDViewData Data = GetViewData();
						return FText::FromString(FString::Printf(TEXT("SHIELD  %d / %d"),
							FMath::CeilToInt(Data.Shield), FMath::CeilToInt(Data.MaxShield)));
					})
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
					.ColorAndOpacity(FLinearColor(0.28f, 0.82f, 1.0f, 1.0f))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(0.0f, 3.0f, 0.0f, 8.0f))
				[
					SNew(SBox)
					.WidthOverride(240.0f)
					.HeightOverride(10.0f)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()
						[
							SNew(SBorder)
							.BorderImage(WhiteBrush)
							.BorderBackgroundColor(FLinearColor(0.12f, 0.16f, 0.22f, 1.0f))
						]
						+ SOverlay::Slot()
						.HAlign(HAlign_Left)
						[
							SNew(SBox)
							.WidthOverride_Lambda([this]()
							{
								const FGASBlasterHUDViewData Data = GetViewData();
								const float Ratio = (Data.MaxShield > 0.0f) ? FMath::Clamp(Data.Shield / Data.MaxShield, 0.0f, 1.0f) : 0.0f;
								return 240.0f * Ratio;
							})
							[
								SNew(SBorder)
								.BorderImage(WhiteBrush)
								.BorderBackgroundColor(FLinearColor(0.18f, 0.75f, 1.0f, 1.0f))
							]
						]
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						const FGASBlasterHUDViewData Data = GetViewData();
						return FText::FromString(FString::Printf(TEXT("HEALTH  %d / %d"),
							FMath::CeilToInt(Data.Health), FMath::CeilToInt(Data.MaxHealth)));
					})
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
					.ColorAndOpacity(FLinearColor(0.32f, 0.95f, 0.48f, 1.0f))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(0.0f, 3.0f, 0.0f, 8.0f))
				[
					SNew(SBox)
					.WidthOverride(240.0f)
					.HeightOverride(14.0f)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()
						[
							SNew(SBorder)
							.BorderImage(WhiteBrush)
							.BorderBackgroundColor(FLinearColor(0.18f, 0.10f, 0.10f, 1.0f))
						]
						+ SOverlay::Slot()
						.HAlign(HAlign_Left)
						[
							SNew(SBox)
							.WidthOverride_Lambda([this]()
							{
								const FGASBlasterHUDViewData Data = GetViewData();
								const float Ratio = (Data.MaxHealth > 0.0f) ? FMath::Clamp(Data.Health / Data.MaxHealth, 0.0f, 1.0f) : 0.0f;
								return 240.0f * Ratio;
							})
							[
								SNew(SBorder)
								.BorderImage(WhiteBrush)
								.BorderBackgroundColor(FLinearColor(0.22f, 0.88f, 0.42f, 1.0f))
							]
						]
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return FText::FromString(GetViewData().ActiveGASTagsText); })
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
					.ColorAndOpacity(FLinearColor(0.95f, 0.86f, 0.45f, 1.0f))
				]
			]
		]

		// Bottom Right: Weapon Ammo & Controls Help
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.0f, 0.0f, 20.0f, 20.0f))
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(FLinearColor(0.04f, 0.06f, 0.10f, 0.78f))
			.Padding(FMargin(16.0f, 12.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Right)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return FText::FromString(GetViewData().WeaponName); })
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
					.ColorAndOpacity(FLinearColor(0.35f, 0.90f, 1.0f, 1.0f))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Right)
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						const FGASBlasterHUDViewData Data = GetViewData();
						return FText::FromString(FString::Printf(TEXT("%d / %d   (Reserve: %d)"),
							Data.WeaponAmmo, Data.WeaponMagCapacity, Data.CarriedAmmo));
					})
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 20))
					.ColorAndOpacity(FLinearColor::White)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Right)
				.Padding(FMargin(0.0f, 6.0f, 0.0f, 0.0f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("WASD Move | LMB Fire | RMB Aim | R Reload | E Equip/Swap | G Grenade | V 1P/3P | C Crouch")))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
					.ColorAndOpacity(FLinearColor(0.70f, 0.75f, 0.82f, 1.0f))
				]
			]
		]
	];
}

void SGASBlasterHUDWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	// Rebuild HUD snapshot once per frame instead of 16x per frame across individual Slate attribute lambdas
	if (OwnerController.IsValid())
	{
		CachedViewData = OwnerController->BuildHUDViewData();
	}
}

int32 SGASBlasterHUDWidget::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	int32 OutLayerId = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const FGASBlasterHUDViewData Data = GetViewData();
	if (Data.bIsEliminated)
	{
		return OutLayerId;
	}

	// Draw dynamic center crosshair
	const FVector2D LocalSize = AllottedGeometry.GetLocalSize();
	const FVector2D Center = LocalSize * 0.5f;
	const float Spread = FMath::Clamp(Data.CrosshairSpreadPx, 6.0f, 44.0f);
	const float LineLen = 10.0f;
	const float Thickness = 2.0f;
	const FLinearColor CrosshairColor = Data.bCrosshairOnTarget
		? FLinearColor(1.0f, 0.18f, 0.18f, 0.95f)
		: FLinearColor(0.95f, 0.98f, 1.0f, 0.92f);

	auto DrawSegment = [&](const FVector2D& A, const FVector2D& B)
	{
		TArray<FVector2D> Points;
		Points.Add(A);
		Points.Add(B);
		FSlateDrawElement::MakeLines(OutDrawElements, OutLayerId + 1, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, CrosshairColor, true, Thickness);
	};

	DrawSegment(Center + FVector2D(-Spread - LineLen, 0.0f), Center + FVector2D(-Spread, 0.0f));
	DrawSegment(Center + FVector2D(Spread, 0.0f), Center + FVector2D(Spread + LineLen, 0.0f));
	DrawSegment(Center + FVector2D(0.0f, -Spread - LineLen), Center + FVector2D(0.0f, -Spread));
	DrawSegment(Center + FVector2D(0.0f, Spread), Center + FVector2D(0.0f, Spread + LineLen));

	// Center dot
	DrawSegment(Center + FVector2D(-1.5f, 0.0f), Center + FVector2D(1.5f, 0.0f));

	return OutLayerId + 1;
}
