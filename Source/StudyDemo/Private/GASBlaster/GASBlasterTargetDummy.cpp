// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterTargetDummy.h"
#include "GASBlaster/GASBlasterAbilitySystemComponent.h"
#include "GASBlaster/GASBlasterAttributeSet.h"
#include "GASBlaster/GASBlasterGameplayEffects.h"
#include "GASBlaster/GASBlasterGameplayTags.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AGASBlasterTargetDummy::AGASBlasterTargetDummy()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	BaseMesh->SetupAttachment(Root);
	if (CylFinder.Succeeded())
	{
		BaseMesh->SetStaticMesh(CylFinder.Object);
	}
	BaseMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 6.0f));
	BaseMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 0.12f));
	BaseMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BaseMesh->SetCollisionResponseToAllChannels(ECR_Block);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(Root);
	if (CubeFinder.Succeeded())
	{
		BodyMesh->SetStaticMesh(CubeFinder.Object);
	}
	BodyMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 70.0f));
	BodyMesh->SetRelativeScale3D(FVector(0.55f, 0.65f, 1.15f));
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BodyMesh->SetCollisionResponseToAllChannels(ECR_Block);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(Root);
	if (SphereFinder.Succeeded())
	{
		HeadMesh->SetStaticMesh(SphereFinder.Object);
	}
	HeadMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 152.0f));
	HeadMesh->SetRelativeScale3D(FVector(0.45f));
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	HeadMesh->SetCollisionResponseToAllChannels(ECR_Block);
	HeadMesh->ComponentTags.Add(TEXT("Head"));

	AbilitySystemComponent = CreateDefaultSubobject<UGASBlasterAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UGASBlasterAttributeSet>(TEXT("AttributeSet"));
}

void AGASBlasterTargetDummy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGASBlasterTargetDummy, bEliminated);
}

UAbilitySystemComponent* AGASBlasterTargetDummy::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AGASBlasterTargetDummy::BeginPlay()
{
	Super::BeginPlay();

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
		if (HasAuthority())
		{
			AbilitySystemComponent->ApplySimpleGameplayEffectToSelf(UGE_BlasterInitAttributes::StaticClass(), this);
			AbilitySystemComponent->ApplySetByCallerGameplayEffectToTarget(
				AbilitySystemComponent,
				UGE_BlasterShield::StaticClass(),
				GASBlasterTags::Data_Shield.GetTag(),
				50.0f,
				this);
		}
	}

	if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		BodyMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		HeadMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		if (BodyMesh && BodyMat)
		{
			BodyMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.32f, 0.18f, 1.0f));
			BodyMesh->SetMaterial(0, BodyMat);
		}
		if (HeadMesh && HeadMat)
		{
			HeadMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.98f, 0.80f, 0.25f, 1.0f));
			HeadMesh->SetMaterial(0, HeadMat);
		}
	}

	UpdateElimVisuals();
}

void AGASBlasterTargetDummy::OnGASDamageTaken(AController* InstigatorController, AActor* DamageCauser, float DamageApplied, bool bHeadshot)
{
	UE_LOG(LogGASBlaster, Log, TEXT("[TargetDummy] %s took %.1f dmg (Headshot=%d) HP=%.1f Shield=%.1f"),
		*GetName(), DamageApplied, bHeadshot ? 1 : 0,
		AttributeSet ? AttributeSet->GetHealth() : 0.0f,
		AttributeSet ? AttributeSet->GetShield() : 0.0f);
	MulticastHitFlash(bHeadshot);
}

void AGASBlasterTargetDummy::OnGASEliminated(AController* InstigatorController, AActor* DamageCauser, bool bHeadshot)
{
	if (!HasAuthority() || bEliminated)
	{
		return;
	}
	bEliminated = true;
	UpdateElimVisuals();

	if (GetWorld())
	{
		GetWorldTimerManager().SetTimer(
			RespawnTimerHandle,
			this,
			&AGASBlasterTargetDummy::RespawnDummy,
			RespawnDelay,
			false);
	}
}

void AGASBlasterTargetDummy::RespawnDummy()
{
	if (!HasAuthority())
	{
		return;
	}
	bEliminated = false;
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->ApplySimpleGameplayEffectToSelf(UGE_BlasterInitAttributes::StaticClass(), this);
		AbilitySystemComponent->ApplySetByCallerGameplayEffectToTarget(
			AbilitySystemComponent,
			UGE_BlasterShield::StaticClass(),
			GASBlasterTags::Data_Shield.GetTag(),
			50.0f,
			this);
	}
	UpdateElimVisuals();
}

void AGASBlasterTargetDummy::OnRep_Eliminated()
{
	UpdateElimVisuals();
}

void AGASBlasterTargetDummy::MulticastHitFlash_Implementation(bool bHeadshot)
{
	if (BodyMat)
	{
		BodyMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 1.0f, 1.0f, 1.0f));
	}
	if (HeadMat && bHeadshot)
	{
		HeadMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.12f, 0.12f, 1.0f));
	}
	if (GetWorld())
	{
		GetWorldTimerManager().SetTimer(
			HitFlashTimerHandle,
			this,
			&AGASBlasterTargetDummy::ResetHitFlash,
			0.12f,
			false);
	}
}

void AGASBlasterTargetDummy::ResetHitFlash()
{
	if (BodyMat)
	{
		BodyMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.32f, 0.18f, 1.0f));
	}
	if (HeadMat)
	{
		HeadMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.98f, 0.80f, 0.25f, 1.0f));
	}
}

void AGASBlasterTargetDummy::UpdateElimVisuals()
{
	const bool bVisible = !bEliminated;
	const ECollisionEnabled::Type ColType = bVisible ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision;
	if (BodyMesh)
	{
		BodyMesh->SetVisibility(bVisible);
		BodyMesh->SetCollisionEnabled(ColType);
	}
	if (HeadMesh)
	{
		HeadMesh->SetVisibility(bVisible);
		HeadMesh->SetCollisionEnabled(ColType);
	}
}
