// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterCharacter.h"
#include "GASBlaster/GASBlasterAbilitySystemComponent.h"
#include "GASBlaster/GASBlasterAttributeSet.h"
#include "GASBlaster/GASBlasterGameMode.h"
#include "GASBlaster/GASBlasterGameState.h"
#include "GASBlaster/GASBlasterGameplayAbilities.h"
#include "GASBlaster/GASBlasterGameplayEffects.h"
#include "GASBlaster/GASBlasterGameplayTags.h"
#include "GASBlaster/GASBlasterPlayerController.h"
#include "GASBlaster/GASBlasterPlayerState.h"
#include "GASBlaster/GASBlasterProjectile.h"
#include "GASBlaster/GASBlasterTargetDummy.h"
#include "GASBlaster/GASBlasterWeapon.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UnLuaModule.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	UInputMappingContext* BuildRuntimeFallbackIMC(
		UObject* Outer,
		TObjectPtr<UInputAction>& OutMove,
		TObjectPtr<UInputAction>& OutLook,
		TObjectPtr<UInputAction>& OutJump,
		TObjectPtr<UInputAction>& OutCrouch,
		TObjectPtr<UInputAction>& OutFire,
		TObjectPtr<UInputAction>& OutAim,
		TObjectPtr<UInputAction>& OutReload,
		TObjectPtr<UInputAction>& OutEquip,
		TObjectPtr<UInputAction>& OutGrenade,
		TObjectPtr<UInputAction>& OutViewToggle,
		TObjectPtr<UInputAction>& OutPauseMenu)
	{
		auto MakeAction = [&](const TCHAR* Name, EInputActionValueType Type) -> UInputAction*
		{
			UInputAction* Action = NewObject<UInputAction>(Outer, Name);
			Action->ValueType = Type;
			return Action;
		};

		OutMove = MakeAction(TEXT("RT_IA_Move"), EInputActionValueType::Axis2D);
		OutLook = MakeAction(TEXT("RT_IA_Look"), EInputActionValueType::Axis2D);
		OutJump = MakeAction(TEXT("RT_IA_Jump"), EInputActionValueType::Boolean);
		OutCrouch = MakeAction(TEXT("RT_IA_Crouch"), EInputActionValueType::Boolean);
		OutFire = MakeAction(TEXT("RT_IA_Fire"), EInputActionValueType::Boolean);
		OutAim = MakeAction(TEXT("RT_IA_Aim"), EInputActionValueType::Boolean);
		OutReload = MakeAction(TEXT("RT_IA_Reload"), EInputActionValueType::Boolean);
		OutEquip = MakeAction(TEXT("RT_IA_Equip"), EInputActionValueType::Boolean);
		OutGrenade = MakeAction(TEXT("RT_IA_Grenade"), EInputActionValueType::Boolean);
		OutViewToggle = MakeAction(TEXT("RT_IA_ViewToggle"), EInputActionValueType::Boolean);
		OutPauseMenu = MakeAction(TEXT("RT_IA_PauseMenu"), EInputActionValueType::Boolean);

		UInputMappingContext* IMC = NewObject<UInputMappingContext>(Outer, TEXT("RT_IMC_GASBlaster"));

		// WASD -> Move (X=Right/Left, Y=Forward/Backward)
		{
			FEnhancedActionKeyMapping& WMap = IMC->MapKey(OutMove, EKeys::W);
			WMap.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(IMC));

			FEnhancedActionKeyMapping& SMap = IMC->MapKey(OutMove, EKeys::S);
			SMap.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(IMC));
			SMap.Modifiers.Add(NewObject<UInputModifierNegate>(IMC));

			IMC->MapKey(OutMove, EKeys::D);

			FEnhancedActionKeyMapping& AMap = IMC->MapKey(OutMove, EKeys::A);
			AMap.Modifiers.Add(NewObject<UInputModifierNegate>(IMC));
		}

		// Mouse 2D -> Look
		{
			FEnhancedActionKeyMapping& MouseMap = IMC->MapKey(OutLook, EKeys::Mouse2D);
			UInputModifierNegate* InvertY = NewObject<UInputModifierNegate>(IMC);
			InvertY->bX = false;
			InvertY->bY = true;
			InvertY->bZ = false;
			MouseMap.Modifiers.Add(InvertY);
		}

		IMC->MapKey(OutJump, EKeys::SpaceBar);
		IMC->MapKey(OutCrouch, EKeys::C);
		IMC->MapKey(OutCrouch, EKeys::LeftControl);
		IMC->MapKey(OutFire, EKeys::LeftMouseButton);
		IMC->MapKey(OutAim, EKeys::RightMouseButton);
		IMC->MapKey(OutReload, EKeys::R);
		IMC->MapKey(OutEquip, EKeys::E);
		IMC->MapKey(OutGrenade, EKeys::G);
		IMC->MapKey(OutViewToggle, EKeys::V);
		IMC->MapKey(OutPauseMenu, EKeys::P);
		IMC->MapKey(OutPauseMenu, EKeys::Escape);

		return IMC;
	}
}

