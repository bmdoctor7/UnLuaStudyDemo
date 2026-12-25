-- UnLua module bound to AGASBlasterGameMode (FFA Rules & Telemetry)

local MatchConfig = require("GASBlaster.Config.MatchConfig")

local M = UnLua.Class()

function M:GetLuaMatchConfig()
    local Cfg = UE.FGASBlasterMatchConfig()
    Cfg.WarmupTime = MatchConfig.WarmupTime
    Cfg.MatchTime = MatchConfig.MatchTime
    Cfg.CooldownTime = MatchConfig.CooldownTime
    Cfg.RespawnDelay = MatchConfig.RespawnDelay
    Cfg.bFromLua = true
    return Cfg
end

function M:GetLuaCalculatedDamage(BaseDamage, bHeadshot, AttackerKills, VictimKills)
    local FinalDamage = BaseDamage
    if MatchConfig.EnableComebackBonus then
        local Diff = (VictimKills or 0) - (AttackerKills or 0)
        if Diff >= MatchConfig.ComebackKillDiff then
            FinalDamage = FinalDamage * MatchConfig.ComebackDamageBonus
        end
    end
    return FinalDamage
end

function M:OnLuaMatchStateChanged(NewStateName)
    self._LastMatchState = NewStateName
    print(string.format("[GASBlaster][Lua][GameMode] MatchState -> %s", tostring(NewStateName)))
end

function M:FormatLuaElimAnnouncement(AttackerName, VictimName, WeaponName, bHeadshot)
    if AttackerName == VictimName then
        return string.format("%s self-eliminated", tostring(VictimName))
    end
    if bHeadshot then
        return string.format("%s [%s *HEADSHOT*] -> %s", tostring(AttackerName), tostring(WeaponName), tostring(VictimName))
    end
    return string.format("%s [%s] -> %s", tostring(AttackerName), tostring(WeaponName), tostring(VictimName))
end

return M
