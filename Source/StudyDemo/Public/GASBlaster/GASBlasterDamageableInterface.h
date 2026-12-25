// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GASBlasterDamageableInterface.generated.h"

UINTERFACE(MinimalAPI)
class UGASBlasterDamageable : public UInterface
{
	GENERATED_BODY()
};

class STUDYDEMO_API IGASBlasterDamageable
{
	GENERATED_BODY()

public:
	virtual bool IsEliminated() const = 0;
	virtual void OnGASDamageTaken(AController* InstigatorController, AActor* DamageCauser, float DamageApplied, bool bHeadshot) = 0;
	virtual void OnGASEliminated(AController* InstigatorController, AActor* DamageCauser, bool bHeadshot) = 0;
};