AGASBlasterCharacter::AGASBlasterCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(66.0f);
	SetMinNetUpdateFrequency(33.0f);

	// Orient character yaw with controller so shooting aligns naturally with crosshair
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	GetCapsuleComponent()->InitCapsuleSize(38.0f, 88.0f);
	// Let HitScan visibility traces hit TorsoMesh/HeadMesh directly for accurate headshots
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->bOrientRotationToMovement = false;
		MoveComp->MaxWalkSpeed = 600.0f;
		MoveComp->JumpZVelocity = 600.0f;
		MoveComp->AirControl = 0.35f;
		MoveComp->NavAgentProps.bCanCrouch = true;
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));

	TorsoMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorsoMesh"));
	TorsoMesh->SetupAttachment(GetCapsuleComponent());
	if (CubeFinder.Succeeded())
	{
		TorsoMesh->SetStaticMesh(CubeFinder.Object);
	}
	TorsoMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -14.0f));
	TorsoMesh->SetRelativeScale3D(FVector(0.46f, 0.54f, 1.10f));
	TorsoMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TorsoMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	TorsoMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(GetCapsuleComponent());
	if (SphereFinder.Succeeded())
	{
		HeadMesh->SetStaticMesh(SphereFinder.Object);
	}
	HeadMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 64.0f));
	HeadMesh->SetRelativeScale3D(FVector(0.42f));
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HeadMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	HeadMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HeadMesh->ComponentTags.Add(TEXT("Head"));

	VisorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisorMesh"));
	VisorMesh->SetupAttachment(HeadMesh);
	if (CubeFinder.Succeeded())
	{
		VisorMesh->SetStaticMesh(CubeFinder.Object);
	}
	VisorMesh->SetRelativeLocation(FVector(36.0f, 0.0f, 6.0f));
	VisorMesh->SetRelativeScale3D(FVector(0.32f, 0.68f, 0.28f));
	VisorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BackpackMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BackpackMesh"));
	BackpackMesh->SetupAttachment(TorsoMesh);
	if (CubeFinder.Succeeded())
	{
		BackpackMesh->SetStaticMesh(CubeFinder.Object);
	}
	BackpackMesh->SetRelativeLocation(FVector(-58.0f, 0.0f, 10.0f));
	BackpackMesh->SetRelativeScale3D(FVector(0.32f, 0.60f, 0.55f));
	BackpackMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CrownMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrownMesh"));
	CrownMesh->SetupAttachment(HeadMesh);
	if (ConeFinder.Succeeded())
	{
		CrownMesh->SetStaticMesh(ConeFinder.Object);
	}
	CrownMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 74.0f));
	CrownMesh->SetRelativeScale3D(FVector(0.48f, 0.48f, 0.56f));
	CrownMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CrownMesh->SetVisibility(false);

	WeaponRightHandPoint = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponRightHandPoint"));
	WeaponRightHandPoint->SetupAttachment(GetCapsuleComponent());
	WeaponRightHandPoint->SetRelativeLocation(FVector(34.0f, 24.0f, 16.0f));

	WeaponBackPoint = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponBackPoint"));
	WeaponBackPoint->SetupAttachment(GetCapsuleComponent());
	WeaponBackPoint->SetRelativeLocation(FVector(-32.0f, -12.0f, 14.0f));
	WeaponBackPoint->SetRelativeRotation(FRotator(0.0f, 0.0f, 55.0f));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetCapsuleComponent());
	CameraBoom->TargetArmLength = 340.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 55.0f, 65.0f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bDoCollisionTest = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->SetFieldOfView(DefaultFOV);

	// Initialize default carried ammo reserves on server
	ServerCarriedAmmoMap.Add(EGASBlasterWeaponType::AssaultRifle, 90);
	ServerCarriedAmmoMap.Add(EGASBlasterWeaponType::PlasmaLauncher, 12);
	ServerCarriedAmmoMap.Add(EGASBlasterWeaponType::Shotgun, 24);
}

void AGASBlasterCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AGASBlasterCharacter, EquippedWeapon);
	DOREPLIFETIME(AGASBlasterCharacter, SecondaryWeapon);
	DOREPLIFETIME_CONDITION(AGASBlasterCharacter, OverlappingWeapon, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AGASBlasterCharacter, CarriedAmmo, COND_OwnerOnly);
	DOREPLIFETIME(AGASBlasterCharacter, bEliminated);
	DOREPLIFETIME(AGASBlasterCharacter, bLeaderCrownVisible);
}

void AGASBlasterCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (IUnLuaModule::Get().IsActive())
	{
		if (UnLua::FLuaEnv* Env = IUnLuaModule::Get().GetEnv(this))
		{
			Env->TryBind(this);
		}
	}

	ApplyBodyPalette();
	InitAbilitySystem();

	if (HasAuthority())
	{
		if (!EquippedWeapon)
		{
			SpawnDefaultWeapon();
		}
		SyncLeaderCrownFromGameState();
	}
	else
	{
		ApplyLeaderCrownVisual();
		if (bEliminated)
		{
			ApplyElimVisuals();
		}
	}

	if (IsLocallyControlled())
	{
		SetupInputAssets();
	}

	OnLuaCharacterReady();
}

void AGASBlasterCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	InitAbilitySystem();
	ApplyBodyPalette();

	if (HasAuthority())
	{
		if (!EquippedWeapon)
		{
			SpawnDefaultWeapon();
		}
		SyncLeaderCrownFromGameState();
	}

	if (IsLocallyControlled())
	{
		SetupInputAssets();
	}
}

void AGASBlasterCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	InitAbilitySystem();
	ApplyBodyPalette();
	PushHUDUpdate();
}

UAbilitySystemComponent* AGASBlasterCharacter::GetAbilitySystemComponent() const
{
	if (AGASBlasterPlayerState* PS = GetPlayerState<AGASBlasterPlayerState>())
	{
		return PS->GetAbilitySystemComponent();
	}
	return nullptr;
}

UGASBlasterAttributeSet* AGASBlasterCharacter::GetAttributeSet() const
{
	if (AGASBlasterPlayerState* PS = GetPlayerState<AGASBlasterPlayerState>())
	{
		return PS->GetAttributeSet();
	}
	return nullptr;
}

void AGASBlasterCharacter::InitAbilitySystem()
{
	AGASBlasterPlayerState* PS = GetPlayerState<AGASBlasterPlayerState>();
	if (!PS)
	{
		return;
	}

	UGASBlasterAbilitySystemComponent* ASC = PS->GetGASBlasterASC();
	if (!ASC)
	{
		return;
	}

	ASC->InitAbilityActorInfo(PS, this);
	BindAttributeDelegates();

	if (HasAuthority())
	{
		GrantDefaultAbilitiesAndAttributes();
	}

	if (UGASBlasterAttributeSet* Attrs = PS->GetAttributeSet())
	{
		if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
		{
			MoveComp->MaxWalkSpeed = Attrs->GetMoveSpeed();
			MoveComp->JumpZVelocity = Attrs->GetJumpZVelocity();
		}
	}

	PushHUDUpdate();
}

