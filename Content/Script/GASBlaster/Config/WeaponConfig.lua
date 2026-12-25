-- Hot-reloadable Weapon, Reload & Grenade Balance Config for GASBlaster (UnLua)

local WeaponConfig = {
    ReloadDuration = 1.25,

    Grenade = {
        Damage = 80.0,
        SplashRadius = 380.0,
        ThrowSpeed = 1380.0,
    },

    Weapons = {
        -- 0: AssaultRifle
        [0] = {
            DisplayName = "Assault Rifle (AR-59)",
            FireType = 0, -- HitScan
            Damage = 20.0,
            HeadshotMultiplier = 2.0,
            FireDelay = 0.13,
            MagCapacity = 30,
            DefaultCarriedAmmo = 90,
            bAutomatic = true,
            bUseScatter = false,
            ScatterSphereRadius = 45.0,
            PelletCount = 1,
            ZoomedFOV = 52.0,
            ProjectileSpeed = 2400.0,
            SplashRadius = 0.0,
            Color = { 0.15, 0.85, 0.98, 1.0 },
        },
        -- 1: PlasmaLauncher
        [1] = {
            DisplayName = "Plasma Launcher (PL-X)",
            FireType = 1, -- Projectile
            Damage = 68.0,
            HeadshotMultiplier = 1.0,
            FireDelay = 0.85,
            MagCapacity = 4,
            DefaultCarriedAmmo = 12,
            bAutomatic = false,
            bUseScatter = false,
            ScatterSphereRadius = 0.0,
            PelletCount = 1,
            ZoomedFOV = 60.0,
            ProjectileSpeed = 2250.0,
            SplashRadius = 350.0,
            Color = { 1.0, 0.45, 0.10, 1.0 },
        },
        -- 2: Shotgun
        [2] = {
            DisplayName = "Scatter Shotgun (SG-6)",
            FireType = 2, -- Shotgun
            Damage = 15.0,
            HeadshotMultiplier = 1.75,
            FireDelay = 0.65,
            MagCapacity = 6,
            DefaultCarriedAmmo = 24,
            bAutomatic = false,
            bUseScatter = true,
            ScatterSphereRadius = 92.0,
            PelletCount = 6,
            ZoomedFOV = 65.0,
            ProjectileSpeed = 2400.0,
            SplashRadius = 0.0,
            Color = { 0.96, 0.22, 0.32, 1.0 },
        },
    },
}

return WeaponConfig
