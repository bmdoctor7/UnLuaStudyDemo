// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterPauseMenu.h"
#include "GASBlaster/GASBlasterCharacter.h"
#include "GASBlaster/GASBlasterPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "CommonInputModeTypes.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"

// ============================================================================
// UGASBlasterCommonButtonStyle
// ============================================================================

UGASBlasterCommonButtonStyle::UGASBlasterCommonButtonStyle()
{
	bSingleMaterial = false;
	NormalBase = FSlateColorBrush(FLinearColor(0.11f, 0.16f, 0.24f, 0.95f));
	NormalHovered = FSlateColorBrush(FLinearColor(0.18f, 0.34f, 0.52f, 0.98f));
	NormalPressed = FSlateColorBrush(FLinearColor(0.12f, 0.48f, 0.68f, 1.0f));
	SelectedBase = NormalHovered;
	SelectedHovered = NormalHovered;
	SelectedPressed = NormalPressed;
	Disabled = FSlateColorBrush(FLinearColor(0.08f, 0.09f, 0.11f, 0.70f));
	ButtonPadding = FMargin(18.0f, 10.0f);
	CustomPadding = FMargin(0.0f);
}

// ============================================================================
// UGASBlasterCommonButton
// ============================================================================

UGASBlasterCommonButton::UGASBlasterCommonButton()
{
	SetStyle(UGASBlasterCommonButtonStyle::StaticClass());
	SetMinDimensions(260, 44);
}

void UGASBlasterCommonButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Populate WidgetTree->RootWidget BEFORE UCommonButtonBase::Initialize() wraps it into RootButton
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UOverlay* ContentOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("ButtonContentOverlay"));
		ContentOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
		WidgetTree->RootWidget = ContentOverlay;

		LabelText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("ButtonLabelText"));
		LabelText->SetVisibility(ESlateVisibility::HitTestInvisible);
		LabelText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 13));
		LabelText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.97f, 1.0f, 1.0f)));
		LabelText->SetJustification(ETextJustify::Center);
		LabelText->SetText(PendingLabel.IsEmpty() ? FText::FromString(TEXT("Action")) : PendingLabel);

		if (UOverlaySlot* OverlaySlot = ContentOverlay->AddChildToOverlay(LabelText))
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Center);
			OverlaySlot->SetVerticalAlignment(VAlign_Center);
		}
	}
}

void UGASBlasterCommonButton::SetButtonLabel(const FText& InLabel)
{
	PendingLabel = InLabel;
	if (LabelText)
	{
		LabelText->SetText(InLabel);
	}
}

// ============================================================================
// UGASBlasterPauseMenu
// ============================================================================

UGASBlasterPauseMenu::UGASBlasterPauseMenu(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bAutoActivate = false;
	bIsBackHandler = true;
	bIsModal = true;
	bSupportsActivationFocus = true;
	SetIsFocusable(true);
}

TOptional<FUIInputConfig> UGASBlasterPauseMenu::GetDesiredInputConfig() const
{
	FUIInputConfig Config(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
	Config.bIgnoreMoveInput = true;
	Config.bIgnoreLookInput = true;
	return Config;
}

void UGASBlasterPauseMenu::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultWidgetTree();
	}
}

