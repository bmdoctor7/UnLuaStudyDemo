-- Hot-reloadable Free-For-All (FFA) Match & Combat Rules Config
-- Edit values here and hot-reload UnLua without recompiling C++.

local MatchConfig = {
    WarmupTime = 4.0,
    MatchTime = 180.0,
    CooldownTime = 10.0,
    RespawnDelay = 3.0,

    -- Optional FFA rule: slight comeback bonus (+10%) when attacker trails victim by >= 3 kills
    EnableComebackBonus = true,
    ComebackKillDiff = 3,
    ComebackDamageBonus = 1.10,
}

return MatchConfig
