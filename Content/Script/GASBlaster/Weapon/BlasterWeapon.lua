-- UnLua module bound to AGASBlasterWeapon

local WeaponConfig = require("GASBlaster.Config.WeaponConfig")

local M = UnLua.Class()

function M:GetLuaWeaponSpec(InType)
    local TypeIndex = tonumber(InType) or 0
    local Cfg = WeaponConfig.Weapons[TypeIndex] or WeaponConfig.Weapons[0]

    local Spec = UE.FGASBlasterWeaponSpec()
    Spec.DisplayName = Cfg.DisplayName
    Spec.FireType = Cfg.FireType
    Spec.Damage = Cfg.Damage
    Spec.HeadshotMultiplier = Cfg.HeadshotMultiplier
    Spec.FireDelay = Cfg.FireDelay
    Spec.MagCapacity = Cfg.MagCapacity
    Spec.DefaultCarriedAmmo = Cfg.DefaultCarriedAmmo
    Spec.bAutomatic = Cfg.bAutomatic
    Spec.bUseScatter = Cfg.bUseScatter
    Spec.ScatterSphereRadius = Cfg.ScatterSphereRadius
    Spec.PelletCount = Cfg.PelletCount
    Spec.ZoomedFOV = Cfg.ZoomedFOV
    Spec.ProjectileSpeed = Cfg.ProjectileSpeed
    Spec.SplashRadius = Cfg.SplashRadius
    Spec.AccentColor = UE.FLinearColor(Cfg.Color[1], Cfg.Color[2], Cfg.Color[3], Cfg.Color[4])
    Spec.bFromLua = true
    return Spec
end

function M:OnLuaWeaponFired(RemainingAmmo)
    self._ShotsFired = (self._ShotsFired or 0) + 1
end

return M
