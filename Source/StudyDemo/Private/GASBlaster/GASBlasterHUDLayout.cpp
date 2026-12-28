// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterHUDLayout.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "CommonInputModeTypes.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	UBorder* MakePanelBorder(UWidgetTree* Tree, const TCHAR* Name, const FLinearColor& BgColor, const FMargin& Padding)
	{
		UBorder* Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
		Border->SetVisibility(ESlateVisibility::HitTestInvisible);
		Border->SetBrush(FSlateColorBrush(FLinearColor::White));
		Border->SetBrushColor(BgColor);
		Border->SetPadding(Padding);
		return Border;
	}

	UCommonTextBlock* MakeCommonText(
		UWidgetTree* Tree,
		const TCHAR* Name,
		const FString& InitialText,
		const FName& Typeface,
		int32 FontSize,
		const FLinearColor& Color,
		ETextJustify::Type Justification = ETextJustify::Left)
	{
		UCommonTextBlock* Text = Tree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), Name);
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
		Text->SetText(FText::FromString(InitialText));
		Text->SetFont(FCoreStyle::GetDefaultFontStyle(Typeface, FontSize));
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetJustification(Justification);
		return Text;
	}

	UProgressBar* MakeStyledBar(UWidgetTree* Tree, const TCHAR* Name, const FLinearColor& BgColor, const FLinearColor& FillColor)
	{
		UProgressBar* Bar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), Name);
		Bar->SetVisibility(ESlateVisibility::HitTestInvisible);
		FProgressBarStyle BarStyle = Bar->GetWidgetStyle();
		BarStyle.BackgroundImage = FSlateColorBrush(BgColor);
		BarStyle.FillImage = FSlateColorBrush(FLinearColor::White);
		Bar->SetWidgetStyle(BarStyle);
		Bar->SetFillColorAndOpacity(FillColor);
		Bar->SetPercent(1.0f);
		return Bar;
	}
}

UGASBlasterHUDLayout::UGASBlasterHUDLayout(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bAutoActivate = false;
	bSupportsActivationFocus = true;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

TOptional<FUIInputConfig> UGASBlasterHUDLayout::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Game, EMouseCaptureMode::CapturePermanently, EMouseLockMode::LockInFullscreen, true);
}

void UGASBlasterHUDLayout::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultWidgetTree();
	}
}

