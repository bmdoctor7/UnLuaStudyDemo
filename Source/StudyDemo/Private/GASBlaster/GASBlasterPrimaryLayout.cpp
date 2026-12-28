// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterPrimaryLayout.h"
#include "GASBlaster/GASBlasterGameplayTags.h"
#include "Blueprint/WidgetTree.h"
#include "CommonActivatableWidget.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"

UGASBlasterPrimaryLayout::UGASBlasterPrimaryLayout(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UGASBlasterPrimaryLayout::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Build default Lyra-style 2-layer stack tree when used directly from C++ (zero Blueprint asset dependency)
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("PrimaryLayoutRoot"));
		RootOverlay->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		WidgetTree->RootWidget = RootOverlay;

		GameLayerStack = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>(UCommonActivatableWidgetStack::StaticClass(), TEXT("GameLayerStack"));
		GameLayerStack->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		GameLayerStack->SetTransitionDuration(0.0f);
		if (UOverlaySlot* GameSlot = RootOverlay->AddChildToOverlay(GameLayerStack))
		{
			GameSlot->SetHorizontalAlignment(HAlign_Fill);
			GameSlot->SetVerticalAlignment(VAlign_Fill);
		}

		MenuLayerStack = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>(UCommonActivatableWidgetStack::StaticClass(), TEXT("MenuLayerStack"));
		MenuLayerStack->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		MenuLayerStack->SetTransitionDuration(0.0f);
		if (UOverlaySlot* MenuSlot = RootOverlay->AddChildToOverlay(MenuLayerStack))
		{
			MenuSlot->SetHorizontalAlignment(HAlign_Fill);
			MenuSlot->SetVerticalAlignment(VAlign_Fill);
		}
	}

	if (GameLayerStack)
	{
		RegisterLayer(GASBlasterTags::UI_Layer_Game.GetTag(), GameLayerStack);
	}
	if (MenuLayerStack)
	{
		RegisterLayer(GASBlasterTags::UI_Layer_Menu.GetTag(), MenuLayerStack);
	}
}

void UGASBlasterPrimaryLayout::RegisterLayer(FGameplayTag LayerTag, UCommonActivatableWidgetStack* LayerWidget)
{
	if (!LayerTag.IsValid() || !LayerWidget)
	{
		return;
	}
	Layers.Add(LayerTag, LayerWidget);
}

UCommonActivatableWidgetStack* UGASBlasterPrimaryLayout::GetLayerWidget(FGameplayTag LayerTag) const
{
	if (const TObjectPtr<UCommonActivatableWidgetStack>* Found = Layers.Find(LayerTag))
	{
		return Found->Get();
	}
	return nullptr;
}

UCommonActivatableWidget* UGASBlasterPrimaryLayout::GetActiveWidgetInLayer(FGameplayTag LayerTag) const
{
	if (UCommonActivatableWidgetStack* Layer = GetLayerWidget(LayerTag))
	{
		return Layer->GetActiveWidget();
	}
	return nullptr;
}

UCommonActivatableWidget* UGASBlasterPrimaryLayout::PushWidgetToLayer(FGameplayTag LayerTag, TSubclassOf<UCommonActivatableWidget> ActivatableWidgetClass)
{
	return PushWidgetToLayerStack<UCommonActivatableWidget>(LayerTag, ActivatableWidgetClass);
}

bool UGASBlasterPrimaryLayout::HasActiveMenuWidget() const
{
	return GetActiveWidgetInLayer(GASBlasterTags::UI_Layer_Menu.GetTag()) != nullptr;
}