void UGASBlasterPauseMenu::BuildDefaultWidgetTree()
{
	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("PauseMenuRootOverlay"));
	RootOverlay->SetVisibility(ESlateVisibility::Visible);
	WidgetTree->RootWidget = RootOverlay;

	// Translucent full-screen dim backdrop
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PauseBackdrop"));
	Backdrop->SetBrush(FSlateColorBrush(FLinearColor::White));
	Backdrop->SetBrushColor(FLinearColor(0.01f, 0.02f, 0.04f, 0.58f));
	if (UOverlaySlot* BackdropSlot = RootOverlay->AddChildToOverlay(Backdrop))
	{
		BackdropSlot->SetHorizontalAlignment(HAlign_Fill);
		BackdropSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// Centered modal card
	UBorder* CardBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PauseCardBorder"));
	CardBorder->SetBrush(FSlateColorBrush(FLinearColor::White));
	CardBorder->SetBrushColor(FLinearColor(0.04f, 0.06f, 0.11f, 0.94f));
	CardBorder->SetPadding(FMargin(32.0f, 26.0f));

	UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PauseCardVBox"));

	UCommonTextBlock* TitleText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("PauseTitleText"));
	TitleText->SetText(FText::FromString(TEXT("FFA MATCH MENU (CommonUI)")));
	TitleText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 18));
	TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(0.98f, 0.86f, 0.32f, 1.0f)));
	TitleText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(TitleText))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}

	StatsSummaryText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("PauseStatsSummary"));
	StatsSummaryText->SetText(FText::FromString(TEXT("UI.Layer.Menu Active  |  Game Input Suspended")));
	StatsSummaryText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 10));
	StatsSummaryText->SetColorAndOpacity(FSlateColor(FLinearColor(0.62f, 0.92f, 0.78f, 1.0f)));
	StatsSummaryText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(StatsSummaryText))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 20.0f));
	}

	ResumeButton = WidgetTree->ConstructWidget<UGASBlasterCommonButton>(UGASBlasterCommonButton::StaticClass(), TEXT("ResumeButton"));
	ResumeButton->SetButtonLabel(FText::FromString(TEXT("Resume Match  [P / Esc]")));
	ResumeButton->OnClicked().AddUObject(this, &UGASBlasterPauseMenu::HandleResumeClicked);
	if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(ResumeButton))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
	}

	ToggleViewButton = WidgetTree->ConstructWidget<UGASBlasterCommonButton>(UGASBlasterCommonButton::StaticClass(), TEXT("ToggleViewButton"));
	ToggleViewButton->SetButtonLabel(FText::FromString(TEXT("Switch Camera View (3P / 1P)")));
	ToggleViewButton->OnClicked().AddUObject(this, &UGASBlasterPauseMenu::HandleToggleViewClicked);
	if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(ToggleViewButton))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
	}

	QuitButton = WidgetTree->ConstructWidget<UGASBlasterCommonButton>(UGASBlasterCommonButton::StaticClass(), TEXT("QuitButton"));
	QuitButton->SetButtonLabel(FText::FromString(TEXT("Quit Match")));
	QuitButton->OnClicked().AddUObject(this, &UGASBlasterPauseMenu::HandleQuitClicked);
	if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(QuitButton))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
	}

	CardBorder->SetContent(VBox);
	if (UOverlaySlot* CardSlot = RootOverlay->AddChildToOverlay(CardBorder))
	{
		CardSlot->SetHorizontalAlignment(HAlign_Center);
		CardSlot->SetVerticalAlignment(VAlign_Center);
	}
}

void UGASBlasterPauseMenu::NativeOnActivated()
{
	Super::NativeOnActivated();
	RefreshHeaderAndToggleText();

	if (AGASBlasterPlayerController* PC = GetOwningPlayer<AGASBlasterPlayerController>())
	{
		PC->NotifyPauseMenuStateChanged(true);
	}
}

void UGASBlasterPauseMenu::NativeOnDeactivated()
{
	if (AGASBlasterPlayerController* PC = GetOwningPlayer<AGASBlasterPlayerController>())
	{
		PC->NotifyPauseMenuStateChanged(false);
	}

	Super::NativeOnDeactivated();
}

UWidget* UGASBlasterPauseMenu::NativeGetDesiredFocusTarget() const
{
	return ResumeButton;
}

FReply UGASBlasterPauseMenu::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::P)
	{
		DeactivateWidget();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UGASBlasterPauseMenu::RefreshHeaderAndToggleText()
{
	AGASBlasterPlayerController* PC = GetOwningPlayer<AGASBlasterPlayerController>();
	if (!PC)
	{
		return;
	}

	const FGASBlasterHUDViewData Data = PC->BuildHUDViewData();
	if (StatsSummaryText)
	{
		StatsSummaryText->SetText(FText::FromString(FString::Printf(
			TEXT("Kills: %d  |  Defeats: %d  |  View: %s  |  UI.Layer.Menu Active"),
			Data.Kills, Data.Defeats, *Data.ViewModeText)));
	}

	if (ToggleViewButton)
	{
		const FString NextView = (Data.ViewModeText == TEXT("1P")) ? TEXT("3P") : TEXT("1P");
		ToggleViewButton->SetButtonLabel(FText::FromString(FString::Printf(TEXT("Switch Camera to %s  [V]"), *NextView)));
	}
}

void UGASBlasterPauseMenu::HandleResumeClicked()
{
	DeactivateWidget();
}

void UGASBlasterPauseMenu::HandleToggleViewClicked()
{
	if (AGASBlasterPlayerController* PC = GetOwningPlayer<AGASBlasterPlayerController>())
	{
		if (AGASBlasterCharacter* Char = Cast<AGASBlasterCharacter>(PC->GetPawn()))
		{
			Char->ViewTogglePressed();
		}
	}
	RefreshHeaderAndToggleText();
}

void UGASBlasterPauseMenu::HandleQuitClicked()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
	}
}
