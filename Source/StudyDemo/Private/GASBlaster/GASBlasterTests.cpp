// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "GASBlaster/GASBlasterAbilitySystemComponent.h"
#include "GASBlaster/GASBlasterAttributeSet.h"
#include "GASBlaster/GASBlasterCharacter.h"
#include "GASBlaster/GASBlasterGameMode.h"
#include "GASBlaster/GASBlasterGameState.h"
#include "GASBlaster/GASBlasterGameplayAbilities.h"
#include "GASBlaster/GASBlasterGameplayEffects.h"
#include "GASBlaster/GASBlasterGameplayTags.h"
#include "GASBlaster/GASBlasterHUDLayout.h"
#include "GASBlaster/GASBlasterPauseMenu.h"
#include "GASBlaster/GASBlasterPickup.h"
#include "GASBlaster/GASBlasterPickupSpawner.h"
#include "GASBlaster/GASBlasterPlayerController.h"
#include "GASBlaster/GASBlasterPlayerState.h"
#include "GASBlaster/GASBlasterPrimaryLayout.h"
#include "GASBlaster/GASBlasterProjectile.h"
#include "GASBlaster/GASBlasterTargetDummy.h"
#include "GASBlaster/GASBlasterWeapon.h"
#include "CommonButtonBase.h"
#include "CommonInputModeTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "UnLuaModule.h"

namespace
{
	struct FScopedGASBlasterTestWorld
	{
		IUnLuaModule& UnLuaModule;
		bool bWasUnLuaActive = false;
		UWorld* TestWorld = nullptr;
		UGameInstance* TestGameInstance = nullptr;
		AGASBlasterGameMode* GameMode = nullptr;
		AGASBlasterGameState* GameState = nullptr;

		FScopedGASBlasterTestWorld()
			: UnLuaModule(IUnLuaModule::Get())
		{
			bWasUnLuaActive = UnLuaModule.IsActive();
			if (!bWasUnLuaActive)
			{
				UnLuaModule.SetActive(true);
			}

			TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
			if (!TestWorld)
			{
				return;
			}

			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(TestWorld);

			TestGameInstance = NewObject<UGameInstance>(GEngine);
			TestGameInstance->AddToRoot();
			TestWorld->SetGameInstance(TestGameInstance);
			WorldContext.OwningGameInstance = TestGameInstance;

			if (AWorldSettings* WS = TestWorld->GetWorldSettings())
			{
				WS->DefaultGameMode = AGASBlasterGameMode::StaticClass();
			}

			// Spawn solid arena floor (top surface at Z = 0) so characters & bouncing grenades don't fall into the void during timed ticks
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
			{
				if (AStaticMeshActor* Floor = TestWorld->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FVector(0.0f, 0.0f, -50.0f), FRotator::ZeroRotator, Params))
				{
					Floor->SetMobility(EComponentMobility::Static);
					Floor->GetStaticMeshComponent()->SetStaticMesh(CubeMesh);
					Floor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
					Floor->SetActorScale3D(FVector(100.0f, 100.0f, 1.0f));
				}
			}

