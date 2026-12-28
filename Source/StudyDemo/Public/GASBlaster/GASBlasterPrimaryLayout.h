// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "GameplayTagContainer.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "GASBlasterPrimaryLayout.generated.h"

class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;

/**
 * Minimal Lyra-inspired PrimaryGameLayout (CommonUI root container).
 * Hosts exactly two GameplayTag-addressed stacks:
 *   - UI.Layer.Game (persistent combat HUD)
 *   - UI.Layer.Menu (modal pause/overlay menus)
 */
UCLASS(BlueprintType, Blueprintable)
class STUDYDEMO_API UGASBlasterPrimaryLayout : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	UGASBlasterPrimaryLayout(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|UI")
	void RegisterLayer(UPARAM(meta = (Categories = "UI.Layer")) FGameplayTag LayerTag, UCommonActivatableWidgetStack* LayerWidget);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|UI")
	UCommonActivatableWidgetStack* GetLayerWidget(UPARAM(meta = (Categories = "UI.Layer")) FGameplayTag LayerTag) const;

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|UI")
	UCommonActivatableWidget* GetActiveWidgetInLayer(UPARAM(meta = (Categories = "UI.Layer")) FGameplayTag LayerTag) const;

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|UI")
	UCommonActivatableWidget* PushWidgetToLayer(UPARAM(meta = (Categories = "UI.Layer")) FGameplayTag LayerTag, TSubclassOf<UCommonActivatableWidget> ActivatableWidgetClass);

	template <typename ActivatableWidgetT = UCommonActivatableWidget>
	ActivatableWidgetT* PushWidgetToLayerStack(FGameplayTag LayerTag, TSubclassOf<UCommonActivatableWidget> ActivatableWidgetClass)
	{
		if (UCommonActivatableWidgetStack* Layer = GetLayerWidget(LayerTag))
		{
			return Layer->AddWidget<ActivatableWidgetT>(ActivatableWidgetClass);
		}
		return nullptr;
	}

	UFUNCTION(BlueprintPure, Category = "GASBlaster|UI")
	bool HasActiveMenuWidget() const;

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(BlueprintReadOnly, Category = "GASBlaster|UI", meta = (BindWidgetOptional))
	TObjectPtr<UCommonActivatableWidgetStack> GameLayerStack;

	UPROPERTY(BlueprintReadOnly, Category = "GASBlaster|UI", meta = (BindWidgetOptional))
	TObjectPtr<UCommonActivatableWidgetStack> MenuLayerStack;

private:
	UPROPERTY(Transient)
	TMap<FGameplayTag, TObjectPtr<UCommonActivatableWidgetStack>> Layers;
};
