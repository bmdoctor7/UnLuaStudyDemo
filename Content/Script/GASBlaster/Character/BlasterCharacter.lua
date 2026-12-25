-- UnLua module bound to AGASBlasterCharacter

local M = UnLua.Class()

local function PushControllerLuaStatus(Char, Msg)
    if not Char then
        return
    end
    local Controller = Char:GetController()
    if Controller and Controller.SetLuaStatusText then
        Controller:SetLuaStatusText(Msg)
    end
end

function M:OnLuaCharacterReady()
    self._LuaInitialized = true
    PushControllerLuaStatus(self, "UnLua + GAS: Character Ready")
end

function M:OnLuaAttributeChanged(AttrName, NewValue, OldValue)
    if AttrName == "MoveSpeed" and NewValue > OldValue + 50.0 then
        PushControllerLuaStatus(self, string.format("UnLua + GAS: Speed Buff Active (%.0f)", NewValue))
    elseif AttrName == "JumpZVelocity" and NewValue > OldValue + 50.0 then
        PushControllerLuaStatus(self, string.format("UnLua + GAS: Jump Buff Active (%.0f)", NewValue))
    elseif AttrName == "Shield" and NewValue > OldValue then
        PushControllerLuaStatus(self, string.format("UnLua + GAS: Shield +%.0f (Now %.0f)", NewValue - OldValue, NewValue))
    elseif AttrName == "Health" and NewValue > OldValue then
        PushControllerLuaStatus(self, string.format("UnLua + GAS: Healed +%.0f (HP %.0f)", NewValue - OldValue, NewValue))
    end
end

function M:OnLuaWeaponEquipped(WeaponDisplayName, Ammo, MagCapacity)
    PushControllerLuaStatus(self, string.format("UnLua + GAS: Equipped %s (%d/%d)", tostring(WeaponDisplayName), Ammo, MagCapacity))
end

function M:OnLuaLeaderStateChanged(bIsLeader)
    if bIsLeader then
        PushControllerLuaStatus(self, "UnLua + GAS: You gained the FFA Lead Crown!")
    else
        PushControllerLuaStatus(self, "UnLua + GAS: You lost the FFA Lead")
    end
end

return M
