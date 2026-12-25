// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterPlayerState.h"
#include "GASBlaster/GASBlasterAbilitySystemComponent.h"
#include "GASBlaster/GASBlasterAttributeSet.h"
#include "GASBlaster/GASBlasterPlayerController.h"
#include "Net/UnrealNetwork.h"

AGASBlasterPlayerState::AGASBlasterPlayerState()
{
	SetNetUpdateFrequency(100.0f);

	AbilitySystemComponent = CreateDefaultSubobject<UGASBlasterAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	AttributeSet = CreateDefaultSubobject<UGASBlasterAttributeSet>(TEXT("AttributeSet"));
}

void AGASBlasterPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGASBlasterPlayerState, Defeats);
}

UAbilitySystemComponent* AGASBlasterPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AGASBlasterPlayerState::AddToScore(float ScoreAmount)
{
	if (!HasAuthority())
	{
		return;
	}
	SetScore(GetScore() + ScoreAmount);
	NotifyHUDStatsChanged();
}

void AGASBlasterPlayerState::AddToDefeats(int32 DefeatsAmount)
{
	if (!HasAuthority())
	{
		return;
	}
	Defeats += DefeatsAmount;
	NotifyHUDStatsChanged();
}

void AGASBlasterPlayerState::ResetMatchStats()
{
	if (!HasAuthority())
	{
		return;
	}
	SetScore(0.0f);
	Defeats = 0;
	NotifyHUDStatsChanged();
}

void AGASBlasterPlayerState::OnRep_Score()
{
	Super::OnRep_Score();
	NotifyHUDStatsChanged();
}

void AGASBlasterPlayerState::OnRep_Defeats()
{
	NotifyHUDStatsChanged();
}

void AGASBlasterPlayerState::NotifyHUDStatsChanged()
{
	if (AGASBlasterPlayerController* PC = Cast<AGASBlasterPlayerController>(GetOwner()))
	{
		PC->RefreshHUDFromPlayerState();
	}
	else if (APawn* Pawn = GetPawn())
	{
		if (AGASBlasterPlayerController* PawnPC = Cast<AGASBlasterPlayerController>(Pawn->GetController()))
		{
			PawnPC->RefreshHUDFromPlayerState();
		}
	}
}