void AGASBlasterCharacter::GrantDefaultAbilitiesAndAttributes()
{
	UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent());
	if (!ASC || !HasAuthority())
	{
		return;
	}

	// Clear any dead tag left over from previous life
	FGameplayTagContainer DeadTags;
	DeadTags.AddTag(GASBlasterTags::State_Dead.GetTag());
	ASC->RemoveActiveEffectsWithGrantedTags(DeadTags);

	// Grant core combat abilities once on PlayerState ASC
	auto EnsureAbility = [&](TSubclassOf<UGameplayAbility> AbilityClass)
	{
		if (!AbilityClass)
		{
			return;
		}
		if (!ASC->FindAbilitySpecFromClass(AbilityClass))
		{
			ASC->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, this));
		}
	};

	EnsureAbility(UGA_BlasterFire::StaticClass());
	EnsureAbility(UGA_BlasterReload::StaticClass());
	EnsureAbility(UGA_BlasterAim::StaticClass());
	EnsureAbility(UGA_BlasterThrowGrenade::StaticClass());
	bAbilitiesGranted = true;

	// Reset Health/Shield/MoveSpeed/JumpZ on every spawn/respawn
	ASC->ApplySimpleGameplayEffectToSelf(UGE_BlasterInitAttributes::StaticClass(), this);
}

void AGASBlasterCharacter::BindAttributeDelegates()
{
	if (bAttributesBound)
	{
		return;
	}

	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}

	ASC->GetGameplayAttributeValueChangeDelegate(UGASBlasterAttributeSet::GetHealthAttribute())
		.AddUObject(this, &AGASBlasterCharacter::OnHealthChanged);
	ASC->GetGameplayAttributeValueChangeDelegate(UGASBlasterAttributeSet::GetShieldAttribute())
		.AddUObject(this, &AGASBlasterCharacter::OnShieldChanged);
	ASC->GetGameplayAttributeValueChangeDelegate(UGASBlasterAttributeSet::GetMoveSpeedAttribute())
		.AddUObject(this, &AGASBlasterCharacter::OnMoveSpeedChanged);
	ASC->GetGameplayAttributeValueChangeDelegate(UGASBlasterAttributeSet::GetJumpZVelocityAttribute())
		.AddUObject(this, &AGASBlasterCharacter::OnJumpZVelocityChanged);

	bAttributesBound = true;
}

void AGASBlasterCharacter::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	OnLuaAttributeChanged(TEXT("Health"), Data.NewValue, Data.OldValue);
	PushHUDUpdate();
}

void AGASBlasterCharacter::OnShieldChanged(const FOnAttributeChangeData& Data)
{
	OnLuaAttributeChanged(TEXT("Shield"), Data.NewValue, Data.OldValue);
	PushHUDUpdate();
}

void AGASBlasterCharacter::OnMoveSpeedChanged(const FOnAttributeChangeData& Data)
{
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = Data.NewValue;
	}
	OnLuaAttributeChanged(TEXT("MoveSpeed"), Data.NewValue, Data.OldValue);
	PushHUDUpdate();
}

void AGASBlasterCharacter::OnJumpZVelocityChanged(const FOnAttributeChangeData& Data)
{
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->JumpZVelocity = Data.NewValue;
	}
	OnLuaAttributeChanged(TEXT("JumpZVelocity"), Data.NewValue, Data.OldValue);
	PushHUDUpdate();
}