			// Spawn 2 PlayerStarts for respawn verification
			TestWorld->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), FVector(-400.0f, 0.0f, 100.0f), FRotator::ZeroRotator, Params);
			TestWorld->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), FVector(400.0f, 0.0f, 100.0f), FRotator(0.0f, 180.0f, 0.0f), Params);

			// Use the real UE world bootstrap path so AuthorityGameMode, GameState, and NotifyBeginPlay are wired
			TestWorld->SetGameMode(FURL());
			TestWorld->InitializeActorsForPlay(FURL());
			if (AWorldSettings* WS = TestWorld->GetWorldSettings())
			{
				WS->NotifyBeginPlay();
			}
			TestWorld->BeginPlay();

			GameMode = TestWorld->GetAuthGameMode<AGASBlasterGameMode>();
			GameState = TestWorld->GetGameState<AGASBlasterGameState>();
		}

		~FScopedGASBlasterTestWorld()
		{
			if (TestWorld)
			{
				TestWorld->EndPlay(EEndPlayReason::Destroyed);
				TestWorld->DestroyWorld(false);
				GEngine->DestroyWorldContext(TestWorld);
			}
			if (TestGameInstance)
			{
				TestGameInstance->RemoveFromRoot();
				TestGameInstance = nullptr;
			}
			if (!bWasUnLuaActive)
			{
				UnLuaModule.SetActive(false);
			}
		}

		struct FTestPlayer
		{
			AGASBlasterPlayerController* PC = nullptr;
			AGASBlasterPlayerState* PS = nullptr;
			AGASBlasterCharacter* Char = nullptr;
		};

		FTestPlayer SpawnTestPlayer(const FString& PlayerName, const FVector& Location, const FRotator& Rotation)
		{
			FTestPlayer Result;
			if (!TestWorld)
			{
				return Result;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

			Result.PC = TestWorld->SpawnActor<AGASBlasterPlayerController>(AGASBlasterPlayerController::StaticClass(), Location, Rotation, Params);
			if (Result.PC)
			{
				// Attach a LocalPlayer so IsLocalController() is true (mirrors real PIE/Client local player)
				ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
				Result.PC->Player = LocalPlayer;
			}
			Result.PS = TestWorld->SpawnActor<AGASBlasterPlayerState>(AGASBlasterPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
			if (Result.PS)
			{
				Result.PS->SetPlayerName(PlayerName);
				if (GameState)
				{
					GameState->AddPlayerState(Result.PS);
				}
			}
			if (Result.PC && Result.PS)
			{
				Result.PC->PlayerState = Result.PS;
				Result.PS->SetOwner(Result.PC);
			}

			Result.Char = TestWorld->SpawnActor<AGASBlasterCharacter>(AGASBlasterCharacter::StaticClass(), Location, Rotation, Params);
			if (Result.PC && Result.Char)
			{
				Result.PC->Possess(Result.Char);
				Result.PC->SetControlRotation(Rotation);
			}
			return Result;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASBlasterAttributesAndEffectsTest,
	"StudyDemo.GASBlaster.GASAttributesAndEffects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGASBlasterAttributesAndEffectsTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FScopedGASBlasterTestWorld Fixture;
	auto Player = Fixture.SpawnTestPlayer(TEXT("TesterA"), FVector(0.0f, 0.0f, 100.0f), FRotator::ZeroRotator);

	TestNotNull(TEXT("Character spawned"), Player.Char);
	TestNotNull(TEXT("PlayerState spawned"), Player.PS);
	if (!Player.Char || !Player.PS)
	{
		return false;
	}

	UGASBlasterAbilitySystemComponent* ASC = Player.PS->GetGASBlasterASC();
	UGASBlasterAttributeSet* Attrs = Player.PS->GetAttributeSet();
	TestNotNull(TEXT("ASC exists on PlayerState"), ASC);
	TestNotNull(TEXT("AttributeSet exists on PlayerState"), Attrs);
	if (!ASC || !Attrs)
	{
		return false;
	}

	// 1. Initial attributes from UGE_BlasterInitAttributes
	TestEqual(TEXT("Initial Health = 100"), Attrs->GetHealth(), 100.0f);
	TestEqual(TEXT("Initial MaxHealth = 100"), Attrs->GetMaxHealth(), 100.0f);
	TestEqual(TEXT("Initial Shield = 0"), Attrs->GetShield(), 0.0f);
	TestEqual(TEXT("Initial MoveSpeed = 600"), Attrs->GetMoveSpeed(), 600.0f);
	TestEqual(TEXT("Initial JumpZVelocity = 600"), Attrs->GetJumpZVelocity(), 600.0f);

	// 2. Shield GE + Clamping
	ASC->ApplySetByCallerGameplayEffectToTarget(ASC, UGE_BlasterShield::StaticClass(), GASBlasterTags::Data_Shield.GetTag(), 50.0f, Player.Char);
	TestEqual(TEXT("Shield increased to 50"), Attrs->GetShield(), 50.0f);

	// 3. Shield absorbs damage before Health
	ASC->ApplySetByCallerGameplayEffectToTarget(ASC, UGE_BlasterDamage::StaticClass(), GASBlasterTags::Data_Damage.GetTag(), 30.0f, Player.Char);
	TestEqual(TEXT("Shield absorbed 30 -> 20 left"), Attrs->GetShield(), 20.0f);
	TestEqual(TEXT("Health untouched at 100"), Attrs->GetHealth(), 100.0f);

	// 4. Overflow damage spills from Shield into Health
	ASC->ApplySetByCallerGameplayEffectToTarget(ASC, UGE_BlasterDamage::StaticClass(), GASBlasterTags::Data_Damage.GetTag(), 45.0f, Player.Char);
	TestEqual(TEXT("Shield depleted to 0"), Attrs->GetShield(), 0.0f);
	TestEqual(TEXT("Overflow 25 hit Health -> 75"), Attrs->GetHealth(), 75.0f);

	// 5. Heal GE clamps at MaxHealth
	ASC->ApplySetByCallerGameplayEffectToTarget(ASC, UGE_BlasterHeal::StaticClass(), GASBlasterTags::Data_Heal.GetTag(), 60.0f, Player.Char);
	TestEqual(TEXT("Heal clamped at MaxHealth 100"), Attrs->GetHealth(), 100.0f);

	// 6. Speed & Jump Duration Buff GEs + GameplayTags + Movement sync
	ASC->ApplySimpleGameplayEffectToSelf(UGE_BlasterSpeedBuff::StaticClass(), Player.Char);
	TestTrue(TEXT("State.Buff.Speed tag granted"), ASC->HasMatchingGameplayTag(GASBlasterTags::State_Buff_Speed));
	TestEqual(TEXT("MoveSpeed buffed to 880"), Attrs->GetMoveSpeed(), 880.0f);
	TestEqual(TEXT("CharacterMovement MaxWalkSpeed synced to 880"), Player.Char->GetCharacterMovement()->MaxWalkSpeed, 880.0f);

	ASC->ApplySimpleGameplayEffectToSelf(UGE_BlasterJumpBuff::StaticClass(), Player.Char);
	TestTrue(TEXT("State.Buff.Jump tag granted"), ASC->HasMatchingGameplayTag(GASBlasterTags::State_Buff_Jump));
	TestEqual(TEXT("JumpZVelocity buffed to 920"), Attrs->GetJumpZVelocity(), 920.0f);
	TestEqual(TEXT("CharacterMovement JumpZVelocity synced to 920"), Player.Char->GetCharacterMovement()->JumpZVelocity, 920.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASBlasterUnLuaWeaponsAndAbilitiesTest,
	"StudyDemo.GASBlaster.UnLuaWeaponsAndGASAbilities",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGASBlasterUnLuaWeaponsAndAbilitiesTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FScopedGASBlasterTestWorld Fixture;
	if (Fixture.GameMode)
	{
		Fixture.GameMode->StartMatch();
	}
	auto Shooter = Fixture.SpawnTestPlayer(TEXT("Shooter"), FVector(0.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
	TestNotNull(TEXT("Shooter spawned"), Shooter.Char);
	if (!Shooter.Char || !Shooter.PS)
	{
		return false;
	}

	UGASBlasterAbilitySystemComponent* ASC = Shooter.PS->GetGASBlasterASC();
	UGASBlasterAttributeSet* Attrs = Shooter.PS->GetAttributeSet();

	// 1. Verify default Assault Rifle loaded spec from UnLua WeaponConfig.lua
	AGASBlasterWeapon* AR = Shooter.Char->GetEquippedWeapon();
	TestNotNull(TEXT("Default Assault Rifle equipped"), AR);
	if (!AR)
	{
		return false;
	}
	TestEqual(TEXT("UnLua AR DisplayName loaded"), AR->GetWeaponSpec().DisplayName, FString(TEXT("Assault Rifle (AR-59)")));
	TestEqual(TEXT("AR MagCapacity = 30"), AR->GetMagCapacity(), 30);
	TestEqual(TEXT("AR Ammo = 30"), AR->GetAmmo(), 30);

	// 2. Equip a Plasma Launcher into secondary slot & swap
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGASBlasterWeapon* Launcher = Fixture.TestWorld->SpawnActor<AGASBlasterWeapon>(AGASBlasterWeapon::StaticClass(), FVector(50.0f, 0.0f, 100.0f), FRotator::ZeroRotator, SpawnParams);
	TestNotNull(TEXT("Plasma Launcher spawned"), Launcher);
	if (Launcher)
	{
		Launcher->InitializeWeaponType(EGASBlasterWeaponType::PlasmaLauncher, false);
		TestEqual(TEXT("UnLua PlasmaLauncher DisplayName loaded"), Launcher->GetWeaponSpec().DisplayName, FString(TEXT("Plasma Launcher (PL-X)")));
		Shooter.Char->EquipWeapon(Launcher);
		TestEqual(TEXT("Launcher stored as SecondaryWeapon"), Shooter.Char->GetSecondaryWeapon(), Launcher);
		Shooter.Char->SwapWeapons();
		TestEqual(TEXT("Swapped to PlasmaLauncher"), Shooter.Char->GetEquippedWeapon(), Launcher);
		Shooter.Char->SwapWeapons();
		TestEqual(TEXT("Swapped back to AssaultRifle"), Shooter.Char->GetEquippedWeapon(), AR);
	}

	// 3. Aim Ability slows MoveSpeed & applies State.Combat.Aiming, then restores on release
	Shooter.Char->AimButtonPressed();
	TestTrue(TEXT("State.Combat.Aiming active"), ASC->HasMatchingGameplayTag(GASBlasterTags::State_Combat_Aiming));
	TestTrue(TEXT("MoveSpeed slowed to ~360 while aiming"), FMath::IsNearlyEqual(Attrs->GetMoveSpeed(), 360.0f, 1.0f));
	Shooter.Char->AimButtonReleased();
	TestFalse(TEXT("State.Combat.Aiming cleared on release"), ASC->HasMatchingGameplayTag(GASBlasterTags::State_Combat_Aiming));
	TestTrue(TEXT("MoveSpeed restored to 600"), FMath::IsNearlyEqual(Attrs->GetMoveSpeed(), 600.0f, 1.0f));

	// 4. Fire Ability hits a Target Dummy directly in front & consumes ammo
	AGASBlasterTargetDummy* Dummy = Fixture.TestWorld->SpawnActor<AGASBlasterTargetDummy>(
		AGASBlasterTargetDummy::StaticClass(), FVector(500.0f, 0.0f, 15.0f), FRotator(0.0f, 180.0f, 0.0f), SpawnParams);
	TestNotNull(TEXT("TargetDummy spawned"), Dummy);
	const float DummyShieldBefore = Dummy && Dummy->GetAttributeSet() ? Dummy->GetAttributeSet()->GetShield() : 0.0f;

	Shooter.Char->FireButtonPressed();
	Shooter.Char->FireButtonReleased();
	TestEqual(TEXT("Ammo consumed 30 -> 29"), AR->GetAmmo(), 29);
	if (Dummy && Dummy->GetAttributeSet())
	{
		TestTrue(TEXT("TargetDummy took HitScan GAS damage"), Dummy->GetAttributeSet()->GetShield() < DummyShieldBefore || Dummy->GetAttributeSet()->GetHealth() < 100.0f);
	}

	// 5. Reload Ability blocks Fire while active, then refills magazine from CarriedAmmo
	const int32 CarriedBefore = Shooter.Char->GetCarriedAmmo();
	Shooter.Char->ReloadButtonPressed();
	TestTrue(TEXT("State.Combat.Reloading tag active"), ASC->HasMatchingGameplayTag(GASBlasterTags::State_Combat_Reloading));
	TestFalse(TEXT("Fire blocked while State.Combat.Reloading active"), ASC->TryActivateAbilityByTag(GASBlasterTags::Ability_Combat_Fire.GetTag()));

	// Complete reload immediately for deterministic test
	if (FGameplayAbilitySpec* ReloadSpec = ASC->FindAbilitySpecFromClass(UGA_BlasterReload::StaticClass()))
	{
		if (UGA_BlasterReload* ReloadInst = Cast<UGA_BlasterReload>(ReloadSpec->GetPrimaryInstance()))
		{
			ReloadInst->CompleteReloadNow();
		}
	}
	TestFalse(TEXT("State.Combat.Reloading cleared"), ASC->HasMatchingGameplayTag(GASBlasterTags::State_Combat_Reloading));
	TestEqual(TEXT("Magazine refilled back to 30"), AR->GetAmmo(), 30);
	TestEqual(TEXT("CarriedAmmo decreased by 1"), Shooter.Char->GetCarriedAmmo(), CarriedBefore - 1);

	// 6. Edge case: Reload refused when magazine is already full
	TestFalse(TEXT("Reload refused when magazine is full"), ASC->TryActivateAbilityByTag(GASBlasterTags::Ability_Combat_Reload.GetTag()));

	// 7. Edge case: Fire refused when ammo is 0
	while (AR->GetAmmo() > 0)
	{
		AR->SpendRound();
	}
	TestEqual(TEXT("Ammo drained to 0"), AR->GetAmmo(), 0);
	TestFalse(TEXT("Fire refused when weapon ammo is 0"), ASC->TryActivateAbilityByTag(GASBlasterTags::Ability_Combat_Fire.GetTag()));

	// 8. Grenade Throw Ability spawns projectile + applies Cooldown.Combat.Grenade + radial splash damage
	Shooter.Char->GrenadeButtonPressed();
	TestTrue(TEXT("Cooldown.Combat.Grenade tag applied"), ASC->HasMatchingGameplayTag(GASBlasterTags::Cooldown_Combat_Grenade));
	TestFalse(TEXT("Immediate second grenade throw blocked by GAS cooldown"), ASC->TryActivateAbilityByTag(GASBlasterTags::Ability_Combat_ThrowGrenade.GetTag()));

	AGASBlasterProjectile* SpawnedGrenade = nullptr;
	for (TActorIterator<AGASBlasterProjectile> It(Fixture.TestWorld); It; ++It)
	{
		SpawnedGrenade = *It;
		break;
	}
	TestNotNull(TEXT("Grenade projectile spawned"), SpawnedGrenade);
	if (SpawnedGrenade && Dummy && Dummy->GetAttributeSet())
	{
		SpawnedGrenade->SetActorLocation(Dummy->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f));
		const float DummyPoolBefore = Dummy->GetAttributeSet()->GetHealth() + Dummy->GetAttributeSet()->GetShield();
		SpawnedGrenade->TriggerExplosionNow();
		const float DummyPoolAfter = Dummy->GetAttributeSet()->GetHealth() + Dummy->GetAttributeSet()->GetShield();
		TestTrue(TEXT("Grenade explosion applied radial GAS damage to Dummy"), DummyPoolAfter < DummyPoolBefore);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASBlasterFFAMatchAndScoringTest,
	"StudyDemo.GASBlaster.FFAMatchEliminationAndScoring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGASBlasterFFAMatchAndScoringTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FScopedGASBlasterTestWorld Fixture;
	TestNotNull(TEXT("GameMode spawned"), Fixture.GameMode);
	TestNotNull(TEXT("GameState spawned"), Fixture.GameState);
	if (!Fixture.GameMode || !Fixture.GameState)
	{
		return false;
	}

	// 1. UnLua MatchConfig.lua loaded into GameMode (WarmupTime=4.0 vs C++ default 5.0)
	TestTrue(TEXT("UnLua WarmupTime = 4.0 applied"), FMath::IsNearlyEqual(Fixture.GameMode->WarmupTime, 4.0f, 0.01f));

	auto PlayerA = Fixture.SpawnTestPlayer(TEXT("Alpha"), FVector(-200.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
	auto PlayerB = Fixture.SpawnTestPlayer(TEXT("Bravo"), FVector(200.0f, 0.0f, 100.0f), FRotator(0.0f, 180.0f, 0.0f));
	if (!PlayerA.Char || !PlayerB.Char || !PlayerA.PS || !PlayerB.PS)
	{
		return false;
	}

	// Verify Warmup disables combat via GAS State.Disabled, then StartMatch enables combat
	TestTrue(TEXT("WaitingToStart applies State.Disabled"), PlayerA.PS->GetGASBlasterASC()->HasMatchingGameplayTag(GASBlasterTags::State_Disabled));
	Fixture.GameMode->StartMatch();
	TestFalse(TEXT("InProgress clears State.Disabled"), PlayerA.PS->GetGASBlasterASC()->HasMatchingGameplayTag(GASBlasterTags::State_Disabled));

	// 2. Test UnLua comeback bonus damage rule (+10% when attacker trails victim by >= 3 kills)
	PlayerB.PS->AddToScore(4.0f);
	const float ComebackDmg = Fixture.GameMode->CalculateDamage(PlayerA.PC, PlayerB.PC, 20.0f, false);
	TestTrue(TEXT("UnLua comeback bonus applied (20 -> 22)"), FMath::IsNearlyEqual(ComebackDmg, 22.0f, 0.05f));
	PlayerB.PS->ResetMatchStats();

	// 3. PlayerA eliminates PlayerB via GAS damage -> Score/Defeats/TopScoringPlayers/LeaderCrown/State.Dead
	UGASBlasterAbilitySystemComponent* ASCA = PlayerA.PS->GetGASBlasterASC();
	UGASBlasterAbilitySystemComponent* ASCB = PlayerB.PS->GetGASBlasterASC();

	ASCA->ApplySetByCallerGameplayEffectToTarget(
		ASCB,
		UGE_BlasterDamage::StaticClass(),
		GASBlasterTags::Data_Damage.GetTag(),
		150.0f,
		PlayerA.Char->GetEquippedWeapon());

	TestTrue(TEXT("PlayerB eliminated"), PlayerB.Char->IsEliminated());
	TestTrue(TEXT("State.Dead applied to PlayerB"), ASCB->HasMatchingGameplayTag(GASBlasterTags::State_Dead));
	TestFalse(TEXT("Dead PlayerB cannot activate Fire"), ASCB->TryActivateAbilityByTag(GASBlasterTags::Ability_Combat_Fire.GetTag()));
	TestEqual(TEXT("PlayerA scored 1 kill"), PlayerA.PS->GetKillsInt(), 1);
	TestEqual(TEXT("PlayerB recorded 1 defeat"), PlayerB.PS->GetDefeats(), 1);
	TestTrue(TEXT("PlayerA is in TopScoringPlayers"), Fixture.GameState->TopScoringPlayers.Contains(PlayerA.PS));
	TestTrue(TEXT("PlayerA gained FFA Leader Crown"), PlayerA.Char->HasLeaderCrown());

	// 4. Respawn PlayerB -> fresh pawn with Health=100 and State.Dead cleared
	Fixture.GameMode->RequestRespawn(PlayerB.Char, PlayerB.PC);
	AGASBlasterCharacter* RespawnedB = Cast<AGASBlasterCharacter>(PlayerB.PC->GetPawn());
	TestNotNull(TEXT("PlayerB respawned a new Character"), RespawnedB);
	if (RespawnedB)
	{
		TestFalse(TEXT("Respawned PlayerB is alive"), RespawnedB->IsEliminated());
		TestFalse(TEXT("State.Dead cleared after respawn"), ASCB->HasMatchingGameplayTag(GASBlasterTags::State_Dead));
		TestEqual(TEXT("Respawned PlayerB Health reset to 100"), PlayerB.PS->GetAttributeSet()->GetHealth(), 100.0f);

		// 5. Edge case: Self-elimination increments Defeats but does NOT award a kill score
		ASCB->ApplySetByCallerGameplayEffectToTarget(
			ASCB,
			UGE_BlasterDamage::StaticClass(),
			GASBlasterTags::Data_Damage.GetTag(),
			150.0f,
			RespawnedB);
		TestEqual(TEXT("Self-elim does NOT grant kill score"), PlayerB.PS->GetKillsInt(), 0);
		TestEqual(TEXT("Self-elim increments Defeats to 2"), PlayerB.PS->GetDefeats(), 2);
	}

	// 6. Cooldown match state triggers UnLua winner announcement formatting
	PlayerA.PC->OnMatchStateSet(GASBlasterMatchState::Cooldown);
	const FGASBlasterHUDViewData HudData = PlayerA.PC->BuildHUDViewData();
	TestTrue(TEXT("Cooldown announcement visible"), HudData.bShowCenterAnnouncement);
	TestTrue(TEXT("Cooldown announcement names Alpha as FFA CHAMPION"),
		HudData.CenterAnnouncement.Contains(TEXT("Alpha")) && HudData.CenterAnnouncement.Contains(TEXT("FFA CHAMPION")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASBlasterPickupsAndDummyTest,
	"StudyDemo.GASBlaster.PickupsAndTargetDummy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGASBlasterPickupsAndDummyTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FScopedGASBlasterTestWorld Fixture;
	auto Player = Fixture.SpawnTestPlayer(TEXT("Collector"), FVector(0.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
	if (!Player.Char || !Player.PS)
	{
		return false;
	}

	UGASBlasterAbilitySystemComponent* ASC = Player.PS->GetGASBlasterASC();
	UGASBlasterAttributeSet* Attrs = Player.PS->GetAttributeSet();

	// Damage player first so Health pickup is observable
	ASC->ApplySetByCallerGameplayEffectToTarget(ASC, UGE_BlasterDamage::StaticClass(), GASBlasterTags::Data_Damage.GetTag(), 50.0f, Player.Char);
	TestEqual(TEXT("Health dropped to 50"), Attrs->GetHealth(), 50.0f);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	auto SpawnAndCollect = [&](EGASBlasterPickupType Type)
	{
		AGASBlasterPickupSpawner* Spawner = Fixture.TestWorld->SpawnActor<AGASBlasterPickupSpawner>(
			AGASBlasterPickupSpawner::StaticClass(), FVector(200.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
		if (Spawner)
		{
			Spawner->PickupType = Type;
			if (AGASBlasterPickup* Existing = Spawner->GetSpawnedPickup())
			{
				Existing->ConfigurePickup(Type);
				return Existing->TryApplyToCharacter(Player.Char);
			}
		}
		return false;
	};

	TestTrue(TEXT("Health pickup applied"), SpawnAndCollect(EGASBlasterPickupType::Health));
	TestEqual(TEXT("Health restored 50 -> 90"), Attrs->GetHealth(), 90.0f);

	TestTrue(TEXT("Shield pickup applied"), SpawnAndCollect(EGASBlasterPickupType::Shield));
	TestEqual(TEXT("Shield restored 0 -> 50"), Attrs->GetShield(), 50.0f);

	TestTrue(TEXT("Speed pickup applied"), SpawnAndCollect(EGASBlasterPickupType::Speed));
	TestTrue(TEXT("State.Buff.Speed active"), ASC->HasMatchingGameplayTag(GASBlasterTags::State_Buff_Speed));

	TestTrue(TEXT("Jump pickup applied"), SpawnAndCollect(EGASBlasterPickupType::Jump));
	TestTrue(TEXT("State.Buff.Jump active"), ASC->HasMatchingGameplayTag(GASBlasterTags::State_Buff_Jump));

	const int32 AmmoBefore = Player.Char->GetCarriedAmmo();
	TestTrue(TEXT("Ammo pickup applied"), SpawnAndCollect(EGASBlasterPickupType::Ammo));
	TestEqual(TEXT("CarriedAmmo increased by 30"), Player.Char->GetCarriedAmmo(), AmmoBefore + 30);

	// Target Dummy elimination & respawn
	AGASBlasterTargetDummy* Dummy = Fixture.TestWorld->SpawnActor<AGASBlasterTargetDummy>(
		AGASBlasterTargetDummy::StaticClass(), FVector(300.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
	TestNotNull(TEXT("TargetDummy spawned"), Dummy);
	if (Dummy && Dummy->GetAbilitySystemComponent() && Dummy->GetAttributeSet())
	{
		TestEqual(TEXT("Dummy starts with 100 HP"), Dummy->GetAttributeSet()->GetHealth(), 100.0f);
		TestEqual(TEXT("Dummy starts with 50 Shield"), Dummy->GetAttributeSet()->GetShield(), 50.0f);

		ASC->ApplySetByCallerGameplayEffectToTarget(
			Dummy->GetAbilitySystemComponent(),
			UGE_BlasterDamage::StaticClass(),
			GASBlasterTags::Data_Damage.GetTag(),
			200.0f,
			Player.Char);
		TestTrue(TEXT("Dummy eliminated by 200 GAS damage"), Dummy->IsEliminated());

		Dummy->RespawnDummy();
		TestFalse(TEXT("Dummy alive after respawn"), Dummy->IsEliminated());
		TestEqual(TEXT("Dummy HP restored to 100"), Dummy->GetAttributeSet()->GetHealth(), 100.0f);
		TestEqual(TEXT("Dummy Shield restored to 50"), Dummy->GetAttributeSet()->GetShield(), 50.0f);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASBlasterGeneratedAssetsTest,
	"StudyDemo.GASBlaster.GeneratedMapAndInputAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGASBlasterGeneratedAssetsTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	// 1. Verify EnhancedInput IMC and key actions load cleanly
	UObject* IMC = StaticLoadObject(UObject::StaticClass(), nullptr, TEXT("/Game/GASBlaster/Input/IMC_GASBlaster.IMC_GASBlaster"));
	TestNotNull(TEXT("IMC_GASBlaster loads cleanly"), IMC);

	UObject* IAFire = StaticLoadObject(UObject::StaticClass(), nullptr, TEXT("/Game/GASBlaster/Input/IA_GASBlaster_Fire.IA_GASBlaster_Fire"));
	TestNotNull(TEXT("IA_GASBlaster_Fire loads cleanly"), IAFire);

	// 2. Verify generated FFA template map loads and has AGASBlasterGameMode + arena actors
	UPackage* MapPkg = LoadPackage(nullptr, TEXT("/Game/GASBlaster/Maps/L_GASBlaster_FFA"), LOAD_None);
	TestNotNull(TEXT("L_GASBlaster_FFA package loads"), MapPkg);
	UWorld* MapWorld = MapPkg ? UWorld::FindWorldInPackage(MapPkg) : nullptr;
	TestNotNull(TEXT("L_GASBlaster_FFA UWorld found"), MapWorld);
	if (!MapWorld)
	{
		return false;
	}

	TestNotNull(TEXT("WorldSettings exists"), MapWorld->GetWorldSettings());
	if (MapWorld->GetWorldSettings())
	{
		TestEqual(TEXT("DefaultGameMode is AGASBlasterGameMode"),
			MapWorld->GetWorldSettings()->DefaultGameMode.Get(),
			AGASBlasterGameMode::StaticClass());
	}

	int32 StartCount = 0;
	for (TActorIterator<APlayerStart> It(MapWorld); It; ++It) { ++StartCount; }
	TestTrue(TEXT("At least 4 FFA PlayerStarts present"), StartCount >= 4);

	int32 WeaponCount = 0;
	for (TActorIterator<AGASBlasterWeapon> It(MapWorld); It; ++It) { ++WeaponCount; }
	TestTrue(TEXT("At least 3 map weapon pickups present"), WeaponCount >= 3);

	int32 SpawnerCount = 0;
	for (TActorIterator<AGASBlasterPickupSpawner> It(MapWorld); It; ++It) { ++SpawnerCount; }
	TestTrue(TEXT("All 5 GAS pickup spawners present"), SpawnerCount >= 5);

	int32 DummyCount = 0;
	for (TActorIterator<AGASBlasterTargetDummy> It(MapWorld); It; ++It) { ++DummyCount; }
	TestTrue(TEXT("At least 2 GAS target dummies present"), DummyCount >= 2);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASBlasterTimersBuffStackingAndGrenadeFuseTest,
	"StudyDemo.GASBlaster.TimersBuffStackingAndGrenadeFuse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGASBlasterTimersBuffStackingAndGrenadeFuseTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FScopedGASBlasterTestWorld Fixture;
	if (Fixture.GameMode)
	{
		Fixture.GameMode->StartMatch();
	}

	auto AdvanceWorld = [&](float TotalSeconds, float Step = 0.1f)
	{
		float Remaining = TotalSeconds;
		while (Remaining > 0.0f)
		{
			const float Dt = FMath::Min(Step, Remaining);
			++GFrameCounter;
			Fixture.TestWorld->Tick(LEVELTICK_All, Dt);
			Remaining -= Dt;
		}
	};

	auto Thrower = Fixture.SpawnTestPlayer(TEXT("GreNadler"), FVector(0.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
	auto Victim = Fixture.SpawnTestPlayer(TEXT("TargetLeader"), FVector(600.0f, 0.0f, 100.0f), FRotator(0.0f, 180.0f, 0.0f));
	if (!Thrower.Char || !Thrower.PS || !Victim.Char || !Victim.PS)
	{
		return false;
	}

	UGASBlasterAbilitySystemComponent* ASC = Thrower.PS->GetGASBlasterASC();
	UGASBlasterAttributeSet* Attrs = Thrower.PS->GetAttributeSet();

	// 1. Speed Buff + Aim Slow modifier stacking & timed expiry (8s)
	ASC->ApplySimpleGameplayEffectToSelf(UGE_BlasterSpeedBuff::StaticClass(), Thrower.Char);
	TestTrue(TEXT("Speed buff gives 880 MoveSpeed"), FMath::IsNearlyEqual(Attrs->GetMoveSpeed(), 880.0f, 1.0f));

	Thrower.Char->AimButtonPressed();
	TestTrue(TEXT("Speed + Aim stacked MoveSpeed = (600+280)*0.6 = 528"), FMath::IsNearlyEqual(Attrs->GetMoveSpeed(), 528.0f, 2.0f));

	Thrower.Char->AimButtonReleased();
	TestTrue(TEXT("Releasing Aim restores SpeedBuff 880"), FMath::IsNearlyEqual(Attrs->GetMoveSpeed(), 880.0f, 1.0f));

	AdvanceWorld(8.3f);
	TestFalse(TEXT("Speed buff expired after 8s"), ASC->HasMatchingGameplayTag(GASBlasterTags::State_Buff_Speed));
	TestTrue(TEXT("MoveSpeed restored to 600 after SpeedBuff expiry"), FMath::IsNearlyEqual(Attrs->GetMoveSpeed(), 600.0f, 1.0f));

	// 2. Real 2.2s Grenade Fuse Timer (NO TriggerExplosionNow() bypass!) + Dummy splash damage
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGASBlasterTargetDummy* Dummy = Fixture.TestWorld->SpawnActor<AGASBlasterTargetDummy>(
		AGASBlasterTargetDummy::StaticClass(), FVector(1200.0f, 0.0f, 0.0f), FRotator::ZeroRotator, SpawnParams);
	TestNotNull(TEXT("Dummy spawned for real fuse test"), Dummy);

	Thrower.Char->GrenadeButtonPressed();
	AGASBlasterProjectile* Grenade1 = nullptr;
	for (TActorIterator<AGASBlasterProjectile> It(Fixture.TestWorld); It; ++It)
	{
		Grenade1 = *It;
		break;
	}
	TestNotNull(TEXT("Grenade1 spawned"), Grenade1);
	if (Grenade1 && Dummy && Dummy->GetAttributeSet())
	{
		TestTrue(TEXT("Grenade1 fuse timer was actually armed after SpawnActor + ConfigureProjectile"), Grenade1->IsFuseTimerActive());
		// Park grenade next to Dummy in the empty test world so it doesn't fall out of splash range while real 2.2s fuse counts down
		if (UProjectileMovementComponent* PM = Grenade1->FindComponentByClass<UProjectileMovementComponent>())
		{
			PM->ProjectileGravityScale = 0.0f;
			PM->StopMovementImmediately();
		}
		Grenade1->SetActorLocation(Dummy->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f));
		const float DummyPoolBefore = Dummy->GetAttributeSet()->GetHealth() + Dummy->GetAttributeSet()->GetShield();

		// Advance real world time past 2.2s fuse
		AdvanceWorld(2.5f);
		const float DummyPoolAfter = Dummy->GetAttributeSet()->GetHealth() + Dummy->GetAttributeSet()->GetShield();
		TestTrue(TEXT("Grenade1 exploded automatically via 2.2s fuse and damaged Dummy"), DummyPoolAfter < DummyPoolBefore);
	}

	// 3. Grenade 5.0s GAS Cooldown expires and allows throwing a second grenade
	TestTrue(TEXT("Grenade cooldown still active at ~2.5s"), ASC->HasMatchingGameplayTag(GASBlasterTags::Cooldown_Combat_Grenade));
	AdvanceWorld(2.8f); // Total ~5.3s since throw
	TestFalse(TEXT("Grenade cooldown expired after 5.0s"), ASC->HasMatchingGameplayTag(GASBlasterTags::Cooldown_Combat_Grenade));

	// 4. Post-mortem Grenade Kill + UnLua Comeback Damage Bonus on Explosives
	// At 55cm (cleanly outside 38cm+14cm collision): base splash = 72.47 dmg (Victim survives at 75 HP),
	// while UnLua +10% comeback bonus (Victim leads by 4 kills) deals 79.72 dmg -> lethal!
	Victim.PS->AddToScore(4.0f);
	Victim.PS->GetGASBlasterASC()->ApplySetByCallerGameplayEffectToTarget(
		Victim.PS->GetGASBlasterASC(), UGE_BlasterDamage::StaticClass(), GASBlasterTags::Data_Damage.GetTag(), 25.0f, Victim.Char);
	TestEqual(TEXT("Victim weakened to 75 HP"), Victim.PS->GetAttributeSet()->GetHealth(), 75.0f);

	Thrower.Char->GrenadeButtonPressed();
	AGASBlasterProjectile* Grenade2 = nullptr;
	for (TActorIterator<AGASBlasterProjectile> It(Fixture.TestWorld); It; ++It)
	{
		Grenade2 = *It;
		break;
	}
	TestNotNull(TEXT("Grenade2 spawned after cooldown expiry"), Grenade2);
	if (Grenade2)
	{
		if (UProjectileMovementComponent* PM = Grenade2->FindComponentByClass<UProjectileMovementComponent>())
		{
			PM->ProjectileGravityScale = 0.0f;
			PM->StopMovementImmediately();
		}
		Grenade2->SetActorLocation(Victim.Char->GetActorLocation() + FVector(55.0f, 0.0f, 0.0f));
		// Destroy Thrower's pawn BEFORE grenade explodes!
		Thrower.Char->Destroy();
		Thrower.Char = nullptr;

		AdvanceWorld(2.5f);
		TestTrue(TEXT("Post-mortem grenade eliminated Victim with UnLua comeback bonus"), Victim.Char->IsEliminated());
		TestEqual(TEXT("Thrower PlayerState still credited +1 kill post-mortem"), Thrower.PS->GetKillsInt(), 1);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASBlasterMultiplayerEdgeCasesTest,
	"StudyDemo.GASBlaster.MultiplayerEdgeCasesAndCombatSafety",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGASBlasterMultiplayerEdgeCasesTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FScopedGASBlasterTestWorld Fixture;
	if (Fixture.GameMode)
	{
		Fixture.GameMode->StartMatch();
	}

	auto AdvanceWorld = [&](float TotalSeconds, float Step = 0.05f)
	{
		float Remaining = TotalSeconds;
		while (Remaining > 0.0f)
		{
			const float Dt = FMath::Min(Step, Remaining);
			++GFrameCounter;
			Fixture.TestWorld->Tick(LEVELTICK_All, Dt);
			Remaining -= Dt;
		}
	};

	auto PlayerA = Fixture.SpawnTestPlayer(TEXT("Alpha"), FVector(-300.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
	auto PlayerB = Fixture.SpawnTestPlayer(TEXT("Bravo"), FVector(300.0f, 0.0f, 100.0f), FRotator(0.0f, 180.0f, 0.0f));
	if (!PlayerA.Char || !PlayerA.PS || !PlayerB.Char || !PlayerB.PS)
	{
		return false;
	}

	UGASBlasterAbilitySystemComponent* ASCA = PlayerA.PS->GetGASBlasterASC();
	UGASBlasterAbilitySystemComponent* ASCB = PlayerB.PS->GetGASBlasterASC();
	AGASBlasterWeapon* WeaponA = PlayerA.Char->GetEquippedWeapon();
	TestNotNull(TEXT("PlayerA has starter weapon"), WeaponA);
	if (!WeaponA)
	{
		return false;
	}

	// 1. Automatic fire holds & loops multiple shots, release cancels, and rapid re-tap is rate-limited by FireDelay
	PlayerA.Char->FireButtonPressed();
	TestEqual(TEXT("First auto shot consumed 1 round (30 -> 29)"), WeaponA->GetAmmo(), 29);
	AdvanceWorld(0.42f); // ~3 more ticks at 0.13s FireDelay
	const int32 AmmoAfterAutoBurst = WeaponA->GetAmmo();
	TestTrue(TEXT("Holding Fire fired multiple automatic rounds"), AmmoAfterAutoBurst <= 27);
	PlayerA.Char->FireButtonReleased();
	// Immediate tap within 0s should be rate-limited by CanFireNow()
	PlayerA.Char->FireButtonPressed();
	PlayerA.Char->FireButtonReleased();
	TestEqual(TEXT("Immediate tap blocked by FireDelay rate limit"), WeaponA->GetAmmo(), AmmoAfterAutoBurst);

	// 2. ASC Replicated AimHitTarget roundtrip
	const FVector TestAim(1234.0f, -567.0f, 89.0f);
	ASCA->SetLocalAndReplicatedAimHitTarget(TestAim);
	FVector ReadBack = FVector::ZeroVector;
	TestTrue(TEXT("ASC returns cached AimHitTarget"), ASCA->GetReplicatedAimHitTarget(ReadBack, 0.5f));
	TestTrue(TEXT("ASC AimHitTarget matches"), ReadBack.Equals(TestAim, 1.0f));

	// 3. Weapon Steal Prevention: PlayerB cannot steal PlayerA's already-equipped weapon
	AGASBlasterWeapon* OriginalWeaponB = PlayerB.Char->GetEquippedWeapon();
	PlayerB.Char->EquipWeapon(WeaponA);
	TestEqual(TEXT("PlayerB could not steal PlayerA's equipped weapon"), PlayerB.Char->GetEquippedWeapon(), OriginalWeaponB);
	TestEqual(TEXT("PlayerA still owns WeaponA"), WeaponA->GetOwner(), static_cast<AActor*>(PlayerA.Char));

	// 4. Weapon Swap mid-Reload cancels UGA_BlasterReload cleanly
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGASBlasterWeapon* Shotgun = Fixture.TestWorld->SpawnActor<AGASBlasterWeapon>(
		AGASBlasterWeapon::StaticClass(), FVector(-250.0f, 0.0f, 100.0f), FRotator::ZeroRotator, SpawnParams);
	Shotgun->InitializeWeaponType(EGASBlasterWeaponType::Shotgun, false);
	Shotgun->SpendRound(); // 6 -> 5 so we can verify swap does not refill Shotgun
	PlayerA.Char->EquipWeapon(Shotgun); // Goes to SecondaryWeapon
	PlayerA.Char->ReloadButtonPressed();
	TestTrue(TEXT("Reload started (State.Combat.Reloading active)"), ASCA->HasMatchingGameplayTag(GASBlasterTags::State_Combat_Reloading));
	PlayerA.Char->SwapWeapons();
	TestFalse(TEXT("SwapWeapons cancelled active Reload"), ASCA->HasMatchingGameplayTag(GASBlasterTags::State_Combat_Reloading));
	AdvanceWorld(1.5f);
	TestEqual(TEXT("Swapped Shotgun was NOT refilled by cancelled AR reload"), Shotgun->GetAmmo(), 5);

	// 5. Buffs cleared on Elimination + Leader Crown persists across Respawn + Leader Crown promotes on Logout
	ASCA->ApplySimpleGameplayEffectToSelf(UGE_BlasterSpeedBuff::StaticClass(), PlayerA.Char);
	TestTrue(TEXT("PlayerA has SpeedBuff before death"), ASCA->HasMatchingGameplayTag(GASBlasterTags::State_Buff_Speed));

	// Give Alpha 2 kills (Leader) and Bravo 1 kill (2nd place)
	ASCA->ApplySetByCallerGameplayEffectToTarget(ASCB, UGE_BlasterDamage::StaticClass(), GASBlasterTags::Data_Damage.GetTag(), 150.0f, WeaponA);
	Fixture.GameMode->RequestRespawn(PlayerB.Char, PlayerB.PC);
	PlayerB.Char = Cast<AGASBlasterCharacter>(PlayerB.PC->GetPawn());
	ASCA->ApplySetByCallerGameplayEffectToTarget(ASCB, UGE_BlasterDamage::StaticClass(), GASBlasterTags::Data_Damage.GetTag(), 150.0f, WeaponA);
	Fixture.GameMode->RequestRespawn(PlayerB.Char, PlayerB.PC);
	PlayerB.Char = Cast<AGASBlasterCharacter>(PlayerB.PC->GetPawn());

	TestTrue(TEXT("Alpha has Leader Crown"), PlayerA.Char->HasLeaderCrown());

	// Alpha switches to 1P -> CrownMesh should hide from owner
	PlayerA.Char->SwitchViewMode(EGASBlasterViewMode::FirstPerson);
	TestEqual(TEXT("Alpha in 1P mode"), PlayerA.Char->GetViewMode(), EGASBlasterViewMode::FirstPerson);

	// Bravo eliminates Alpha (Alpha=2 kills, Bravo=1 kill -> Alpha STILL leader!)
	ASCB->ApplySetByCallerGameplayEffectToTarget(ASCA, UGE_BlasterDamage::StaticClass(), GASBlasterTags::Data_Damage.GetTag(), 150.0f, PlayerB.Char);
	TestFalse(TEXT("SpeedBuff cleared on Alpha elimination"), ASCA->HasMatchingGameplayTag(GASBlasterTags::State_Buff_Speed));

	Fixture.GameMode->RequestRespawn(PlayerA.Char, PlayerA.PC);
	PlayerA.Char = Cast<AGASBlasterCharacter>(PlayerA.PC->GetPawn());
	TestNotNull(TEXT("Alpha respawned"), PlayerA.Char);
	if (PlayerA.Char)
	{
		TestTrue(TEXT("Alpha retained Leader Crown after respawn"), PlayerA.Char->HasLeaderCrown());
	}

	// Alpha logs out -> Bravo (1 kill) should be promoted to Leader AND receive Leader Crown!
	Fixture.GameMode->Logout(PlayerA.PC);
	TestTrue(TEXT("Bravo promoted to TopScoringPlayers after Alpha Logout"), Fixture.GameState->TopScoringPlayers.Contains(PlayerB.PS));
	TestTrue(TEXT("Bravo gained Leader Crown after Alpha Logout"), PlayerB.Char && PlayerB.Char->HasLeaderCrown());

	// 6. Cooldown applies replicated UGE_BlasterDisabled GE (State.Disabled)
	PlayerB.PC->OnMatchStateSet(GASBlasterMatchState::Cooldown);
	TestTrue(TEXT("State.Disabled active via replicated GE during Cooldown"), ASCB->HasMatchingGameplayTag(GASBlasterTags::State_Disabled));
	TestTrue(TEXT("Character reports IsGameplayDisabled() == true"), PlayerB.Char->IsGameplayDisabled());

	return true;
}

// ============================================================================
// Test 8: Lyra-Style CommonUI 3-Widget Layer Routing & Pause Menu
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASBlasterCommonUITest,
	"StudyDemo.GASBlaster.CommonUILayerRoutingAndPauseMenu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGASBlasterCommonUITest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FScopedGASBlasterTestWorld Fixture;
	if (!TestNotNull(TEXT("Test world created"), Fixture.TestWorld))
	{
		return false;
	}
	if (Fixture.GameMode)
	{
		Fixture.GameMode->StartMatch();
	}

	auto Player = Fixture.SpawnTestPlayer(TEXT("CommonUIPlayer"), FVector(0.0f, 0.0f, 120.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("PlayerController spawned"), Player.PC))
	{
		return false;
	}

	// 1. Initialize CommonUI PrimaryLayout & verify Game/Menu stacks
	Player.PC->InitializeCommonUI();
	UGASBlasterPrimaryLayout* PrimaryLayout = Player.PC->GetPrimaryLayout();
	UGASBlasterHUDLayout* HUDLayout = Player.PC->GetActiveHUDLayout();
	TestNotNull(TEXT("PrimaryLayout constructed"), PrimaryLayout);
	TestNotNull(TEXT("HUDLayout pushed onto UI.Layer.Game"), HUDLayout);
	if (!PrimaryLayout || !HUDLayout)
	{
		return false;
	}

	TestNotNull(TEXT("UI.Layer.Game stack registered"), PrimaryLayout->GetLayerWidget(GASBlasterTags::UI_Layer_Game.GetTag()));
	TestNotNull(TEXT("UI.Layer.Menu stack registered"), PrimaryLayout->GetLayerWidget(GASBlasterTags::UI_Layer_Menu.GetTag()));
	TestEqual(TEXT("Active widget in UI.Layer.Game is HUDLayout"),
		PrimaryLayout->GetActiveWidgetInLayer(GASBlasterTags::UI_Layer_Game.GetTag()),
		static_cast<UCommonActivatableWidget*>(HUDLayout));
	TestFalse(TEXT("PauseMenu initially closed"), Player.PC->IsPauseMenuOpen());

	// 2. Verify HUDLayout DesiredInputConfig is Game mode & receives live ViewData
	const TOptional<FUIInputConfig> HudInputCfg = HUDLayout->GetDesiredInputConfig();
	TestTrue(TEXT("HUDLayout provides FUIInputConfig"), HudInputCfg.IsSet());
	if (HudInputCfg.IsSet())
	{
		TestEqual(TEXT("HUDLayout input mode is Game"), HudInputCfg->GetInputMode(), ECommonInputMode::Game);
		TestEqual(TEXT("HUDLayout captures mouse permanently"), HudInputCfg->GetMouseCaptureMode(), EMouseCaptureMode::CapturePermanently);
	}

	Player.PC->RefreshHUDFromPlayerState();
	TestTrue(TEXT("HUDLayout cached valid weapon name"), !HUDLayout->GetCachedViewData().WeaponName.IsEmpty());

	// 3. TogglePauseMenu pushes UGASBlasterPauseMenu onto UI.Layer.Menu with Menu InputConfig
	Player.PC->TogglePauseMenu();
	TestTrue(TEXT("PauseMenu is now open"), Player.PC->IsPauseMenuOpen());

	UGASBlasterPauseMenu* PauseMenu = Cast<UGASBlasterPauseMenu>(PrimaryLayout->GetActiveWidgetInLayer(GASBlasterTags::UI_Layer_Menu.GetTag()));
	TestNotNull(TEXT("Active widget in UI.Layer.Menu is PauseMenu"), PauseMenu);
	if (PauseMenu)
	{
		const TOptional<FUIInputConfig> MenuInputCfg = PauseMenu->GetDesiredInputConfig();
		TestTrue(TEXT("PauseMenu provides FUIInputConfig"), MenuInputCfg.IsSet());
		if (MenuInputCfg.IsSet())
		{
			TestEqual(TEXT("PauseMenu input mode is Menu"), MenuInputCfg->GetInputMode(), ECommonInputMode::Menu);
			TestTrue(TEXT("PauseMenu ignores move input"), MenuInputCfg->bIgnoreMoveInput);
			TestTrue(TEXT("PauseMenu ignores look input"), MenuInputCfg->bIgnoreLookInput);
		}

		UWidget* FocusTarget = PauseMenu->GetDesiredFocusTarget();
		TestNotNull(TEXT("PauseMenu returns DesiredFocusTarget"), FocusTarget);
		TestTrue(TEXT("DesiredFocusTarget is a UCommonButtonBase"), FocusTarget && FocusTarget->IsA<UCommonButtonBase>());
	}

	// Verify UnLua callback updated status text when Menu opened
	if (IUnLuaModule::Get().IsActive())
	{
		TestTrue(TEXT("UnLua received OnLuaPauseMenuToggled(true)"),
			Player.PC->BuildHUDViewData().LuaStatusText.Contains(TEXT("UI.Layer.Menu")));
	}

	// 4. TogglePauseMenu again deactivates & pops Menu, restoring UI.Layer.Game intact
	Player.PC->TogglePauseMenu();
	TestFalse(TEXT("PauseMenu closed after second toggle"), Player.PC->IsPauseMenuOpen());
	TestEqual(TEXT("UI.Layer.Game still hosts HUDLayout after Menu closes"),
		PrimaryLayout->GetActiveWidgetInLayer(GASBlasterTags::UI_Layer_Game.GetTag()),
		static_cast<UCommonActivatableWidget*>(HUDLayout));

	if (IUnLuaModule::Get().IsActive())
	{
		TestTrue(TEXT("UnLua received OnLuaPauseMenuToggled(false)"),
			Player.PC->BuildHUDViewData().LuaStatusText.Contains(TEXT("UI.Layer.Game")));
	}

	return true;
}

#endif