void UGASBlasterHUDLayout::BuildDefaultWidgetTree()
{
	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("HUDRootOverlay"));
	RootOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = RootOverlay;

	const FLinearColor DarkPanel(0.04f, 0.06f, 0.10f, 0.78f);

	// 1. Top Center: Match Banner + Countdown + Leader
	{
		UBorder* TopCenterBorder = MakePanelBorder(WidgetTree, TEXT("TopCenterBorder"), DarkPanel, FMargin(20.0f, 10.0f));
		UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TopCenterVBox"));
		VBox->SetVisibility(ESlateVisibility::HitTestInvisible);

		MatchBannerText = MakeCommonText(WidgetTree, TEXT("MatchBannerText"), TEXT("FFA DEATHMATCH"), TEXT("Bold"), 14, FLinearColor(0.95f, 0.85f, 0.30f, 1.0f), ETextJustify::Center);
		CountdownText = MakeCommonText(WidgetTree, TEXT("CountdownText"), TEXT("00:00"), TEXT("Bold"), 24, FLinearColor::White, ETextJustify::Center);
		LeaderText = MakeCommonText(WidgetTree, TEXT("LeaderText"), TEXT("Leader: None"), TEXT("Regular"), 11, FLinearColor(0.75f, 0.90f, 1.0f, 1.0f), ETextJustify::Center);

		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(MatchBannerText)) { S->SetHorizontalAlignment(HAlign_Center); }
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(CountdownText)) { S->SetHorizontalAlignment(HAlign_Center); }
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(LeaderText)) { S->SetHorizontalAlignment(HAlign_Center); }

		TopCenterBorder->SetContent(VBox);
		if (UOverlaySlot* OverlaySlot = RootOverlay->AddChildToOverlay(TopCenterBorder))
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Center);
			OverlaySlot->SetVerticalAlignment(VAlign_Top);
			OverlaySlot->SetPadding(FMargin(0.0f, 16.0f, 0.0f, 0.0f));
		}
	}

	// 2. Top Left: Personal Score + UnLua & GAS Status
	{
		UBorder* TopLeftBorder = MakePanelBorder(WidgetTree, TEXT("TopLeftBorder"), FLinearColor(0.04f, 0.06f, 0.10f, 0.74f), FMargin(14.0f, 10.0f));
		UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TopLeftVBox"));
		VBox->SetVisibility(ESlateVisibility::HitTestInvisible);

		ScoreAndViewText = MakeCommonText(WidgetTree, TEXT("ScoreAndViewText"), TEXT("KILLS: 0   |   DEFEATS: 0   |   VIEW: 3P"), TEXT("Bold"), 12, FLinearColor(0.92f, 0.96f, 1.0f, 1.0f));
		LuaStatusText = MakeCommonText(WidgetTree, TEXT("LuaStatusText"), TEXT("UnLua + GAS Ready"), TEXT("Regular"), 10, FLinearColor(0.55f, 0.95f, 0.72f, 1.0f));

		VBox->AddChildToVerticalBox(ScoreAndViewText);
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(LuaStatusText)) { S->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f)); }

		TopLeftBorder->SetContent(VBox);
		if (UOverlaySlot* OverlaySlot = RootOverlay->AddChildToOverlay(TopLeftBorder))
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Left);
			OverlaySlot->SetVerticalAlignment(VAlign_Top);
			OverlaySlot->SetPadding(FMargin(20.0f, 16.0f, 0.0f, 0.0f));
		}
	}

	// 3. Top Right: FFA Leaderboard & Kill Feed
	{
		UVerticalBox* RightVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TopRightVBox"));
		RightVBox->SetVisibility(ESlateVisibility::HitTestInvisible);

		UBorder* BoardBorder = MakePanelBorder(WidgetTree, TEXT("LeaderboardBorder"), FLinearColor(0.04f, 0.06f, 0.10f, 0.74f), FMargin(14.0f, 10.0f));
		UVerticalBox* BoardVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LeaderboardVBox"));
		BoardVBox->SetVisibility(ESlateVisibility::HitTestInvisible);

		UCommonTextBlock* BoardHeader = MakeCommonText(WidgetTree, TEXT("BoardHeader"), TEXT("FFA LEADERBOARD"), TEXT("Bold"), 11, FLinearColor(1.0f, 0.82f, 0.25f, 1.0f));
		LeaderboardText = MakeCommonText(WidgetTree, TEXT("LeaderboardText"), TEXT("Waiting for players..."), TEXT("Regular"), 10, FLinearColor(0.90f, 0.93f, 0.98f, 1.0f));

		BoardVBox->AddChildToVerticalBox(BoardHeader);
		if (UVerticalBoxSlot* S = BoardVBox->AddChildToVerticalBox(LeaderboardText)) { S->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f)); }
		BoardBorder->SetContent(BoardVBox);
		RightVBox->AddChildToVerticalBox(BoardBorder);

		KillFeedContainer = MakePanelBorder(WidgetTree, TEXT("KillFeedContainer"), FLinearColor(0.08f, 0.04f, 0.05f, 0.72f), FMargin(12.0f, 8.0f));
		KillFeedContainer->SetVisibility(ESlateVisibility::Collapsed);
		KillFeedText = MakeCommonText(WidgetTree, TEXT("KillFeedText"), TEXT(""), TEXT("Bold"), 10, FLinearColor(1.0f, 0.72f, 0.62f, 1.0f));
		KillFeedContainer->SetContent(KillFeedText);
		if (UVerticalBoxSlot* S = RightVBox->AddChildToVerticalBox(KillFeedContainer)) { S->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f)); }

		if (UOverlaySlot* OverlaySlot = RootOverlay->AddChildToOverlay(RightVBox))
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Right);
			OverlaySlot->SetVerticalAlignment(VAlign_Top);
			OverlaySlot->SetPadding(FMargin(0.0f, 16.0f, 20.0f, 0.0f));
		}
	}

	// 4. Center Overlay: Warmup / Cooldown Winner & Weapon Pickup Prompt
	{
		UVerticalBox* CenterVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CenterVBox"));
		CenterVBox->SetVisibility(ESlateVisibility::HitTestInvisible);

		CenterAnnouncementContainer = MakePanelBorder(WidgetTree, TEXT("CenterAnnouncementContainer"), FLinearColor(0.04f, 0.05f, 0.09f, 0.85f), FMargin(28.0f, 18.0f));
		CenterAnnouncementContainer->SetVisibility(ESlateVisibility::Collapsed);
		CenterAnnouncementText = MakeCommonText(WidgetTree, TEXT("CenterAnnouncementText"), TEXT(""), TEXT("Bold"), 18, FLinearColor(1.0f, 0.90f, 0.38f, 1.0f), ETextJustify::Center);
		CenterAnnouncementContainer->SetContent(CenterAnnouncementText);
		if (UVerticalBoxSlot* S = CenterVBox->AddChildToVerticalBox(CenterAnnouncementContainer)) { S->SetHorizontalAlignment(HAlign_Center); }

		OverlapPromptContainer = MakePanelBorder(WidgetTree, TEXT("OverlapPromptContainer"), FLinearColor(0.05f, 0.12f, 0.18f, 0.82f), FMargin(14.0f, 6.0f));
		OverlapPromptContainer->SetVisibility(ESlateVisibility::Collapsed);
		OverlapPromptText = MakeCommonText(WidgetTree, TEXT("OverlapPromptText"), TEXT(""), TEXT("Bold"), 12, FLinearColor(0.35f, 0.95f, 1.0f, 1.0f), ETextJustify::Center);
		OverlapPromptContainer->SetContent(OverlapPromptText);
		if (UVerticalBoxSlot* S = CenterVBox->AddChildToVerticalBox(OverlapPromptContainer))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.0f, 90.0f, 0.0f, 0.0f));
		}

		if (UOverlaySlot* OverlaySlot = RootOverlay->AddChildToOverlay(CenterVBox))
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Center);
			OverlaySlot->SetVerticalAlignment(VAlign_Center);
		}
	}

	// 5. Bottom Left: Shield, Health & Active GAS Tags
	{
		UBorder* BottomLeftBorder = MakePanelBorder(WidgetTree, TEXT("BottomLeftBorder"), DarkPanel, FMargin(16.0f, 12.0f));
		UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BottomLeftVBox"));
		VBox->SetVisibility(ESlateVisibility::HitTestInvisible);

		ShieldLabelText = MakeCommonText(WidgetTree, TEXT("ShieldLabelText"), TEXT("SHIELD  0 / 100"), TEXT("Bold"), 11, FLinearColor(0.28f, 0.82f, 1.0f, 1.0f));
		VBox->AddChildToVerticalBox(ShieldLabelText);

		USizeBox* ShieldSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ShieldSizeBox"));
		ShieldSizeBox->SetWidthOverride(240.0f);
		ShieldSizeBox->SetHeightOverride(10.0f);
		ShieldProgressBar = MakeStyledBar(WidgetTree, TEXT("ShieldProgressBar"), FLinearColor(0.12f, 0.16f, 0.22f, 1.0f), FLinearColor(0.18f, 0.75f, 1.0f, 1.0f));
		ShieldProgressBar->SetPercent(0.0f);
		ShieldSizeBox->AddChild(ShieldProgressBar);
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(ShieldSizeBox)) { S->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 8.0f)); }

		HealthLabelText = MakeCommonText(WidgetTree, TEXT("HealthLabelText"), TEXT("HEALTH  100 / 100"), TEXT("Bold"), 12, FLinearColor(0.32f, 0.95f, 0.48f, 1.0f));
		VBox->AddChildToVerticalBox(HealthLabelText);

		USizeBox* HealthSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HealthSizeBox"));
		HealthSizeBox->SetWidthOverride(240.0f);
		HealthSizeBox->SetHeightOverride(14.0f);
		HealthProgressBar = MakeStyledBar(WidgetTree, TEXT("HealthProgressBar"), FLinearColor(0.18f, 0.10f, 0.10f, 1.0f), FLinearColor(0.22f, 0.88f, 0.42f, 1.0f));
		HealthSizeBox->AddChild(HealthProgressBar);
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(HealthSizeBox)) { S->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 8.0f)); }

		GASTagsText = MakeCommonText(WidgetTree, TEXT("GASTagsText"), TEXT("GAS Tags: Ready"), TEXT("Regular"), 10, FLinearColor(0.95f, 0.86f, 0.45f, 1.0f));
		VBox->AddChildToVerticalBox(GASTagsText);

		BottomLeftBorder->SetContent(VBox);
		if (UOverlaySlot* OverlaySlot = RootOverlay->AddChildToOverlay(BottomLeftBorder))
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Left);
			OverlaySlot->SetVerticalAlignment(VAlign_Bottom);
			OverlaySlot->SetPadding(FMargin(20.0f, 0.0f, 0.0f, 20.0f));
		}
	}

	// 6. Bottom Right: Weapon Ammo & Controls Help
	{
		UBorder* BottomRightBorder = MakePanelBorder(WidgetTree, TEXT("BottomRightBorder"), DarkPanel, FMargin(16.0f, 12.0f));
		UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BottomRightVBox"));
		VBox->SetVisibility(ESlateVisibility::HitTestInvisible);

		WeaponNameText = MakeCommonText(WidgetTree, TEXT("WeaponNameText"), TEXT("No Weapon"), TEXT("Bold"), 13, FLinearColor(0.35f, 0.90f, 1.0f, 1.0f), ETextJustify::Right);
		AmmoText = MakeCommonText(WidgetTree, TEXT("AmmoText"), TEXT("0 / 0   (Reserve: 0)"), TEXT("Bold"), 20, FLinearColor::White, ETextJustify::Right);
		UCommonTextBlock* HelpText = MakeCommonText(
			WidgetTree,
			TEXT("ControlsHelpText"),
			TEXT("WASD Move | LMB Fire | RMB Aim | R Reload | E Equip/Swap | G Grenade | V 1P/3P | P/Esc Menu"),
			TEXT("Regular"),
			9,
			FLinearColor(0.70f, 0.75f, 0.82f, 1.0f),
			ETextJustify::Right);

		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(WeaponNameText)) { S->SetHorizontalAlignment(HAlign_Right); }
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(AmmoText)) { S->SetHorizontalAlignment(HAlign_Right); }
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(HelpText))
		{
			S->SetHorizontalAlignment(HAlign_Right);
			S->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
		}

		BottomRightBorder->SetContent(VBox);
		if (UOverlaySlot* OverlaySlot = RootOverlay->AddChildToOverlay(BottomRightBorder))
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Right);
			OverlaySlot->SetVerticalAlignment(VAlign_Bottom);
			OverlaySlot->SetPadding(FMargin(0.0f, 0.0f, 20.0f, 20.0f));
		}
	}
}

