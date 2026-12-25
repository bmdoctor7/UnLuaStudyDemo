-- UnLua module bound to UGA_BlasterReload (GAS Ability + UnLua)

local WeaponConfig = require("GASBlaster.Config.WeaponConfig")

local M = UnLua.Class()

function M:GetLuaReloadDuration()
    return WeaponConfig.ReloadDuration or 1.25
end

function M:OnLuaAbilityActivated()
    local Avatar = self:GetAvatarActorFromActorInfo()
    if Avatar and Avatar.GetController then
        local Controller = Avatar:GetController()
        if Controller and Controller.SetLuaStatusText then
            Controller:SetLuaStatusText("UnLua GAS: Reloading weapon...")
        end
    end
end

function M:OnLuaAbilityEnded(bWasCancelled)
    local Avatar = self:GetAvatarActorFromActorInfo()
    if Avatar and Avatar.GetController then
        local Controller = Avatar:GetController()
        if Controller and Controller.SetLuaStatusText then
            if bWasCancelled then
                Controller:SetLuaStatusText("UnLua GAS: Reload cancelled")
            else
                Controller:SetLuaStatusText("UnLua GAS: Reload complete!")
            end
        end
    end
end

return M
