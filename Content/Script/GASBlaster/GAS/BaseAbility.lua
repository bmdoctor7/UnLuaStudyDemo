-- Base UnLua module for UGASBlasterGameplayAbility

local M = UnLua.Class()

function M:OnLuaAbilityActivated()
    self._ActivationCount = (self._ActivationCount or 0) + 1
end

function M:OnLuaAbilityEnded(bWasCancelled)
end

return M
