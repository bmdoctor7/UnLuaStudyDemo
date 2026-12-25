// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterWeapon.h"
#include "GASBlaster/GASBlasterCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UnLuaModule.h"
#include "UObject/ConstructorHelpers.h"

AGASBlasterWeapon::AGASBlasterWeapon()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);

	WeaponRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponRoot"));
	SetRootComponent(WeaponRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	ReceiverMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ReceiverMesh"));
	ReceiverMesh->SetupAttachment(WeaponRoot);
	if (CubeFinder.Succeeded())
	{
		ReceiverMesh->SetStaticMesh(CubeFinder.Object);
	}
	ReceiverMesh->SetRelativeLocation(FVector(10.0f, 0.0f, 0.0f));
	ReceiverMesh->SetRelativeScale3D(FVector(0.50f, 0.11f, 0.14f));
	ReceiverMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BarrelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarrelMesh"));
	BarrelMesh->SetupAttachment(WeaponRoot);
	if (CylinderFinder.Succeeded())
	{
		BarrelMesh->SetStaticMesh(CylinderFinder.Object);
	}
	BarrelMesh->SetRelativeLocation(FVector(46.0f, 0.0f, 2.0f));
	BarrelMesh->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	BarrelMesh->SetRelativeScale3D(FVector(0.06f, 0.06f, 0.34f));
	BarrelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	MagazineMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MagazineMesh"));
	MagazineMesh->SetupAttachment(WeaponRoot);
	if (CubeFinder.Succeeded())
	{
		MagazineMesh->SetStaticMesh(CubeFinder.Object);
	}
	MagazineMesh->SetRelativeLocation(FVector(16.0f, 0.0f, -12.0f));
	MagazineMesh->SetRelativeScale3D(FVector(0.11f, 0.07f, 0.18f));
	MagazineMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	AccentMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AccentMesh"));
	AccentMesh->SetupAttachment(WeaponRoot);
	if (CubeFinder.Succeeded())
	{
		AccentMesh->SetStaticMesh(CubeFinder.Object);
	}
	AccentMesh->SetRelativeLocation(FVector(12.0f, 0.0f, 8.0f));
	AccentMesh->SetRelativeScale3D(FVector(0.32f, 0.12f, 0.04f));
	AccentMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	MuzzlePoint = CreateDefaultSubobject<USceneComponent>(TEXT("MuzzlePoint"));
	MuzzlePoint->SetupAttachment(WeaponRoot);
	MuzzlePoint->SetRelativeLocation(FVector(68.0f, 0.0f, 2.0f));

	AreaSphere = CreateDefaultSubobject<USphereComponent>(TEXT("AreaSphere"));
	AreaSphere->SetupAttachment(WeaponRoot);
	AreaSphere->InitSphereRadius(95.0f);
	AreaSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	AreaSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AGASBlasterWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGASBlasterWeapon, WeaponType);
	DOREPLIFETIME(AGASBlasterWeapon, WeaponState);
	DOREPLIFETIME(AGASBlasterWeapon, WeaponSpec);
	DOREPLIFETIME(AGASBlasterWeapon, Ammo);
}

void AGASBlasterWeapon::BeginPlay()
{
	Super::BeginPlay();

	if (IUnLuaModule::Get().IsActive())
	{
		if (UnLua::FLuaEnv* Env = IUnLuaModule::Get().GetEnv(this))
		{
			Env->TryBind(this);
		}
	}

	if (HasAuthority())
	{
		AreaSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		AreaSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		AreaSphere->OnComponentBeginOverlap.AddDynamic(this, &AGASBlasterWeapon::OnSphereOverlap);
		AreaSphere->OnComponentEndOverlap.AddDynamic(this, &AGASBlasterWeapon::OnSphereEndOverlap);

		if (!bSpecInitialized)
		{
			InitializeWeaponType(WeaponType, bDestroyOnElim);
		}
	}

	ApplyWeaponGeometryAndColor();
	ApplyWeaponStateVisuals();
}

void AGASBlasterWeapon::InitializeWeaponType(EGASBlasterWeaponType NewType, bool bIsDefaultStarterWeapon)
{
	WeaponType = NewType;
	bDestroyOnElim = bIsDefaultStarterWeapon;

	if (IUnLuaModule::Get().IsActive())
	{
		if (UnLua::FLuaEnv* Env = IUnLuaModule::Get().GetEnv(this))
		{
			Env->TryBind(this);
		}
	}

	WeaponSpec = ResolveWeaponSpec(WeaponType);
	Ammo = WeaponSpec.MagCapacity;
	bSpecInitialized = true;

	ApplyWeaponGeometryAndColor();
	NotifyOwnerAmmoChanged();
}

