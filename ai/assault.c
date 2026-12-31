// Server mission requires Expansion AI.
class DSGAssaultOptions
{
    int minimumDefenders = 4;
    int additionalPlayerAttackerPercentage = 50;
    float accuracyMin;
    float accuracyMax;

    bool Valid()
    {
        return accuracyMin >= 0 && accuracyMax <= 1 && accuracyMin <= accuracyMax;
    }
}

class DSGAssaultProfile
{
    ref DSGWaveSettings ai = new DSGWaveSettings;
    int attackDelaySeconds = 30;

    bool Valid()
    {
        return ai && ai.Valid() && attackDelaySeconds >= 0 && attackDelaySeconds <= 600;
    }
}

class DSGAssaultMission : DSGMissionBase
{
    ref DSGAssaultOptions settings;
    ref DSGAssaultProfile profileSettings;
    ref array<eAIBase> bots = new array<eAIBase>;
    int waveAt;
    int waveIndex;
    int nextLane;

    bool LoadProfile()
    {
        string path = "$profile:DSG-Compound-Assault.json";
        string reason;
        profileSettings = new DSGAssaultProfile;
        if (!FileExist(path))
        {
            if (!JsonFileLoader<DSGAssaultProfile>.SaveFile(path, profileSettings, reason))
            {
                Error("[DSG.AI] Cannot create " + path + " " + reason);
                return false;
            }
        }
        else if (!JsonFileLoader<DSGAssaultProfile>.LoadFile(path, profileSettings, reason) || !profileSettings || !profileSettings.Valid())
        {
            Error("[DSG.AI] Invalid " + path + " Check ai limits and attackDelaySeconds. " + reason);
            return false;
        }
        m_Clock.attackDelaySeconds = profileSettings.attackDelaySeconds;
        return true;
    }

    override void OnInit()
    {
        super.OnInit();
        if (!m_Operational)
            return;
        string reason;
        settings = new DSGAssaultOptions;
        if (!JsonFileLoader<DSGAssaultOptions>.LoadFile("$mission:ai-assault.json", settings, reason) || !settings || !settings.Valid() || !m_Clock.ConfigureTeams(settings.minimumDefenders, settings.additionalPlayerAttackerPercentage))
        {
            m_Operational = false;
            Error("[DSG.AI] Invalid ai-assault.json " + reason);
            return;
        }
        if (!LoadProfile())
        {
            m_Operational = false;
            return;
        }
        if (!profileSettings.ai.enable)
            Print("[DSG.AI] Waves disabled");
        Print("[DSG.AI] Ready");
    }

    override string UserKey(PlayerBase player)
    {
        if (player && player.Expansion_IsAI())
            return "";
        return super.UserKey(player);
    }

    override void Begin(array<DSGSeat> ready)
    {
        super.Begin(ready);
        if (!m_Operational)
            return;
        waveAt = m_Clock.start;
        waveIndex = 0;
        nextLane = 0;
        Print("[DSG.AI] Humans assigned " + ready.Count().ToString());
    }

    override void Deploy(DSGSeat seat, bool defence)
    {
        super.Deploy(seat, defence);
        if (!m_Operational)
            return;
        // Expansion factions belong to groups. Never switch other members' teams.
        eAIGroup group = seat.body.GetGroup();
        if (!group || group.Count() > 1)
        {
            group = eAIGroup.CreateGroup();
            seat.body.SetGroup(group);
        }
        if (defence)
            group.SetFaction(new eAIFactionWest());
        else
            group.SetFaction(new eAIFactionEast());
        Print("[DSG.AI] Deployment position " + seat.body.GetPosition().ToString());
    }

    void RemoveBots()
    {
        foreach (eAIBase unit : bots)
        {
            if (unit)
                GetGame().ObjectDelete(unit);
        }
        bots.Clear();
    }