void AGASBlasterCharacter::SetupInputAssets()
{
	if (!MappingContext)
	{
		MappingContext = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/GASBlaster/Input/IMC_GASBlaster.IMC_GASBlaster"));
		IA_Move = LoadObject<UInputAction>(nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_Move.IA_GASBlaster_Move"));
		IA_Look = LoadObject<UInputAction>(nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_Look.IA_GASBlaster_Look"));
		IA_Jump = LoadObject<UInputAction>(nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_Jump.IA_GASBlaster_Jump"));
		IA_Crouch = LoadObject<UInputAction>(nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_Crouch.IA_GASBlaster_Crouch"));
		IA_Fire = LoadObject<UInputAction>(nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_Fire.IA_GASBlaster_Fire"));
		IA_Aim = LoadObject<UInputAction>(nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_Aim.IA_GASBlaster_Aim"));
		IA_Reload = LoadObject<UInputAction>(nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_Reload.IA_GASBlaster_Reload"));
		IA_Equip = LoadObject<UInputAction>(nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_Equip.IA_GASBlaster_Equip"));
		IA_Grenade = LoadObject<UInputAction>(nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_Grenade.IA_GASBlaster_Grenade"));
		IA_ViewToggle = LoadObject<UInputAction>(nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_ViewToggle.IA_GASBlaster_ViewToggle"));
		IA_PauseMenu = LoadObject<UInputAction>(nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_PauseMenu.IA_GASBlaster_PauseMenu"));
	}

	if (!MappingContext || !IA_Move || !IA_Fire)
	{
		MappingContext = BuildRuntimeFallbackIMC(
			this, IA_Move, IA_Look, IA_Jump, IA_Crouch, IA_Fire, IA_Aim, IA_Reload, IA_Equip, IA_Grenade, IA_ViewToggle, IA_PauseMenu);
	}
	else if (!IA_PauseMenu)
	{
		IA_PauseMenu = NewObject<UInputAction>(this, TEXT("RT_IA_PauseMenu"));
		IA_PauseMenu->ValueType = EInputActionValueType::Boolean;
		MappingContext->MapKey(IA_PauseMenu, EKeys::P);
		MappingContext->MapKey(IA_PauseMenu, EKeys::Escape);
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsys = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (MappingContext && !Subsys->HasMappingContext(MappingContext))
				{
					Subsys->AddMappingContext(MappingContext, 1);
				}
			}
		}
	}
}

void AGASBlasterCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	SetupInputAssets();

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (IA_Move)
		{
			EIC->BindAction(IA_Move, ETriggerEvent::Triggered, this, &AGASBlasterCharacter::MoveInput);
		}
		if (IA_Look)
		{
			EIC->BindAction(IA_Look, ETriggerEvent::Triggered, this, &AGASBlasterCharacter::LookInput);
		}
		if (IA_Jump)
		{
			EIC->BindAction(IA_Jump, ETriggerEvent::Started, this, &AGASBlasterCharacter::JumpButtonPressed);
			EIC->BindAction(IA_Jump, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
		}
		if (IA_Crouch)
		{
			EIC->BindAction(IA_Crouch, ETriggerEvent::Started, this, &AGASBlasterCharacter::CrouchButtonPressed);
		}
		if (IA_Fire)
		{
			EIC->BindAction(IA_Fire, ETriggerEvent::Started, this, &AGASBlasterCharacter::FireButtonPressed);
			EIC->BindAction(IA_Fire, ETriggerEvent::Completed, this, &AGASBlasterCharacter::FireButtonReleased);
		}
		if (IA_Aim)
		{
			EIC->BindAction(IA_Aim, ETriggerEvent::Started, this, &AGASBlasterCharacter::AimButtonPressed);
			EIC->BindAction(IA_Aim, ETriggerEvent::Completed, this, &AGASBlasterCharacter::AimButtonReleased);
		}
		if (IA_Reload)
		{
			EIC->BindAction(IA_Reload, ETriggerEvent::Started, this, &AGASBlasterCharacter::ReloadButtonPressed);
		}
		if (IA_Equip)
		{
			EIC->BindAction(IA_Equip, ETriggerEvent::Started, this, &AGASBlasterCharacter::EquipOrSwapButtonPressed);
		}
		if (IA_Grenade)
		{
			EIC->BindAction(IA_Grenade, ETriggerEvent::Started, this, &AGASBlasterCharacter::GrenadeButtonPressed);
		}
		if (IA_ViewToggle)
		{
			EIC->BindAction(IA_ViewToggle, ETriggerEvent::Started, this, &AGASBlasterCharacter::ViewTogglePressed);
		}
		if (IA_PauseMenu)
		{
			EIC->BindAction(IA_PauseMenu, ETriggerEvent::Started, this, &AGASBlasterCharacter::PauseMenuPressed);
		}
	}
}

void AGASBlasterCharacter::MoveInput(const FInputActionValue& Value)
{
	if (bEliminated || IsGameplayDisabled() || !Controller)
	{
		return;
	}
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator YawRot(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
	const FVector ForwardDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector RightDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
	AddMovementInput(ForwardDir, Axis.Y);
	AddMovementInput(RightDir, Axis.X);
}

void AGASBlasterCharacter::LookInput(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AGASBlasterCharacter::JumpButtonPressed()
{
	if (bEliminated || IsGameplayDisabled())
	{
		return;
	}
	Jump();
}

void AGASBlasterCharacter::CrouchButtonPressed()
{
	if (bEliminated || IsGameplayDisabled())
	{
		return;
	}
	if (bIsCrouched)
	{
		UnCrouch();
	}
	else
	{
		Crouch();
	}
}

void AGASBlasterCharacter::FireButtonPressed()
{
	if (bEliminated || IsGameplayDisabled())
	{
		return;
	}
	bFireButtonHeld = true;
	if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		if (EquippedWeapon && EquippedWeapon->IsEmpty() && CarriedAmmo > 0)
		{
			ASC->TryActivateAbilityByTag(GASBlasterTags::Ability_Combat_Reload.GetTag());
			return;
		}
		// Send client crosshair aim target on the same PlayerState ActorChannel strictly before ServerTryActivateAbility
		if (IsLocallyControlled())
		{
			ASC->SetLocalAndReplicatedAimHitTarget(GetAimHitTarget());
		}
		ASC->TryActivateAbilityByTag(GASBlasterTags::Ability_Combat_Fire.GetTag());
	}
}

void AGASBlasterCharacter::FireButtonReleased()
{
	bFireButtonHeld = false;
	if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		ASC->CancelAbilitiesByTag(GASBlasterTags::Ability_Combat_Fire.GetTag());
	}
}

void AGASBlasterCharacter::AimButtonPressed()
{
	if (bEliminated || IsGameplayDisabled())
	{
		return;
	}
	bLocalAiming = true;
	if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		ASC->TryActivateAbilityByTag(GASBlasterTags::Ability_Combat_Aim.GetTag());
	}
}

void AGASBlasterCharacter::AimButtonReleased()
{
	bLocalAiming = false;
	if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		ASC->CancelAbilitiesByTag(GASBlasterTags::Ability_Combat_Aim.GetTag());
	}
}

void AGASBlasterCharacter::ReloadButtonPressed()
{
	if (bEliminated)
	{
		return;
	}
	if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		ASC->TryActivateAbilityByTag(GASBlasterTags::Ability_Combat_Reload.GetTag());
	}
}

void AGASBlasterCharacter::GrenadeButtonPressed()
{
	if (bEliminated)
	{
		return;
	}
	if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		ASC->TryActivateAbilityByTag(GASBlasterTags::Ability_Combat_ThrowGrenade.GetTag());
	}
}

void AGASBlasterCharacter::EquipOrSwapButtonPressed()
{
	if (bEliminated || IsGameplayDisabled())
	{
		return;
	}
	if (HasAuthority())
	{
		if (OverlappingWeapon && OverlappingWeapon->CanBePickedUp())
		{
			EquipWeapon(OverlappingWeapon);
		}
		else if (SecondaryWeapon)
		{
			SwapWeapons();
		}
	}
	else
	{
		ServerEquipOrSwapWeapon();
	}
}

void AGASBlasterCharacter::ServerEquipOrSwapWeapon_Implementation()
{
	if (bEliminated || IsGameplayDisabled())
	{
		return;
	}
	if (OverlappingWeapon && OverlappingWeapon->CanBePickedUp())
	{
		EquipWeapon(OverlappingWeapon);
	}
	else if (SecondaryWeapon)
	{
		SwapWeapons();
	}
}

void AGASBlasterCharacter::ViewTogglePressed()
{
	SwitchViewMode(CurrentViewMode == EGASBlasterViewMode::ThirdPerson
		? EGASBlasterViewMode::FirstPerson
		: EGASBlasterViewMode::ThirdPerson);
}

void AGASBlasterCharacter::PauseMenuPressed()
{
	if (AGASBlasterPlayerController* BlasterPC = Cast<AGASBlasterPlayerController>(GetController()))
	{
		BlasterPC->TogglePauseMenu();
	}
}

void AGASBlasterCharacter::SwitchViewMode(EGASBlasterViewMode NewMode)
{
	CurrentViewMode = NewMode;
	if (!CameraBoom)
	{
		return;
	}

	const bool bFirstPerson = (CurrentViewMode == EGASBlasterViewMode::FirstPerson);
	if (bFirstPerson)
	{
		CameraBoom->TargetArmLength = 0.0f;
		CameraBoom->SocketOffset = FVector(16.0f, 0.0f, 62.0f);
		CameraBoom->bDoCollisionTest = false;
	}
	else
	{
		CameraBoom->TargetArmLength = 340.0f;
		CameraBoom->SocketOffset = FVector(0.0f, 55.0f, 65.0f);
		CameraBoom->bDoCollisionTest = true;
	}

	if (IsLocallyControlled())
	{
		const bool bHideOwnerBody = bFirstPerson;
		if (HeadMesh) HeadMesh->SetOwnerNoSee(bHideOwnerBody);
		if (VisorMesh) VisorMesh->SetOwnerNoSee(bHideOwnerBody);
		if (TorsoMesh) TorsoMesh->SetOwnerNoSee(bHideOwnerBody);
		if (BackpackMesh) BackpackMesh->SetOwnerNoSee(bHideOwnerBody);
		if (CrownMesh) CrownMesh->SetOwnerNoSee(bHideOwnerBody);
	}

	PushHUDUpdate();
}

void AGASBlasterCharacter::SpawnDefaultWeapon()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AGASBlasterWeapon* StarterWeapon = GetWorld()->SpawnActor<AGASBlasterWeapon>(
		AGASBlasterWeapon::StaticClass(),
		GetActorLocation(),
		GetActorRotation(),
		Params);

	if (StarterWeapon)
	{
		StarterWeapon->InitializeWeaponType(EGASBlasterWeaponType::AssaultRifle, true);
		EquipWeapon(StarterWeapon);
	}
}

void AGASBlasterCharacter::EquipWeapon(AGASBlasterWeapon* WeaponToEquip)
{
	if (!HasAuthority() || !WeaponToEquip || !WeaponToEquip->CanBePickedUp())
	{
		return;
	}

	// Cancel in-progress reload/fire when equipping a replacement primary weapon
	if (EquippedWeapon != nullptr && SecondaryWeapon != nullptr)
	{
		if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent()))
		{
			ASC->CancelAbilitiesByTag(GASBlasterTags::Ability_Combat_Reload.GetTag());
			ASC->CancelAbilitiesByTag(GASBlasterTags::Ability_Combat_Fire.GetTag());
		}
	}

	if (EquippedWeapon != nullptr && SecondaryWeapon == nullptr)
	{
		SecondaryWeapon = WeaponToEquip;
		SecondaryWeapon->SetOwner(this);
		SecondaryWeapon->SetWeaponState(EGASBlasterWeaponState::EquippedSecondary);
		if (!ServerCarriedAmmoMap.Contains(SecondaryWeapon->GetWeaponType()))
		{
			ServerCarriedAmmoMap.Add(SecondaryWeapon->GetWeaponType(), SecondaryWeapon->GetWeaponSpec().DefaultCarriedAmmo);
		}
	}
	else
	{
		if (EquippedWeapon)
		{
			EquippedWeapon->Dropped();
		}
		EquippedWeapon = WeaponToEquip;
		EquippedWeapon->SetOwner(this);
		EquippedWeapon->SetWeaponState(EGASBlasterWeaponState::Equipped);
		if (!ServerCarriedAmmoMap.Contains(EquippedWeapon->GetWeaponType()))
		{
			ServerCarriedAmmoMap.Add(EquippedWeapon->GetWeaponType(), EquippedWeapon->GetWeaponSpec().DefaultCarriedAmmo);
		}
		UpdateCarriedAmmoForEquippedWeapon();
	}

	if (OverlappingWeapon == WeaponToEquip)
	{
		OverlappingWeapon = nullptr;
	}

	UpdateWeaponAttachments();

	if (EquippedWeapon)
	{
		OnLuaWeaponEquipped(EquippedWeapon->GetWeaponSpec().DisplayName, EquippedWeapon->GetAmmo(), EquippedWeapon->GetMagCapacity());
	}
	PushHUDUpdate();
}

void AGASBlasterCharacter::SwapWeapons()
{
	if (!HasAuthority() || !EquippedWeapon || !SecondaryWeapon)
	{
		return;
	}

	// Cancel active reload/fire so reloading weapon A never finishes refilling weapon B
	if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		ASC->CancelAbilitiesByTag(GASBlasterTags::Ability_Combat_Reload.GetTag());
		ASC->CancelAbilitiesByTag(GASBlasterTags::Ability_Combat_Fire.GetTag());
	}

	AGASBlasterWeapon* Temp = EquippedWeapon;
	EquippedWeapon = SecondaryWeapon;
	SecondaryWeapon = Temp;

	EquippedWeapon->SetWeaponState(EGASBlasterWeaponState::Equipped);
	SecondaryWeapon->SetWeaponState(EGASBlasterWeaponState::EquippedSecondary);

	UpdateCarriedAmmoForEquippedWeapon();
	UpdateWeaponAttachments();

	OnLuaWeaponEquipped(EquippedWeapon->GetWeaponSpec().DisplayName, EquippedWeapon->GetAmmo(), EquippedWeapon->GetMagCapacity());
	PushHUDUpdate();
}

