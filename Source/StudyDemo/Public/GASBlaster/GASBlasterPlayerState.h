// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"
#include "GASBlasterPlayerState.generated.h"

class UGASBlasterAbilitySystemComponent;
class UGASBlasterAttributeSet;

UCLASS()
class STUDYDEMO_API AGASBlasterPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AGASBlasterPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UGASBlasterAbilitySystemComponent* GetGASBlasterASC() const { return AbilitySystemComponent; }
	UGASBlasterAttributeSet* GetAttributeSet() const { return AttributeSet; }

	virtual void OnRep_Score() override;

	UFUNCTION()
	void OnRep_Defeats();

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Score")
	void AddToScore(float ScoreAmount);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Score")
	void AddToDefeats(int32 DefeatsAmount);

	UFUNCTION(BlueprintPure, Category = "GASBlaster|Score")
	int32 GetDefeats() const { return Defeats; }

	UFUNCTION(BlueprintPure, Category = "GASBlaster|Score")
	int32 GetKillsInt() const { return FMath::RoundToInt(GetScore()); }

	void ResetMatchStats();

private:
	void NotifyHUDStatsChanged();

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|GAS")
	TObjectPtr<UGASBlasterAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UGASBlasterAttributeSet> AttributeSet;

	UPROPERTY(ReplicatedUsing = OnRep_Defeats)
	int32 Defeats = 0;
};
