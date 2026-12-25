// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterProjectile.h"
#include "GASBlaster/GASBlasterAbilitySystemComponent.h"
#include "GASBlaster/GASBlasterGameMode.h"
#include "GASBlaster/GASBlasterGameplayEffects.h"
#include "GASBlaster/GASBlasterGameplayTags.h"
#include "GASBlaster/GASBlasterTypes.h"
#include "AbilitySystemInterface.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AGASBlasterProjectile::AGASBlasterProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	SetRootComponent(CollisionSphere);
	CollisionSphere->InitSphereRadius(14.0f);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CollisionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Block);
	CollisionSphere->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	ProjectileMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ProjectileMesh"));
	ProjectileMesh->SetupAttachment(CollisionSphere);
	ProjectileMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ProjectileMesh->SetRelativeScale3D(FVector(0.28f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereFinder.Succeeded())
	{
		ProjectileMesh->SetStaticMesh(SphereFinder.Object);
	}

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->InitialSpeed = 2400.0f;
	ProjectileMovement->MaxSpeed = 2400.0f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->ProjectileGravityScale = 0.0f;
	ProjectileMovement->bShouldBounce = false;

	InitialLifeSpan = 6.0f;
}

void AGASBlasterProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGASBlasterProjectile, VisualColor);
	DOREPLIFETIME(AGASBlasterProjectile, bIsGrenade);
	DOREPLIFETIME(AGASBlasterProjectile, ProjectileSpeed);
}

void AGASBlasterProjectile::ConfigureProjectile(
	float InBaseDamage,
	float InSplashRadius,
	float InSpeed,
	bool bInIsGrenade,
	const FLinearColor& InColor)
{
	BaseDamage = InBaseDamage;
	SplashRadius = InSplashRadius;
	ProjectileSpeed = InSpeed;
	bIsGrenade = bInIsGrenade;
	VisualColor = InColor;

	CacheInstigatorReferences();
	ApplyProjectileMovementConfig();
	ApplyProjectileVisualColor();

	// ConfigureProjectile is called after SpawnActor() (after BeginPlay), so arm the fuse here too
	ArmGrenadeFuseIfNeeded();
}

void AGASBlasterProjectile::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* OwnerActor = GetOwner())
	{
		CollisionSphere->IgnoreActorWhenMoving(OwnerActor, true);
	}
	if (APawn* InstigatorPawn = GetInstigator())
	{
		CollisionSphere->IgnoreActorWhenMoving(InstigatorPawn, true);
	}

	CacheInstigatorReferences();
	ApplyProjectileMovementConfig();
	ApplyProjectileVisualColor();

	if (HasAuthority())
	{
		CollisionSphere->OnComponentHit.AddDynamic(this, &AGASBlasterProjectile::OnProjectileHit);
		ArmGrenadeFuseIfNeeded();
	}
}

void AGASBlasterProjectile::CacheInstigatorReferences()
{
	if (APawn* InstigatorPawn = GetInstigator())
	{
		if (!CachedInstigatorController.IsValid())
		{
			CachedInstigatorController = InstigatorPawn->GetController();
		}
		if (!CachedInstigatorASC.IsValid())
		{
			if (IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(InstigatorPawn))
			{
				CachedInstigatorASC = Cast<UGASBlasterAbilitySystemComponent>(ASI->GetAbilitySystemComponent());
			}
		}
	}
}

void AGASBlasterProjectile::ApplyProjectileMovementConfig()
{
	if (!ProjectileMovement)
	{
		return;
	}
	ProjectileMovement->InitialSpeed = ProjectileSpeed;
	ProjectileMovement->MaxSpeed = ProjectileSpeed;
	ProjectileMovement->ProjectileGravityScale = bIsGrenade ? 1.0f : 0.0f;
	ProjectileMovement->bShouldBounce = bIsGrenade;
	ProjectileMovement->Bounciness = bIsGrenade ? 0.45f : 0.0f;
	ProjectileMovement->Friction = bIsGrenade ? 0.35f : 0.0f;
	if (ProjectileMovement->Velocity.IsNearlyZero() || HasAuthority())
	{
		ProjectileMovement->Velocity = GetActorForwardVector() * ProjectileSpeed;
	}
}

void AGASBlasterProjectile::ArmGrenadeFuseIfNeeded()
{
	if (!HasAuthority() || !bIsGrenade || bFuseArmed || bHasExploded || !GetWorld())
	{
		return;
	}
	bFuseArmed = true;
	GetWorldTimerManager().SetTimer(
		FuseTimerHandle,
		this,
		&AGASBlasterProjectile::Explode,
		GrenadeFuseTime,
		false);
}

void AGASBlasterProjectile::OnRep_VisualColor()
{
	ApplyProjectileVisualColor();
}