void AGASBlasterCharacter::SetOverlappingWeapon(AGASBlasterWeapon* Weapon)
{
	OverlappingWeapon = Weapon;
	PushHUDUpdate();
}

void AGASBlasterCharacter::AddCarriedAmmo(int32 AmmoAmount)
{
	if (!HasAuthority() || !EquippedWeapon || AmmoAmount <= 0)
	{
		return;
	}

	const EGASBlasterWeaponType CurType = EquippedWeapon->GetWeaponType();
	int32& Reserve = ServerCarriedAmmoMap.FindOrAdd(CurType);
	Reserve = FMath::Clamp(Reserve + AmmoAmount, 0, 500);
	CarriedAmmo = Reserve;
	PushHUDUpdate();
}

void AGASBlasterCharacter::FinishReloadAuthoritative()
{
	if (!HasAuthority() || !EquippedWeapon)
	{
		return;
	}

	const int32 RoomInMag = EquippedWeapon->GetMagCapacity() - EquippedWeapon->GetAmmo();
	if (RoomInMag <= 0)
	{
		return;
	}

	const EGASBlasterWeaponType CurType = EquippedWeapon->GetWeaponType();
	int32& Reserve = ServerCarriedAmmoMap.FindOrAdd(CurType);
	const int32 AmountToLoad = FMath::Min(RoomInMag, Reserve);
	if (AmountToLoad <= 0)
	{
		return;
	}

	Reserve -= AmountToLoad;
	CarriedAmmo = Reserve;
	EquippedWeapon->AddAmmo(AmountToLoad);
	PushHUDUpdate();
}

