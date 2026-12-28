// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterAssetGenCommandlet.h"
#include "GASBlaster/GASBlasterTypes.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "GASBlaster/GASBlasterGameMode.h"
#include "GASBlaster/GASBlasterPickupSpawner.h"
#include "GASBlaster/GASBlasterTargetDummy.h"
#include "GASBlaster/GASBlasterWeapon.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace
{
	bool SaveGASBlasterPackage(UPackage* Package, UObject* Asset, bool bIsMap = false)
	{
		if (!Package || !Asset)
		{
			return false;
		}
		Package->MarkPackageDirty();
		FAssetRegistryModule::AssetCreated(Asset);

		const FString Extension = bIsMap ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension();
		const FString FilePath = FPackageName::LongPackageNameToFilename(Package->GetName(), Extension);
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(FilePath), true);

		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		SaveArgs.SaveFlags = SAVE_None;
		SaveArgs.Error = GError;
		const bool bSaved = UPackage::SavePackage(Package, Asset, *FilePath, SaveArgs);
		UE_LOG(LogGASBlaster, Log, TEXT("[ASSET_GEN] Saved %s -> %s (ok=%d)"), *Package->GetName(), *FilePath, bSaved ? 1 : 0);
		return bSaved;
	}

	UInputAction* CreateOrReplaceInputAction(const FString& AssetName, EInputActionValueType ValueType)
	{
		const FString PkgPath = FString::Printf(TEXT("/Game/GASBlaster/Input/%s"), *AssetName);
		UPackage* Package = CreatePackage(*PkgPath);
		UInputAction* Action = NewObject<UInputAction>(Package, *AssetName, RF_Public | RF_Standalone);
		Action->ValueType = ValueType;
		SaveGASBlasterPackage(Package, Action, false);
		return Action;
	}

	bool GenerateGASBlasterInputAssets()
	{
		UInputAction* IAMove = CreateOrReplaceInputAction(TEXT("IA_GASBlaster_Move"), EInputActionValueType::Axis2D);
		UInputAction* IALook = CreateOrReplaceInputAction(TEXT("IA_GASBlaster_Look"), EInputActionValueType::Axis2D);
		UInputAction* IAJump = CreateOrReplaceInputAction(TEXT("IA_GASBlaster_Jump"), EInputActionValueType::Boolean);
		UInputAction* IACrouch = CreateOrReplaceInputAction(TEXT("IA_GASBlaster_Crouch"), EInputActionValueType::Boolean);
		UInputAction* IAFire = CreateOrReplaceInputAction(TEXT("IA_GASBlaster_Fire"), EInputActionValueType::Boolean);
		UInputAction* IAAim = CreateOrReplaceInputAction(TEXT("IA_GASBlaster_Aim"), EInputActionValueType::Boolean);
		UInputAction* IAReload = CreateOrReplaceInputAction(TEXT("IA_GASBlaster_Reload"), EInputActionValueType::Boolean);
		UInputAction* IAEquip = CreateOrReplaceInputAction(TEXT("IA_GASBlaster_Equip"), EInputActionValueType::Boolean);
		UInputAction* IAGrenade = CreateOrReplaceInputAction(TEXT("IA_GASBlaster_Grenade"), EInputActionValueType::Boolean);
		UInputAction* IAViewToggle = CreateOrReplaceInputAction(TEXT("IA_GASBlaster_ViewToggle"), EInputActionValueType::Boolean);
		UInputAction* IAPauseMenu = CreateOrReplaceInputAction(TEXT("IA_GASBlaster_PauseMenu"), EInputActionValueType::Boolean);

		UPackage* ImcPkg = CreatePackage(TEXT("/Game/GASBlaster/Input/IMC_GASBlaster"));
		UInputMappingContext* IMC = NewObject<UInputMappingContext>(ImcPkg, TEXT("IMC_GASBlaster"), RF_Public | RF_Standalone);

		// WASD movement
		{
			FEnhancedActionKeyMapping& WMap = IMC->MapKey(IAMove, EKeys::W);
			WMap.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(IMC));

			FEnhancedActionKeyMapping& SMap = IMC->MapKey(IAMove, EKeys::S);
			SMap.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(IMC));
			SMap.Modifiers.Add(NewObject<UInputModifierNegate>(IMC));

			IMC->MapKey(IAMove, EKeys::D);

			FEnhancedActionKeyMapping& AMap = IMC->MapKey(IAMove, EKeys::A);
			AMap.Modifiers.Add(NewObject<UInputModifierNegate>(IMC));
		}

		// Mouse look (invert Y for natural pitch)
		{
			FEnhancedActionKeyMapping& MouseMap = IMC->MapKey(IALook, EKeys::Mouse2D);
			UInputModifierNegate* InvertY = NewObject<UInputModifierNegate>(IMC);
			InvertY->bX = false;
			InvertY->bY = true;
			InvertY->bZ = false;
			MouseMap.Modifiers.Add(InvertY);
		}

		IMC->MapKey(IAJump, EKeys::SpaceBar);
		IMC->MapKey(IACrouch, EKeys::C);
		IMC->MapKey(IACrouch, EKeys::LeftControl);
		IMC->MapKey(IAFire, EKeys::LeftMouseButton);
		IMC->MapKey(IAAim, EKeys::RightMouseButton);
		IMC->MapKey(IAReload, EKeys::R);
		IMC->MapKey(IAEquip, EKeys::E);
		IMC->MapKey(IAGrenade, EKeys::G);
		IMC->MapKey(IAViewToggle, EKeys::V);
		IMC->MapKey(IAPauseMenu, EKeys::P);
		IMC->MapKey(IAPauseMenu, EKeys::Escape);

		return SaveGASBlasterPackage(ImcPkg, IMC, false);
	}

	AStaticMeshActor* SpawnGeometricBlock(
		UWorld* World,
		UStaticMesh* Mesh,
		const FVector& Location,
		const FVector& Scale,
		const FString& Label)
	{
		if (!World || !Mesh)
		{
			return nullptr;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Block = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Location, FRotator::ZeroRotator, Params);
		if (Block && Block->GetStaticMeshComponent())
		{
			Block->SetMobility(EComponentMobility::Static);
			Block->GetStaticMeshComponent()->SetStaticMesh(Mesh);
			Block->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
			Block->SetActorScale3D(Scale);
			Block->SetActorLabel(Label);
		}
		return Block;
	}

	bool GenerateGASBlasterFFAMap()
	{
		const FString MapPkgPath = TEXT("/Game/GASBlaster/Maps/L_GASBlaster_FFA");
		UPackage* MapPackage = CreatePackage(*MapPkgPath);
		UWorld* TargetWorld = nullptr;

		// Duplicate UE built-in Template_Default map so sky/atmosphere/lighting come directly from the engine template
		if (UPackage* TemplatePkg = LoadPackage(nullptr, TEXT("/Engine/Maps/Templates/Template_Default"), LOAD_None))
		{
			if (UWorld* TemplateWorld = UWorld::FindWorldInPackage(TemplatePkg))
			{
				FObjectDuplicationParameters DupParams(TemplateWorld, MapPackage);
				DupParams.DestName = FName(TEXT("L_GASBlaster_FFA"));
				DupParams.FlagMask = RF_Public | RF_Standalone;
				TargetWorld = Cast<UWorld>(StaticDuplicateObjectEx(DupParams));
				if (TargetWorld)
				{
					UE_LOG(LogGASBlaster, Log, TEXT("[ASSET_GEN] Duplicated /Engine/Maps/Templates/Template_Default into L_GASBlaster_FFA"));
				}
			}
		}

		// Fallback: create clean world with DirectionalLight + SkyLight if template duplication fails
		if (!TargetWorld)
		{
			TargetWorld = UWorld::CreateWorld(EWorldType::Inactive, false, TEXT("L_GASBlaster_FFA"), MapPackage, true, ERHIFeatureLevel::SM6);
			if (!TargetWorld)
			{
				return false;
			}
			FActorSpawnParameters LightParams;
			LightParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ADirectionalLight* Sun = TargetWorld->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FVector(0.0f, 0.0f, 800.0f), FRotator(-50.0f, 35.0f, 0.0f), LightParams))
			{
				Sun->SetActorLabel(TEXT("SunLight"));
			}
			if (ASkyLight* Sky = TargetWorld->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FVector(0.0f, 0.0f, 600.0f), FRotator::ZeroRotator, LightParams))
			{
				Sky->SetActorLabel(TEXT("SkyLight"));
			}
		}

		TargetWorld->SetFlags(RF_Public | RF_Standalone);

		// Remove default center PlayerStart(s) from template so our FFA arena spawns are cleanly positioned
		TArray<APlayerStart*> ExistingStarts;
		for (TActorIterator<APlayerStart> It(TargetWorld); It; ++It)
		{
			ExistingStarts.Add(*It);
		}
		for (APlayerStart* OldStart : ExistingStarts)
		{
			OldStart->Destroy();
		}

		if (AWorldSettings* WS = TargetWorld->GetWorldSettings())
		{
			WS->DefaultGameMode = AGASBlasterGameMode::StaticClass();
		}

		UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* CylMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

		// Arena Floor (top surface at Z = 0, covers 4000x4000)
		SpawnGeometricBlock(TargetWorld, CubeMesh, FVector(0.0f, 0.0f, -50.0f), FVector(40.0f, 40.0f, 1.0f), TEXT("Arena_Floor"));

		// Perimeter Walls (keep players & bouncing grenades inside the arena)
		SpawnGeometricBlock(TargetWorld, CubeMesh, FVector(2000.0f, 0.0f, 180.0f), FVector(1.0f, 41.0f, 3.6f), TEXT("Wall_North"));
		SpawnGeometricBlock(TargetWorld, CubeMesh, FVector(-2000.0f, 0.0f, 180.0f), FVector(1.0f, 41.0f, 3.6f), TEXT("Wall_South"));
		SpawnGeometricBlock(TargetWorld, CubeMesh, FVector(0.0f, 2000.0f, 180.0f), FVector(41.0f, 1.0f, 3.6f), TEXT("Wall_East"));
		SpawnGeometricBlock(TargetWorld, CubeMesh, FVector(0.0f, -2000.0f, 180.0f), FVector(41.0f, 1.0f, 3.6f), TEXT("Wall_West"));

		// Tactical Geometric Cover Blocks & Pillars
		SpawnGeometricBlock(TargetWorld, CubeMesh, FVector(0.0f, 0.0f, 75.0f), FVector(2.8f, 2.8f, 1.5f), TEXT("Cover_CenterPlatform"));
		SpawnGeometricBlock(TargetWorld, CubeMesh, FVector(750.0f, 0.0f, 110.0f), FVector(1.0f, 4.5f, 2.2f), TEXT("Cover_Wall_N"));
		SpawnGeometricBlock(TargetWorld, CubeMesh, FVector(-750.0f, 0.0f, 110.0f), FVector(1.0f, 4.5f, 2.2f), TEXT("Cover_Wall_S"));
		SpawnGeometricBlock(TargetWorld, CubeMesh, FVector(0.0f, 750.0f, 110.0f), FVector(4.5f, 1.0f, 2.2f), TEXT("Cover_Wall_E"));
		SpawnGeometricBlock(TargetWorld, CubeMesh, FVector(0.0f, -750.0f, 110.0f), FVector(4.5f, 1.0f, 2.2f), TEXT("Cover_Wall_W"));

		SpawnGeometricBlock(TargetWorld, CylMesh, FVector(1050.0f, 1050.0f, 180.0f), FVector(2.2f, 2.2f, 3.6f), TEXT("Pillar_NE"));
		SpawnGeometricBlock(TargetWorld, CylMesh, FVector(-1050.0f, 1050.0f, 180.0f), FVector(2.2f, 2.2f, 3.6f), TEXT("Pillar_SE"));
		SpawnGeometricBlock(TargetWorld, CylMesh, FVector(1050.0f, -1050.0f, 180.0f), FVector(2.2f, 2.2f, 3.6f), TEXT("Pillar_NW"));
		SpawnGeometricBlock(TargetWorld, CylMesh, FVector(-1050.0f, -1050.0f, 180.0f), FVector(2.2f, 2.2f, 3.6f), TEXT("Pillar_SW"));

		// 6 FFA PlayerStarts around the arena facing inward
		const TArray<FVector> SpawnPositions = {
			FVector(-1450.0f, 0.0f, 110.0f),
			FVector(1450.0f, 0.0f, 110.0f),
			FVector(0.0f, -1450.0f, 110.0f),
			FVector(0.0f, 1450.0f, 110.0f),
			FVector(-1250.0f, -1250.0f, 110.0f),
			FVector(1250.0f, 1250.0f, 110.0f)
		};
		for (int32 Idx = 0; Idx < SpawnPositions.Num(); ++Idx)
		{
			const FVector Loc = SpawnPositions[Idx];
			const FRotator LookCenter = (FVector::ZeroVector - Loc).Rotation();
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (APlayerStart* Start = TargetWorld->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), Loc, FRotator(0.0f, LookCenter.Yaw, 0.0f), Params))
			{
				Start->SetActorLabel(FString::Printf(TEXT("FFA_PlayerStart_%d"), Idx + 1));
			}
		}

		// Ground Weapon Pickups (Plasma Launcher, Scatter Shotgun, Extra Assault Rifle)
		auto SpawnMapWeapon = [&](const FVector& Loc, EGASBlasterWeaponType Type, const FString& Label)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AGASBlasterWeapon* Weapon = TargetWorld->SpawnActor<AGASBlasterWeapon>(AGASBlasterWeapon::StaticClass(), Loc, FRotator::ZeroRotator, Params))
			{
				Weapon->WeaponType = Type;
				Weapon->bDestroyOnElim = false;
				Weapon->SetActorLabel(Label);
			}
		};

		SpawnMapWeapon(FVector(0.0f, 0.0f, 185.0f), EGASBlasterWeaponType::PlasmaLauncher, TEXT("PickupWeapon_PlasmaLauncher"));
		SpawnMapWeapon(FVector(460.0f, 460.0f, 45.0f), EGASBlasterWeaponType::Shotgun, TEXT("PickupWeapon_Shotgun"));
		SpawnMapWeapon(FVector(-460.0f, -460.0f, 45.0f), EGASBlasterWeaponType::AssaultRifle, TEXT("PickupWeapon_AssaultRifle"));

		// 5 GAS Buff & Resource Pickup Spawners
		auto SpawnPickupPad = [&](const FVector& Loc, EGASBlasterPickupType Type, const FString& Label)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AGASBlasterPickupSpawner* Spawner = TargetWorld->SpawnActor<AGASBlasterPickupSpawner>(AGASBlasterPickupSpawner::StaticClass(), Loc, FRotator::ZeroRotator, Params))
			{
				Spawner->PickupType = Type;
				Spawner->RespawnDelay = 10.0f;
				Spawner->SetActorLabel(Label);
			}
		};

		SpawnPickupPad(FVector(-520.0f, 520.0f, 4.0f), EGASBlasterPickupType::Health, TEXT("PickupSpawner_Health"));
		SpawnPickupPad(FVector(520.0f, -520.0f, 4.0f), EGASBlasterPickupType::Shield, TEXT("PickupSpawner_Shield"));
		SpawnPickupPad(FVector(1200.0f, 0.0f, 4.0f), EGASBlasterPickupType::Speed, TEXT("PickupSpawner_Speed"));
		SpawnPickupPad(FVector(-1200.0f, 0.0f, 4.0f), EGASBlasterPickupType::Jump, TEXT("PickupSpawner_Jump"));
		SpawnPickupPad(FVector(0.0f, 1200.0f, 4.0f), EGASBlasterPickupType::Ammo, TEXT("PickupSpawner_Ammo"));

		// 2 GAS Target Dummies for instant solo shooting / headshot testing
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AGASBlasterTargetDummy* Dummy1 = TargetWorld->SpawnActor<AGASBlasterTargetDummy>(AGASBlasterTargetDummy::StaticClass(), FVector(-900.0f, 380.0f, 0.0f), FRotator(0.0f, -15.0f, 0.0f), Params))
			{
				Dummy1->SetActorLabel(TEXT("GAS_TargetDummy_1"));
			}
			if (AGASBlasterTargetDummy* Dummy2 = TargetWorld->SpawnActor<AGASBlasterTargetDummy>(AGASBlasterTargetDummy::StaticClass(), FVector(-900.0f, -380.0f, 0.0f), FRotator(0.0f, 15.0f, 0.0f), Params))
			{
				Dummy2->SetActorLabel(TEXT("GAS_TargetDummy_2"));
			}
		}

		const bool bSaved = SaveGASBlasterPackage(MapPackage, TargetWorld, true);
		TargetWorld->DestroyWorld(false);
		return bSaved;
	}
}
#endif

UGASBlasterAssetGenCommandlet::UGASBlasterAssetGenCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UGASBlasterAssetGenCommandlet::Main(const FString& Params)
{
	(void)Params;
#if WITH_EDITOR
	const bool bInputOk = GenerateGASBlasterInputAssets();
	const bool bMapOk = GenerateGASBlasterFFAMap();

	UE_LOG(LogGASBlaster, Log, TEXT("[ASSET_GEN] GASBlaster Complete: Input=%d Map=%d"),
		bInputOk ? 1 : 0, bMapOk ? 1 : 0);
	return (bInputOk && bMapOk) ? 0 : 1;
#else
	return 1;
#endif
}