void AGASBlasterProjectile::OnRep_IsGrenade()
{
	ApplyProjectileMovementConfig();
}

void AGASBlasterProjectile::OnRep_ProjectileSpeed()
{
	ApplyProjectileMovementConfig();
}

void AGASBlasterProjectile::ApplyProjectileVisualColor()
{
	if (!ProjectileMesh)
	{
		return;
	}
	UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BaseMat)
	{
		UMaterialInstanceDynamic* DynMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		DynMat->SetVectorParameterValue(TEXT("Color"), VisualColor);
		ProjectileMesh->SetMaterial(0, DynMat);
	}
}

void AGASBlasterProjectile::OnProjectileHit(
	UPrimitiveComponent* HitComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	if (!HasAuthority() || bHasExploded)
	{
		return;
	}
	if (OtherActor == GetInstigator() || OtherActor == GetOwner())
	{
		return;
	}
	if (!bIsGrenade)
	{
		Explode();
	}
}

void AGASBlasterProjectile::TriggerExplosionNow()
{
	if (HasAuthority() && !bHasExploded)
	{
		Explode();
	}
}

void AGASBlasterProjectile::Explode()
{
	if (!HasAuthority() || bHasExploded)
	{
		return;
	}
	bHasExploded = true;
	GetWorldTimerManager().ClearTimer(FuseTimerHandle);

	const FVector Origin = GetActorLocation();
	UWorld* World = GetWorld();

	// Prefer cached ASC on PlayerState so post-mortem explosions after thrower dies still deal damage and credit the thrower
	UGASBlasterAbilitySystemComponent* InstigatorASC = CachedInstigatorASC.Get();
	if (!InstigatorASC)
	{
		if (APawn* InstigatorPawn = GetInstigator())
		{
			if (IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(InstigatorPawn))
			{
				InstigatorASC = Cast<UGASBlasterAbilitySystemComponent>(ASI->GetAbilitySystemComponent());
			}
		}
	}

	AController* InstigatorController = CachedInstigatorController.Get();
	if (!InstigatorController)
	{
		if (APawn* InstigatorPawn = GetInstigator())
		{
			InstigatorController = InstigatorPawn->GetController();
		}
	}

	AGASBlasterGameMode* GM = World ? World->GetAuthGameMode<AGASBlasterGameMode>() : nullptr;

	if (World && InstigatorASC)
	{
		TArray<FOverlapResult> Overlaps;
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(this);
		FCollisionShape SphereShape = FCollisionShape::MakeSphere(SplashRadius);
		World->OverlapMultiByChannel(Overlaps, Origin, FQuat::Identity, ECC_Pawn, SphereShape, QueryParams);

		// Also catch WorldDynamic actors (like Target Dummies)
		TArray<FOverlapResult> DynamicOverlaps;
		World->OverlapMultiByChannel(DynamicOverlaps, Origin, FQuat::Identity, ECC_Visibility, SphereShape, QueryParams);
		Overlaps.Append(DynamicOverlaps);

		TSet<AActor*> DamagedActors;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* TargetActor = Overlap.GetActor();
			if (!TargetActor || DamagedActors.Contains(TargetActor))
			{
				continue;
			}
			IAbilitySystemInterface* TargetASI = Cast<IAbilitySystemInterface>(TargetActor);
			UAbilitySystemComponent* TargetASC = TargetASI ? TargetASI->GetAbilitySystemComponent() : nullptr;
			if (!TargetASC)
			{
				continue;
			}

			DamagedActors.Add(TargetActor);
			const float Dist = FVector::Dist(Origin, TargetActor->GetActorLocation());
			const float FalloffAlpha = FMath::Clamp(Dist / FMath::Max(SplashRadius, 1.0f), 0.0f, 1.0f);
			float FinalDamage = FMath::Lerp(BaseDamage, BaseDamage * 0.35f, FalloffAlpha);

			if (GM)
			{
				AController* VictimController = Cast<APawn>(TargetActor) ? Cast<APawn>(TargetActor)->GetController() : nullptr;
				FinalDamage = GM->CalculateDamage(InstigatorController, VictimController, FinalDamage, false);
			}

			InstigatorASC->ApplySetByCallerGameplayEffectToTarget(
				TargetASC,
				UGE_BlasterDamage::StaticClass(),
				GASBlasterTags::Data_Damage.GetTag(),
				FinalDamage,
				this);
		}
	}

	MulticastSpawnExplosionVisual(Origin, SplashRadius, VisualColor);
	Destroy();
}

void AGASBlasterProjectile::MulticastSpawnExplosionVisual_Implementation(const FVector& Location, float Radius, FLinearColor Color)
{
	if (UWorld* World = GetWorld())
	{
		DrawDebugSphere(World, Location, Radius * 0.65f, 16, Color.ToFColor(true), false, 0.35f, 0, 2.5f);
	}
}