FGASBlasterWeaponSpec AGASBlasterWeapon::ResolveWeaponSpec(EGASBlasterWeaponType InType)
{
	if (IUnLuaModule::Get().IsActive())
	{
		const FGASBlasterWeaponSpec LuaSpec = GetLuaWeaponSpec(InType);
		if (LuaSpec.bFromLua)
		{
			return LuaSpec;
		}
	}

	FGASBlasterWeaponSpec Spec;
	switch (InType)
	{
	case EGASBlasterWeaponType::PlasmaLauncher:
		Spec.DisplayName = TEXT("Plasma Launcher");
		Spec.FireType = EGASBlasterFireType::Projectile;
		Spec.Damage = 65.0f;
		Spec.HeadshotMultiplier = 1.0f;
		Spec.FireDelay = 0.85f;
		Spec.MagCapacity = 4;
		Spec.DefaultCarriedAmmo = 12;
		Spec.bAutomatic = false;
		Spec.bUseScatter = false;
		Spec.PelletCount = 1;
		Spec.ZoomedFOV = 60.0f;
		Spec.ProjectileSpeed = 2200.0f;
		Spec.SplashRadius = 340.0f;
		Spec.AccentColor = FLinearColor(1.0f, 0.45f, 0.10f, 1.0f);
		break;

	case EGASBlasterWeaponType::Shotgun:
		Spec.DisplayName = TEXT("Scatter Shotgun");
		Spec.FireType = EGASBlasterFireType::Shotgun;
		Spec.Damage = 14.0f;
		Spec.HeadshotMultiplier = 1.75f;
		Spec.FireDelay = 0.65f;
		Spec.MagCapacity = 6;
		Spec.DefaultCarriedAmmo = 24;
		Spec.bAutomatic = false;
		Spec.bUseScatter = true;
		Spec.ScatterSphereRadius = 95.0f;
		Spec.PelletCount = 6;
		Spec.ZoomedFOV = 65.0f;
		Spec.AccentColor = FLinearColor(0.95f, 0.22f, 0.30f, 1.0f);
		break;

	case EGASBlasterWeaponType::AssaultRifle:
	default:
		Spec.DisplayName = TEXT("Assault Rifle");
		Spec.FireType = EGASBlasterFireType::HitScan;
		Spec.Damage = 20.0f;
		Spec.HeadshotMultiplier = 2.0f;
		Spec.FireDelay = 0.14f;
		Spec.MagCapacity = 30;
		Spec.DefaultCarriedAmmo = 90;
		Spec.bAutomatic = true;
		Spec.bUseScatter = false;
		Spec.ScatterSphereRadius = 45.0f;
		Spec.PelletCount = 1;
		Spec.ZoomedFOV = 52.0f;
		Spec.AccentColor = FLinearColor(0.15f, 0.82f, 0.96f, 1.0f);
		break;
	}
	return Spec;
}

void AGASBlasterWeapon::SetWeaponState(EGASBlasterWeaponState NewState)
{
	WeaponState = NewState;
	ApplyWeaponStateVisuals();
}

void AGASBlasterWeapon::Dropped()
{
	DetachFromActor(FDetachmentTransformRules(EDetachmentRule::KeepWorld, true));
	SetOwner(nullptr);

	// Place dropped weapon neatly above floor so mid-air eliminations do not leave floating unreachable guns
	if (UWorld* World = GetWorld())
	{
		const FVector Start = GetActorLocation();
		const FVector End = Start - FVector(0.0f, 0.0f, 600.0f);
		FHitResult GroundHit;
		FCollisionQueryParams Params;
		Params.AddIgnoredActor(this);
		if (World->LineTraceSingleByChannel(GroundHit, Start, End, ECC_WorldStatic, Params))
		{
			SetActorLocation(GroundHit.ImpactPoint + FVector(0.0f, 0.0f, 38.0f));
			SetActorRotation(FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
		}
	}

	SetWeaponState(EGASBlasterWeaponState::Dropped);
}

bool AGASBlasterWeapon::CanFireNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}
	return World->GetTimeSeconds() >= NextAllowedFireTime;
}

void AGASBlasterWeapon::MarkFired()
{
	if (const UWorld* World = GetWorld())
	{
		const float Delay = FMath::Max(0.05f, WeaponSpec.FireDelay);
		// Slight 10ms tolerance for network jitter while still strictly enforcing fire rate
		NextAllowedFireTime = World->GetTimeSeconds() + FMath::Max(0.04f, Delay - 0.01f);
	}
}

bool AGASBlasterWeapon::SpendRound()
{
	if (Ammo <= 0)
	{
		return false;
	}
	Ammo = FMath::Clamp(Ammo - 1, 0, WeaponSpec.MagCapacity);
	OnLuaWeaponFired(Ammo);
	NotifyOwnerAmmoChanged();
	return true;
}

void AGASBlasterWeapon::AddAmmo(int32 AmmoToAdd)
{
	Ammo = FMath::Clamp(Ammo + AmmoToAdd, 0, WeaponSpec.MagCapacity);
	NotifyOwnerAmmoChanged();
}

FVector AGASBlasterWeapon::GetMuzzleLocation() const
{
	return MuzzlePoint ? MuzzlePoint->GetComponentLocation() : GetActorLocation();
}

