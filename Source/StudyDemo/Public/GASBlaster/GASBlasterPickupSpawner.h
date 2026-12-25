// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "GASBlasterPickupSpawner.generated.h"

class AGASBlasterPickup;
class UStaticMeshComponent;

UCLASS()
class STUDYDEMO_API AGASBlasterPickupSpawner : public AActor
{
	GENERATED_BODY()

public:
	AGASBlasterPickupSpawner();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GASBlaster|Pickup")
	EGASBlasterPickupType PickupType = EGASBlasterPickupType::Health;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GASBlaster|Pickup")
	float RespawnDelay = 10.0f;

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Pickup")
	void SpawnPickupNow();

	FORCEINLINE AGASBlasterPickup* GetSpawnedPickup() const { return SpawnedPickup; }

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnSpawnedPickupDestroyed(AActor* DestroyedActor);

private:
	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Pickup")
	TObjectPtr<UStaticMeshComponent> PadMesh;

	UPROPERTY()
	TObjectPtr<AGASBlasterPickup> SpawnedPickup;

	FTimerHandle RespawnTimerHandle;
};