void AGASBlasterCharacter::UpdateCarriedAmmoForEquippedWeapon()
{
	if (!HasAuthority() || !EquippedWeapon)
	{
		return;
	}
	const EGASBlasterWeaponType CurType = EquippedWeapon->GetWeaponType();
	CarriedAmmo = ServerCarriedAmmoMap.FindOrAdd(CurType);
}

void AGASBlasterCharacter::UpdateWeaponAttachments()
{
	if (EquippedWeapon && WeaponRightHandPoint)
	{
		EquippedWeapon->AttachToComponent(WeaponRightHandPoint, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}
	if (SecondaryWeapon && WeaponBackPoint)
	{
		SecondaryWeapon->AttachToComponent(WeaponBackPoint, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}
}

void AGASBlasterCharacter::OnRep_EquippedWeapon()
{
	UpdateWeaponAttachments();
	if (EquippedWeapon)
	{
		OnLuaWeaponEquipped(EquippedWeapon->GetWeaponSpec().DisplayName, EquippedWeapon->GetAmmo(), EquippedWeapon->GetMagCapacity());
	}
	PushHUDUpdate();
}

void AGASBlasterCharacter::OnRep_SecondaryWeapon()
{
	UpdateWeaponAttachments();
	PushHUDUpdate();
}

void AGASBlasterCharacter::OnRep_OverlappingWeapon()
{
	PushHUDUpdate();
}

void AGASBlasterCharacter::OnRep_CarriedAmmo()
{
	PushHUDUpdate();
}

void AGASBlasterCharacter::OnRep_LeaderCrown()
{
	ApplyLeaderCrownVisual();
}

void AGASBlasterCharacter::OnRep_Eliminated()
{
	if (bEliminated)
	{
		ApplyElimVisuals();
	}
}

void AGASBlasterCharacter::SyncLeaderCrownFromGameState()
{
	if (!HasAuthority())
	{
		return;
	}
	AGASBlasterPlayerState* PS = GetPlayerState<AGASBlasterPlayerState>();
	AGASBlasterGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGASBlasterGameState>() : nullptr;
	if (PS && GS)
	{
		SetLeaderCrown(GS->TopScoringPlayers.Contains(PS));
	}
}

void AGASBlasterCharacter::SetLeaderCrown(bool bShowCrown)
{
	if (HasAuthority())
	{
		bLeaderCrownVisible = bShowCrown;
	}
	ApplyLeaderCrownVisual();
}

void AGASBlasterCharacter::ApplyLeaderCrownVisual()
{
	if (CrownMesh)
	{
		CrownMesh->SetVisibility(bLeaderCrownVisible && !bEliminated);
	}
	OnLuaLeaderStateChanged(bLeaderCrownVisible);
}

FVector AGASBlasterCharacter::GetAimHitTarget() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return GetActorLocation() + GetActorForwardVector() * 10000.0f;
	}

	FVector TraceStart = GetActorLocation() + FVector(0.0f, 0.0f, BaseEyeHeight);
	FVector TraceDir = GetBaseAimRotation().Vector();

	// If local player has a viewport, trace from exact center of THIS world's viewport (safe under Multi-PIE)
	if (IsLocallyControlled())
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (UGameViewportClient* ViewportClient = World->GetGameViewport())
			{
				FVector2D ViewportSize = FVector2D::ZeroVector;
				ViewportClient->GetViewportSize(ViewportSize);
				if (ViewportSize.X > 1.0f && ViewportSize.Y > 1.0f)
				{
					FVector WorldPos, WorldDir;
					if (UGameplayStatics::DeprojectScreenToWorld(PC, ViewportSize * 0.5f, WorldPos, WorldDir))
					{
						TraceStart = WorldPos;
						TraceDir = WorldDir;
					}
				}
			}
		}
	}

	const FVector TraceEnd = TraceStart + TraceDir * 80000.0f;
	FHitResult HitResult;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	if (EquippedWeapon)
	{
		Params.AddIgnoredActor(EquippedWeapon);
	}
	if (SecondaryWeapon)
	{
		Params.AddIgnoredActor(SecondaryWeapon);
	}

	World->LineTraceSingleByChannel(HitResult, TraceStart, TraceEnd, ECC_Visibility, Params);
	// Blaster readme.md fix: never fall back to (0,0,0) when shooting into the sky
	return HitResult.bBlockingHit ? HitResult.ImpactPoint : TraceEnd;
}

void AGASBlasterCharacter::NotifyLocalShotFired()
{
	CrosshairShootBoost = FMath::Min(CrosshairShootBoost + 10.0f, 22.0f);
	PushHUDUpdate();
}

void AGASBlasterCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (IsLocallyControlled())
	{
		UpdateCameraAndCrosshair(DeltaTime);

		// Stream updated crosshair aim target to Server during sustained automatic fire
		if (!HasAuthority() && bFireButtonHeld && !bEliminated)
		{
			AimTargetSyncAccumulator += DeltaTime;
			if (AimTargetSyncAccumulator >= 0.05f)
			{
				AimTargetSyncAccumulator = 0.0f;
				if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent()))
				{
					ASC->SetLocalAndReplicatedAimHitTarget(GetAimHitTarget());
				}
			}
		}
		else
		{
			AimTargetSyncAccumulator = 0.0f;
		}
	}
}

void AGASBlasterCharacter::UpdateCameraAndCrosshair(float DeltaTime)
{
	// Smooth Aim FOV interpolation
	if (FollowCamera)
	{
		const float TargetFOV = (bLocalAiming && EquippedWeapon) ? EquippedWeapon->GetWeaponSpec().ZoomedFOV : DefaultFOV;
		CurrentFOV = FMath::FInterpTo(CurrentFOV, TargetFOV, DeltaTime, 16.0f);
		FollowCamera->SetFieldOfView(CurrentFOV);
	}

	// Dynamic Crosshair Spread (Velocity + InAir + Aim + Shoot kick)
	const float Speed2D = GetVelocity().Size2D();
	const float VelocitySpread = FMath::GetMappedRangeValueClamped(FVector2D(0.0f, 650.0f), FVector2D(0.0f, 14.0f), Speed2D);
	const float AirSpread = GetCharacterMovement() && GetCharacterMovement()->IsFalling() ? 10.0f : 0.0f;
	const float AimOffset = bLocalAiming ? -5.0f : 0.0f;
	CrosshairShootBoost = FMath::FInterpTo(CrosshairShootBoost, 0.0f, DeltaTime, 14.0f);
	CrosshairSpreadPx = FMath::Clamp(10.0f + VelocitySpread + AirSpread + AimOffset + CrosshairShootBoost, 6.0f, 40.0f);

	// Check if crosshair aims at an enemy character or target dummy
	bCrosshairOnTarget = false;
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (UGameViewportClient* ViewportClient = World->GetGameViewport())
			{
				FVector2D ViewportSize = FVector2D::ZeroVector;
				ViewportClient->GetViewportSize(ViewportSize);
				if (ViewportSize.X > 1.0f && ViewportSize.Y > 1.0f)
				{
					FVector WorldPos, WorldDir;
					if (UGameplayStatics::DeprojectScreenToWorld(PC, ViewportSize * 0.5f, WorldPos, WorldDir))
					{
						FHitResult CrosshairHit;
						FCollisionQueryParams Params;
						Params.AddIgnoredActor(this);
						if (EquippedWeapon) Params.AddIgnoredActor(EquippedWeapon);
						if (World->LineTraceSingleByChannel(CrosshairHit, WorldPos, WorldPos + WorldDir * 15000.0f, ECC_Visibility, Params))
						{
							AActor* HitActor = CrosshairHit.GetActor();
							if (Cast<AGASBlasterCharacter>(HitActor) || Cast<AGASBlasterTargetDummy>(HitActor))
							{
								bCrosshairOnTarget = true;
							}
						}
					}
				}
			}
		}
	}
}

void AGASBlasterCharacter::OnGASDamageTaken(AController* InstigatorController, AActor* DamageCauser, float DamageApplied, bool bHeadshot)
{
	MulticastHitFlash(bHeadshot);
	PushHUDUpdate();
}

void AGASBlasterCharacter::OnGASEliminated(AController* InstigatorController, AActor* DamageCauser, bool bHeadshot)
{
	if (!HasAuthority() || bEliminated)
	{
		return;
	}

	UWorld* World = GetWorld();
	AGASBlasterGameMode* GM = World ? World->GetAuthGameMode<AGASBlasterGameMode>() : nullptr;
	AGASBlasterPlayerController* VictimPC = Cast<AGASBlasterPlayerController>(GetController());
	AGASBlasterPlayerController* AttackerPC = Cast<AGASBlasterPlayerController>(InstigatorController);

	FString WeaponName = TEXT("Blaster");
	if (const AGASBlasterWeapon* CauserWeapon = Cast<AGASBlasterWeapon>(DamageCauser))
	{
		WeaponName = CauserWeapon->GetWeaponSpec().DisplayName;
	}
	else if (DamageCauser && DamageCauser->IsA(AGASBlasterProjectile::StaticClass()))
	{
		WeaponName = TEXT("Explosive");
	}

	if (GM)
	{
		GM->PlayerEliminated(this, VictimPC, AttackerPC, WeaponName, bHeadshot);
	}
	else
	{
		Elim(3.0f);
	}
}

void AGASBlasterCharacter::Elim(float InRespawnDelay)
{
	if (!HasAuthority() || bEliminated)
	{
		return;
	}

	bEliminated = true;
	bFireButtonHeld = false;
	bLocalAiming = false;

	if (UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		ASC->CancelAllAbilities();

		// Clear temporary buffs on elimination so they do not persist into next life
		FGameplayTagContainer BuffTags;
		BuffTags.AddTag(GASBlasterTags::State_Buff_Speed.GetTag());
		BuffTags.AddTag(GASBlasterTags::State_Buff_Jump.GetTag());
		ASC->RemoveActiveEffectsWithGrantedTags(BuffTags);

		ASC->ApplySimpleGameplayEffectToSelf(UGE_BlasterEliminated::StaticClass(), this);
	}

	DropOrDestroyWeapons();
	MulticastElim();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			ElimTimerHandle,
			this,
			&AGASBlasterCharacter::OnElimTimerFinished,
			FMath::Max(0.2f, InRespawnDelay),
			false);
	}
}

void AGASBlasterCharacter::DropOrDestroyWeapons()
{
	auto HandleWeapon = [](TObjectPtr<AGASBlasterWeapon>& WeaponPtr)
	{
		if (!WeaponPtr)
		{
			return;
		}
		if (WeaponPtr->bDestroyOnElim)
		{
			WeaponPtr->Destroy();
		}
		else
		{
			WeaponPtr->Dropped();
		}
		WeaponPtr = nullptr;
	};

	HandleWeapon(EquippedWeapon);
	HandleWeapon(SecondaryWeapon);
}