    eAIGroup JoinRoute(eAIBase bot, eAIGroup group, DSGRoute route, bool brawler)
    {
        if (group)
            bot.SetGroup(group);
        else
        {
            group = bot.GetGroup();
            if (brawler)
                group.SetFaction(new eAIFactionBrawlers());
            else
                group.SetFaction(new eAIFactionEast());
            foreach (array<float> point : route.points)
                group.AddWaypoint(m_Arena.Ground(point[0], point[1]));
            group.SetWaypointBehaviour(eAIWaypointBehavior.ONCE);
        }
        return group;
    }

    override bool Occupied(vector point)
    {
        foreach (eAIBase bot : bots)
        {
            if (bot && bot.IsAlive() && vector.Distance(point, bot.GetPosition()) < 1)
                return true;
        }
        return super.Occupied(point);
    }

    void Wave()
    {
        for (int i = bots.Count() - 1; i >= 0; i--)
        {
            if (bots[i] && bots[i].IsAlive())
                continue;
            if (bots[i])
                GetGame().ObjectDelete(bots[i]);
            bots.RemoveOrdered(i);
        }
        int count = profileSettings.ai.WaveSize(waveIndex, bots.Count());
        waveIndex++;
        int lanes = m_Arena.routes.Count();
        int spawned = 0;
        // Search one extra row beyond a full wave. Skip blocked places
        // instead of stacking units or carrying a backlog into the next wave.
        int laneSlots = (profileSettings.ai.maxWave + lanes - 1) / lanes + 4;
        // Start the next uneven wave where this one left off.
        for (int offset = 0; offset < lanes && offset < count; offset++)
        {
            int lane = (nextLane + offset) % lanes;
            DSGRoute route = m_Arena.routes[lane];
            array<float> origin = m_Arena.RouteStart(lane);
            eAIGroup squad = null;
            eAIGroup brawlers = null;
            int assigned = 0;
            for (int n = 0; n < laneSlots && offset + assigned * lanes < count; n++)
            {
                int row = n / 4;
                int column = n % 4;
                vector pos = m_Arena.Ground(origin[0] + 1.2 * column, origin[1] - 2 * row);
                if (Occupied(pos))
                    continue;
                eAIBase bot = eAIBase.Cast(GetGame().CreateObject(eAISurvivor.GetQuasiRandom(), pos));
                bots.Insert(bot);
                DSGKit kit = m_Rules.Choose(false, m_Draw, true);
                if (!bot || !kit || !kit.Issue(bot))
                {
                    RemoveBots();
                    m_Operational = false;
                    Error("[DSG.AI] Spawn or equipment failed at " + route.gate);
                    return;
                }
                bot.SetPosition(pos);
                bot.eAI_SetLootingBehavior(eAILootingBehavior.NONE);
                if (assigned % 4 == 0)
                {
                    squad = null;
                    brawlers = null;
                }
                // Factions apply to the entire group. Keep runners off the gun squad's pace.
                if (kit.brawler)
                {
                    brawlers = JoinRoute(bot, brawlers, route, true);
                    bot.SetMovementSpeedLimits(3, 3);
                }
                else
                {
                    squad = JoinRoute(bot, squad, route, false);
                    bot.SetMovementSpeedLimits(2, 3);
                    bot.eAI_SetAccuracy(settings.accuracyMin, settings.accuracyMax);
                    bot.eAI_SetUnlimitedReload(eAITargetType.ALL);
                }
                assigned++;
                spawned++;
            }
        }
        nextLane = (nextLane + count) % lanes;
        Print(string.Format("[DSG.AI] Spawned %1 wave=%2 active=%3", spawned, waveIndex, bots.Count()));
    }

    override void UpdateWaves(int now)
    {
        if (m_Clock.phase != 2)
        {
            if (bots.Count())
                RemoveBots();
            return;
        }
        if (profileSettings.ai.enable && now >= waveAt && now < m_Clock.until)
        {
            Wave();
            waveAt = m_Clock.NextAIWave(now, profileSettings.ai.intervalSeconds * 1000);
        }
    }
}