void UGASBlasterHUDLayout::RefreshFromViewData(const FGASBlasterHUDViewData& ViewData)
{
	CachedViewData = ViewData;

	if (MatchBannerText) { MatchBannerText->SetText(FText::FromString(ViewData.MatchBanner)); }
	if (CountdownText) { CountdownText->SetText(FText::FromString(ViewData.CountdownText)); }
	if (LeaderText) { LeaderText->SetText(FText::FromString(ViewData.LeaderText)); }

	if (ScoreAndViewText)
	{
		ScoreAndViewText->SetText(FText::FromString(FString::Printf(
			TEXT("KILLS: %d   |   DEFEATS: %d   |   VIEW: %s"),
			ViewData.Kills, ViewData.Defeats, *ViewData.ViewModeText)));
	}
	if (LuaStatusText) { LuaStatusText->SetText(FText::FromString(ViewData.LuaStatusText)); }

	if (LeaderboardText)
	{
		if (ViewData.LeaderboardRows.Num() == 0)
		{
			LeaderboardText->SetText(FText::FromString(TEXT("Waiting for players...")));
		}
		else
		{
			TArray<FString> Lines;
			for (int32 Idx = 0; Idx < FMath::Min(6, ViewData.LeaderboardRows.Num()); ++Idx)
			{
				const FGASBlasterLeaderboardRow& Row = ViewData.LeaderboardRows[Idx];
				Lines.Add(FString::Printf(TEXT("%s%s%d. %s  [%d K / %d D]"),
					Row.bIsLeader ? TEXT("* ") : TEXT("  "),
					Row.bIsLocalPlayer ? TEXT("[YOU] ") : TEXT(""),
					Idx + 1,
					*Row.PlayerName,
					Row.Score,
					Row.Defeats));
			}
			LeaderboardText->SetText(FText::FromString(FString::Join(Lines, TEXT("\n"))));
		}
	}

	if (KillFeedContainer && KillFeedText)
	{
		const bool bHasFeed = ViewData.KillFeedLines.Num() > 0;
		KillFeedContainer->SetVisibility(bHasFeed ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasFeed)
		{
			KillFeedText->SetText(FText::FromString(FString::Join(ViewData.KillFeedLines, TEXT("\n"))));
		}
	}

	if (CenterAnnouncementContainer && CenterAnnouncementText)
	{
		CenterAnnouncementContainer->SetVisibility(ViewData.bShowCenterAnnouncement ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (ViewData.bShowCenterAnnouncement)
		{
			CenterAnnouncementText->SetText(FText::FromString(ViewData.CenterAnnouncement));
		}
	}

	if (OverlapPromptContainer && OverlapPromptText)
	{
		const bool bHasPrompt = !ViewData.OverlapWeaponPrompt.IsEmpty();
		OverlapPromptContainer->SetVisibility(bHasPrompt ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasPrompt)
		{
			OverlapPromptText->SetText(FText::FromString(ViewData.OverlapWeaponPrompt));
		}
	}

	if (ShieldLabelText)
	{
		ShieldLabelText->SetText(FText::FromString(FString::Printf(
			TEXT("SHIELD  %d / %d"), FMath::CeilToInt(ViewData.Shield), FMath::CeilToInt(ViewData.MaxShield))));
	}
	if (ShieldProgressBar)
	{
		const float Ratio = (ViewData.MaxShield > 0.0f) ? FMath::Clamp(ViewData.Shield / ViewData.MaxShield, 0.0f, 1.0f) : 0.0f;
		ShieldProgressBar->SetPercent(Ratio);
	}

	if (HealthLabelText)
	{
		HealthLabelText->SetText(FText::FromString(FString::Printf(
			TEXT("HEALTH  %d / %d"), FMath::CeilToInt(ViewData.Health), FMath::CeilToInt(ViewData.MaxHealth))));
	}
	if (HealthProgressBar)
	{
		const float Ratio = (ViewData.MaxHealth > 0.0f) ? FMath::Clamp(ViewData.Health / ViewData.MaxHealth, 0.0f, 1.0f) : 0.0f;
		HealthProgressBar->SetPercent(Ratio);
	}

	if (GASTagsText) { GASTagsText->SetText(FText::FromString(ViewData.ActiveGASTagsText)); }
	if (WeaponNameText) { WeaponNameText->SetText(FText::FromString(ViewData.WeaponName)); }
	if (AmmoText)
	{
		AmmoText->SetText(FText::FromString(FString::Printf(
			TEXT("%d / %d   (Reserve: %d)"), ViewData.WeaponAmmo, ViewData.WeaponMagCapacity, ViewData.CarriedAmmo)));
	}
}

int32 UGASBlasterHUDLayout::NativePaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const int32 OutLayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	if (CachedViewData.bIsEliminated || bCrosshairSuppressed)
	{
		return OutLayerId;
	}

	const FVector2D LocalSize = AllottedGeometry.GetLocalSize();
	const FVector2D Center = LocalSize * 0.5f;
	const float Spread = FMath::Clamp(CachedViewData.CrosshairSpreadPx, 6.0f, 44.0f);
	const float LineLen = 10.0f;
	const float Thickness = 2.0f;
	const FLinearColor CrosshairColor = CachedViewData.bCrosshairOnTarget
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
	DrawSegment(Center + FVector2D(-1.5f, 0.0f), Center + FVector2D(1.5f, 0.0f));

	return OutLayerId + 1;
}