void AGASBlasterCharacter::OnElimTimerFinished()
{
	if (!HasAuthority())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (AGASBlasterGameMode* GM = World->GetAuthGameMode<AGASBlasterGameMode>())
		{
			GM->RequestRespawn(this, GetController());
		}
	}
}

void AGASBlasterCharacter::MulticastElim_Implementation()
{
	bEliminated = true;
	ApplyElimVisuals();
}

void AGASBlasterCharacter::ApplyElimVisuals()
{
	bFireButtonHeld = false;
	bLocalAiming = false;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->DisableMovement();
		MoveComp->StopMovementImmediately();
	}

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (TorsoMesh)
	{
		TorsoMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TorsoMesh->SetRelativeRotation(FRotator(85.0f, 0.0f, 0.0f));
	}
	if (HeadMesh)
	{
		HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (TorsoDynMat)
	{
		TorsoDynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.25f, 0.25f, 0.28f, 1.0f));
	}
	if (CrownMesh)
	{
		CrownMesh->SetVisibility(false);
	}

	PushHUDUpdate();
}

bool AGASBlasterCharacter::IsGameplayDisabled() const
{
	if (const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		return ASC->HasMatchingGameplayTag(GASBlasterTags::State_Disabled);
	}
	return false;
}

void AGASBlasterCharacter::SetGameplayDisabled(bool bDisabled)
{
	UGASBlasterAbilitySystemComponent* ASC = Cast<UGASBlasterAbilitySystemComponent>(GetAbilitySystemComponent());
	if (!ASC)
	{
		return;
	}

	if (bDisabled)
	{
		bFireButtonHeld = false;
		bLocalAiming = false;
		if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
		{
			MoveComp->StopMovementImmediately();
		}
		if (HasAuthority())
		{
			ASC->CancelAllAbilities();
			// Use replicated Infinite GE so State.Disabled replicates to all clients (including respawns & late joins)
			ASC->ApplySimpleGameplayEffectToSelf(UGE_BlasterDisabled::StaticClass(), this);
		}
	}
	else if (HasAuthority())
	{
		FGameplayTagContainer DisabledTags;
		DisabledTags.AddTag(GASBlasterTags::State_Disabled.GetTag());
		ASC->RemoveActiveEffectsWithGrantedTags(DisabledTags);
	}
}

void AGASBlasterCharacter::MulticastPlayFireVisual_Implementation(const FVector& Start, const FVector& End, bool bHit, FLinearColor Color)
{
	if (UWorld* World = GetWorld())
	{
		DrawDebugLine(World, Start, End, Color.ToFColor(true), false, 0.09f, 0, 1.8f);
		if (bHit)
		{
			DrawDebugPoint(World, End, 10.0f, FColor::Yellow, false, 0.16f);
		}
	}
}

void AGASBlasterCharacter::MulticastHitFlash_Implementation(bool bHeadshot)
{
	if (TorsoDynMat)
	{
		TorsoDynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.25f, 0.25f, 1.0f));
	}
	if (HeadDynMat && bHeadshot)
	{
		HeadDynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.10f, 0.10f, 1.0f));
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(HitFlashTimerHandle, this, &AGASBlasterCharacter::ResetHitFlash, 0.12f, false);
	}
}

void AGASBlasterCharacter::ResetHitFlash()
{
	if (bEliminated)
	{
		return;
	}
	if (TorsoDynMat)
	{
		TorsoDynMat->SetVectorParameterValue(TEXT("Color"), BaseBodyColor);
	}
	if (HeadDynMat)
	{
		HeadDynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.95f, 0.80f, 0.65f, 1.0f));
	}
}

void AGASBlasterCharacter::ApplyBodyPalette()
{
	static const FLinearColor Palette[] = {
		FLinearColor(0.16f, 0.56f, 0.94f, 1.0f), // Blue
		FLinearColor(0.92f, 0.34f, 0.22f, 1.0f), // Coral Red
		FLinearColor(0.20f, 0.82f, 0.48f, 1.0f), // Emerald
		FLinearColor(0.94f, 0.74f, 0.18f, 1.0f), // Amber
		FLinearColor(0.72f, 0.34f, 0.94f, 1.0f), // Violet
		FLinearColor(0.18f, 0.84f, 0.84f, 1.0f)  // Cyan
	};

	int32 ColorIdx = 0;
	if (APlayerState* PS = GetPlayerState())
	{
		ColorIdx = FMath::Abs(PS->GetPlayerId()) % UE_ARRAY_COUNT(Palette);
	}
	BaseBodyColor = Palette[ColorIdx];

	UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!BaseMat)
	{
		return;
	}

	TorsoDynMat = UMaterialInstanceDynamic::Create(BaseMat, this);
	HeadDynMat = UMaterialInstanceDynamic::Create(BaseMat, this);
	if (TorsoMesh && TorsoDynMat)
	{
		TorsoDynMat->SetVectorParameterValue(TEXT("Color"), BaseBodyColor);
		TorsoMesh->SetMaterial(0, TorsoDynMat);
	}
	if (HeadMesh && HeadDynMat)
	{
		HeadDynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.95f, 0.80f, 0.65f, 1.0f));
		HeadMesh->SetMaterial(0, HeadDynMat);
	}
	if (VisorMesh)
	{
		UMaterialInstanceDynamic* VisorMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		VisorMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.10f, 0.15f, 1.0f));
		VisorMesh->SetMaterial(0, VisorMat);
	}
	if (BackpackMesh)
	{
		UMaterialInstanceDynamic* PackMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		PackMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.18f, 0.20f, 0.24f, 1.0f));
		BackpackMesh->SetMaterial(0, PackMat);
	}
	if (CrownMesh)
	{
		UMaterialInstanceDynamic* CrownMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		CrownMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.82f, 0.10f, 1.0f));
		CrownMesh->SetMaterial(0, CrownMat);
	}
}

void AGASBlasterCharacter::PushHUDUpdate()
{
	if (AGASBlasterPlayerController* PC = Cast<AGASBlasterPlayerController>(GetController()))
	{
		PC->RefreshHUDFromPlayerState();
	}
}
