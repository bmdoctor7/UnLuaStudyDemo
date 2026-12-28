-- UnLua module bound to AGASBlasterPlayerController (HUD Formatting & Telemetry)

local M = UnLua.Class()

function M:FormatLuaMatchBanner(StateName, SecondsLeft)
    if StateName == "WaitingToStart" then
        return "FFA DEATHMATCH (UnLua + GAS)  |  WARMUP"
    elseif StateName == "InProgress" then
        return "FFA DEATHMATCH (UnLua + GAS)  |  FREE FOR ALL"
    elseif StateName == "Cooldown" then
        return "FFA DEATHMATCH (UnLua + GAS)  |  MATCH OVER"
    end
    return string.format("FFA DEATHMATCH  |  %s", tostring(StateName))
end

function M:FormatLuaCooldownSummary(LeaderNames, TopKills)
    if (TopKills or 0) <= 0 then
        return "MATCH COMPLETE!\nNo eliminations scored.\nNext FFA round starting soon..."
    end
    return string.format("MATCH COMPLETE!\nFFA CHAMPION: %s (%d Kills)\nNext round starting soon...", tostring(LeaderNames), TopKills or 0)
end

function M:OnLuaKillFeedReceived(AnnouncementText)
    self:SetLuaStatusText("KillFeed (Lua): " .. tostring(AnnouncementText))
end

function M:OnLuaHitConfirmedNotification(TargetName, FinalDamage, bHeadshot)
    if bHeadshot then
        self:SetLuaStatusText(string.format("UnLua GAS Hit: HEADSHOT! %.0f dmg -> %s", FinalDamage or 0, tostring(TargetName)))
    else
        self:SetLuaStatusText(string.format("UnLua GAS Hit: %.0f dmg -> %s", FinalDamage or 0, tostring(TargetName)))
    end
end

function M:OnLuaPauseMenuToggled(bIsOpen)
    if bIsOpen then
        self:SetLuaStatusText("CommonUI: UI.Layer.Menu Activated (Game Input Suspended)")
    else
        self:SetLuaStatusText("CommonUI: UI.Layer.Game Restored")
    end
end

return M
