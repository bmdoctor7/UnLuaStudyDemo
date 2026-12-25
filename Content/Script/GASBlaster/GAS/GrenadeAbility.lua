-- UnLua module bound to UGA_BlasterThrowGrenade (GAS Ability + UnLua)

local WeaponConfig = require("GASBlaster.Config.WeaponConfig")

local M = UnLua.Class()

function M:GetLuaGrenadeDamage()
    return (WeaponConfig.Grenade and WeaponConfig.Grenade.Damage) or 80.0
end

function M:GetLuaGrenadeSplashRadius()
    return (WeaponConfig.Grenade and WeaponConfig.Grenade.SplashRadius) or 380.0
end

function M:GetLuaGrenadeThrowSpeed()
    return (WeaponConfig.Grenade and WeaponConfig.Grenade.ThrowSpeed) or 1380.0
end

function M:OnLuaAbilityActivated()
    local Avatar = self:GetAvatarActorFromActorInfo()
    if Avatar and Avatar.GetController then
        local Controller = Avatar:GetController()
        if Controller and Controller.SetLuaStatusText then
            Controller:SetLuaStatusText("UnLua GAS: Grenade thrown! (5s GAS Cooldown)")
        end
    end
end

function M:OnLuaAbilityEnded(bWasCancelled)
end

return M