FVector AGASBlasterWeapon::TraceEndWithScatter(const FVector& TraceStart, const FVector& HitTarget) const
{
	const FVector ToTargetNormalized = (HitTarget - TraceStart).GetSafeNormal();
	const FVector SphereCenter = TraceStart + ToTargetNormalized * 800.0f;
	const FVector RandVec = UKismetMathLibrary::RandomUnitVector() * FMath::FRandRange(0.0f, WeaponSpec.ScatterSphereRadius);
	const FVector EndLoc = SphereCenter + RandVec;
	const FVector ToEndLoc = EndLoc - TraceStart;
	return TraceStart + ToEndLoc * (80000.0f / FMath::Max(ToEndLoc.Size(), 1.0f));
}

void AGASBlasterWeapon::OnSphereOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (WeaponState != EGASBlasterWeaponState::Initial && WeaponState != EGASBlasterWeaponState::Dropped)
	{
		return;
	}
	if (AGASBlasterCharacter* Character = Cast<AGASBlasterCharacter>(OtherActor))
	{
		Character->SetOverlappingWeapon(this);
	}
}

void AGASBlasterWeapon::OnSphereEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (AGASBlasterCharacter* Character = Cast<AGASBlasterCharacter>(OtherActor))
	{
		if (Character->GetOverlappingWeapon() == this)
		{
			Character->SetOverlappingWeapon(nullptr);
		}
	}
}

void AGASBlasterWeapon::OnRep_WeaponState()
{
	ApplyWeaponStateVisuals();
}

void AGASBlasterWeapon::OnRep_WeaponType()
{
	ApplyWeaponGeometryAndColor();
}

void AGASBlasterWeapon::OnRep_WeaponSpec()
{
	ApplyWeaponGeometryAndColor();
	NotifyOwnerAmmoChanged();
}

void AGASBlasterWeapon::OnRep_Ammo()
{
	NotifyOwnerAmmoChanged();
}

void AGASBlasterWeapon::OnRep_Owner()
{
	Super::OnRep_Owner();
	NotifyOwnerAmmoChanged();
}

void AGASBlasterWeapon::ApplyWeaponStateVisuals()
{
	if (!AreaSphere)
	{
		return;
	}

	switch (WeaponState)
	{
	case EGASBlasterWeaponState::Equipped:
	case EGASBlasterWeaponState::EquippedSecondary:
		AreaSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		break;
	case EGASBlasterWeaponState::Initial:
	case EGASBlasterWeaponState::Dropped:
	default:
		if (HasAuthority())
		{
			AreaSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		}
		break;
	}
}

void AGASBlasterWeapon::ApplyWeaponGeometryAndColor()
{
	// Adjust geometric silhouette per weapon type
	if (BarrelMesh && ReceiverMesh)
	{
		if (WeaponType == EGASBlasterWeaponType::PlasmaLauncher)
		{
			ReceiverMesh->SetRelativeScale3D(FVector(0.62f, 0.18f, 0.20f));
			BarrelMesh->SetRelativeLocation(FVector(52.0f, 0.0f, 2.0f));
			BarrelMesh->SetRelativeScale3D(FVector(0.14f, 0.14f, 0.36f));
		}
		else if (WeaponType == EGASBlasterWeaponType::Shotgun)
		{
			ReceiverMesh->SetRelativeScale3D(FVector(0.54f, 0.13f, 0.15f));
			BarrelMesh->SetRelativeLocation(FVector(42.0f, 0.0f, 2.0f));
			BarrelMesh->SetRelativeScale3D(FVector(0.09f, 0.09f, 0.28f));
		}
		else
		{
			ReceiverMesh->SetRelativeScale3D(FVector(0.50f, 0.11f, 0.14f));
			BarrelMesh->SetRelativeLocation(FVector(46.0f, 0.0f, 2.0f));
			BarrelMesh->SetRelativeScale3D(FVector(0.06f, 0.06f, 0.34f));
		}
	}

	UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!BaseMat)
	{
		return;
	}

	auto SetMeshColor = [&](UStaticMeshComponent* MeshComp, const FLinearColor& Color)
	{
		if (!MeshComp)
		{
			return;
		}
		UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(BaseMat, this);
		Mat->SetVectorParameterValue(TEXT("Color"), Color);
		MeshComp->SetMaterial(0, Mat);
	};

	SetMeshColor(ReceiverMesh, FLinearColor(0.14f, 0.16f, 0.19f, 1.0f));
	SetMeshColor(BarrelMesh, FLinearColor(0.26f, 0.28f, 0.32f, 1.0f));
	SetMeshColor(MagazineMesh, FLinearColor(0.10f, 0.11f, 0.13f, 1.0f));
	SetMeshColor(AccentMesh, WeaponSpec.AccentColor);
}

void AGASBlasterWeapon::NotifyOwnerAmmoChanged()
{
	if (AGASBlasterCharacter* OwnerChar = Cast<AGASBlasterCharacter>(GetOwner()))
	{
		OwnerChar->PushHUDUpdate();
	}
}
