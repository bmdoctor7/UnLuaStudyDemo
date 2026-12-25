-- UnLua module bound to UGA_BlasterAim (GAS Ability + UnLua)

local M = UnLua.Class()

function M:OnLuaAbilityActivated()
    local Avatar = self:GetAvatarActorFromActorInfo()
    if Avatar and Avatar.GetController then
        local Controller = Avatar:GetController()
        if Controller and Controller.SetLuaStatusText then
            Controller:SetLuaStatusText("UnLua GAS: Aiming (MoveSpeed x0.6)")
        end
    end
end

function M:OnLuaAbilityEnded(bWasCancelled)
    local Avatar = self:GetAvatarActorFromActorInfo()
    if Avatar and Avatar.GetController then
        local Controller = Avatar:GetController()
        if Controller and Controller.SetLuaStatusText then
            Controller:SetLuaStatusText("UnLua GAS: Aim Released")
        end
    end
end

return M
