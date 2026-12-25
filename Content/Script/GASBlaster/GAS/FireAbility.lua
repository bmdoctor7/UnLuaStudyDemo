-- UnLua module bound to UGA_BlasterFire (GAS Ability + UnLua)

local M = UnLua.Class()

function M:OnLuaAbilityActivated()
    self._ShotCount = (self._ShotCount or 0) + 1
end

function M:GetLuaDamageMultiplier(bIsHeadshot, WeaponHeadshotMult)
    if bIsHeadshot then
        return WeaponHeadshotMult or 2.0
    end
    return 1.0
end

function M:OnLuaHitConfirmed(HitActor, FinalDamage, bIsHeadshot)
    local Avatar = self:GetAvatarActorFromActorInfo()
    if Avatar and Avatar.GetController then
        local Controller = Avatar:GetController()
        if Controller and Controller.SetLuaStatusText then
            local TargetName = HitActor and HitActor:GetName() or "Target"
            if bIsHeadshot then
                Controller:SetLuaStatusText(string.format("UnLua GAS Hit: HEADSHOT! %.0f dmg -> %s", FinalDamage, TargetName))
            else
                Controller:SetLuaStatusText(string.format("UnLua GAS Hit: %.0f dmg -> %s", FinalDamage, TargetName))
            end
        end
    end
end

function M:OnLuaAbilityEnded(bWasCancelled)
end

return M
