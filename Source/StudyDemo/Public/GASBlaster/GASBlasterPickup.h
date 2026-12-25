// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "GASBlasterPickup.generated.h"

class USphereComponent;
class UStaticMeshComponent;

UCLASS()
class STUDYDEMO_API AGASBlasterPickup : public AActor
{
	GENERATED_BODY()

public:
	AGASBlasterPickup();

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Pickup")
	void ConfigurePickup(EGASBlasterPickupType InType, float InAmount = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "GASBlaster|Pickup")
	bool TryApplyToCharacter(class AGASBlasterCharacter* Character);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_PickupType, Category = "GASBlaster|Pickup")
	EGASBlasterPickupType PickupType = EGASBlasterPickupType::Health;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GASBlaster|Pickup")
	float EffectAmount = 40.0f;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnSphereOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void OnRep_PickupType();

	void UpdateVisualForType();

private:
	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Pickup")
	TObjectPtr<USphereComponent> OverlapSphere;

	UPROPERTY(VisibleAnywhere, Category = "GASBlaster|Pickup")
	TObjectPtr<UStaticMeshComponent> PickupMesh;

	float BaseMeshZ = 20.0f;
	bool bConsumed = false;
};
