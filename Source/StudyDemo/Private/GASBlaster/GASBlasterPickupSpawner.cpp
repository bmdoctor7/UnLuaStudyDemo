// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterPickupSpawner.h"
#include "GASBlaster/GASBlasterPickup.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AGASBlasterPickupSpawner::AGASBlasterPickupSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	PadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PadMesh"));
	SetRootComponent(PadMesh);
	PadMesh->SetRelativeScale3D(FVector(1.1f, 1.1f, 0.08f));
	PadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylFinder.Succeeded())
	{
		PadMesh->SetStaticMesh(CylFinder.Object);
	}
}

void AGASBlasterPickupSpawner::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* PadMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		PadMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.22f, 0.25f, 0.30f, 1.0f));
		PadMesh->SetMaterial(0, PadMat);
	}

	if (HasAuthority())
	{
		SpawnPickupNow();
	}
}

void AGASBlasterPickupSpawner::SpawnPickupNow()
{
	if (!HasAuthority() || !GetWorld() || SpawnedPickup)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector SpawnLoc = GetActorLocation() + FVector(0.0f, 0.0f, 45.0f);
	SpawnedPickup = GetWorld()->SpawnActor<AGASBlasterPickup>(AGASBlasterPickup::StaticClass(), SpawnLoc, FRotator::ZeroRotator, Params);
	if (SpawnedPickup)
	{
		SpawnedPickup->ConfigurePickup(PickupType);
		SpawnedPickup->OnDestroyed.AddDynamic(this, &AGASBlasterPickupSpawner::OnSpawnedPickupDestroyed);
	}
}

void AGASBlasterPickupSpawner::OnSpawnedPickupDestroyed(AActor* DestroyedActor)
{
	if (DestroyedActor == SpawnedPickup)
	{
		SpawnedPickup = nullptr;
		if (HasAuthority() && GetWorld())
		{
			GetWorldTimerManager().SetTimer(
				RespawnTimerHandle,
				this,
				&AGASBlasterPickupSpawner::SpawnPickupNow,
				RespawnDelay,
				false);
		}
	}
}
