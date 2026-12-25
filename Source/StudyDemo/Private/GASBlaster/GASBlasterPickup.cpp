// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterPickup.h"
#include "GASBlaster/GASBlasterAbilitySystemComponent.h"
#include "GASBlaster/GASBlasterCharacter.h"
#include "GASBlaster/GASBlasterGameplayEffects.h"
#include "GASBlaster/GASBlasterGameplayTags.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

AGASBlasterPickup::AGASBlasterPickup()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	OverlapSphere = CreateDefaultSubobject<USphereComponent>(TEXT("OverlapSphere"));
	SetRootComponent(OverlapSphere);
	OverlapSphere->InitSphereRadius(68.0f);
	OverlapSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	OverlapSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	OverlapSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	PickupMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PickupMesh"));
	PickupMesh->SetupAttachment(OverlapSphere);
	PickupMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PickupMesh->SetRelativeLocation(FVector(0.0f, 0.0f, BaseMeshZ));
	PickupMesh->SetRelativeScale3D(FVector(0.45f));
}

void AGASBlasterPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGASBlasterPickup, PickupType);
}

void AGASBlasterPickup::BeginPlay()
{
	Super::BeginPlay();

	UpdateVisualForType();

	if (HasAuthority())
	{
		OverlapSphere->OnComponentBeginOverlap.AddDynamic(this, &AGASBlasterPickup::OnSphereOverlap);
	}
}

void AGASBlasterPickup::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (PickupMesh)
	{
		PickupMesh->AddLocalRotation(FRotator(0.0f, 90.0f * DeltaTime, 0.0f));
		const float TimeSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		FVector Loc = PickupMesh->GetRelativeLocation();
		Loc.Z = BaseMeshZ + FMath::Sin(TimeSec * 3.0f) * 10.0f;
		PickupMesh->SetRelativeLocation(Loc);
	}
}

void AGASBlasterPickup::ConfigurePickup(EGASBlasterPickupType InType, float InAmount)
{
	PickupType = InType;
	if (InAmount > 0.0f)
	{
		EffectAmount = InAmount;
	}
	else
	{
		switch (PickupType)
		{
		case EGASBlasterPickupType::Health: EffectAmount = 40.0f; break;
		case EGASBlasterPickupType::Shield: EffectAmount = 50.0f; break;
		case EGASBlasterPickupType::Ammo:   EffectAmount = 30.0f; break;
		default:                            EffectAmount = 1.0f;  break;
		}
	}
	UpdateVisualForType();
}

bool AGASBlasterPickup::TryApplyToCharacter(AGASBlasterCharacter* Character)
{
	if (!HasAuthority() || bConsumed || !Character || Character->IsEliminated())
	{
		return false;
	}

	UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(Character->GetAbilitySystemComponent());
	if (!ASC)
	{
		return false;
	}

	switch (PickupType)
	{
	case EGASBlasterPickupType::Health:
		ASC->ApplySetByCallerGameplayEffectToTarget(ASC, UGE_BlasterHeal::StaticClass(), GASBlasterTags::Data_Heal.GetTag(), EffectAmount, this);
		break;
	case EGASBlasterPickupType::Shield:
		ASC->ApplySetByCallerGameplayEffectToTarget(ASC, UGE_BlasterShield::StaticClass(), GASBlasterTags::Data_Shield.GetTag(), EffectAmount, this);
		break;
	case EGASBlasterPickupType::Speed:
		ASC->ApplySimpleGameplayEffectToSelf(UGE_BlasterSpeedBuff::StaticClass(), this);
		break;
	case EGASBlasterPickupType::Jump:
		ASC->ApplySimpleGameplayEffectToSelf(UGE_BlasterJumpBuff::StaticClass(), this);
		break;
	case EGASBlasterPickupType::Ammo:
		Character->AddCarriedAmmo(FMath::RoundToInt(EffectAmount));
		break;
	default:
		return false;
	}

	bConsumed = true;
	Character->PushHUDUpdate();
	Destroy();
	return true;
}

void AGASBlasterPickup::OnSphereOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (AGASBlasterCharacter* Character = Cast<AGASBlasterCharacter>(OtherActor))
	{
		TryApplyToCharacter(Character);
	}
}

void AGASBlasterPickup::OnRep_PickupType()
{
	UpdateVisualForType();
}

void AGASBlasterPickup::UpdateVisualForType()
{
	if (!PickupMesh)
	{
		return;
	}

	const TCHAR* MeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
	FLinearColor Color(0.18f, 0.90f, 0.35f, 1.0f);

	switch (PickupType)
	{
	case EGASBlasterPickupType::Health:
		MeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
		Color = FLinearColor(0.15f, 0.92f, 0.38f, 1.0f); // Green
		break;
	case EGASBlasterPickupType::Shield:
		MeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
		Color = FLinearColor(0.15f, 0.72f, 1.0f, 1.0f); // Cyan-Blue
		break;
	case EGASBlasterPickupType::Speed:
		MeshPath = TEXT("/Engine/BasicShapes/Cone.Cone");
		Color = FLinearColor(1.0f, 0.85f, 0.12f, 1.0f); // Gold-Yellow
		break;
	case EGASBlasterPickupType::Jump:
		MeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
		Color = FLinearColor(0.75f, 0.28f, 1.0f, 1.0f); // Purple
		break;
	case EGASBlasterPickupType::Ammo:
		MeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
		Color = FLinearColor(1.0f, 0.52f, 0.12f, 1.0f); // Orange
		break;
	}

	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath))
	{
		PickupMesh->SetStaticMesh(Mesh);
	}
	if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* DynMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		DynMat->SetVectorParameterValue(TEXT("Color"), Color);
		PickupMesh->SetMaterial(0, DynMat);
	}
}
