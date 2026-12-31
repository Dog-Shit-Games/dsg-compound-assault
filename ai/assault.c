// Server mission requires Expansion AI.
class DSGAssaultOptions
{
    int minimumDefenders = 4;
    int additionalPlayerAttackerPercentage = 50;
    int groupSize;
    float accuracyMin;
    float accuracyMax;

    bool Valid()
    {
        return groupSize >= 1 && groupSize <= 4 && accuracyMin >= 0 && accuracyMax <= 1 && accuracyMin <= accuracyMax;
    }
}

class DSGAssaultMission : DSGMissionBase
{
    ref DSGAssaultOptions settings;
    ref array<eAIBase> bots = new array<eAIBase>;
    int waveAt;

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
        Print("[DSG.AI] Humans assigned " + ready.Count().ToString());
    }

    override vector DeploymentPoint(float x, float z, bool defence)
    {
        // Leave room for bot lines on routes sharing a human spawn.
        if (!defence)
            z += 6;
        return super.DeploymentPoint(x, z, defence);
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

    void Wave()
    {
        if (!bots.Count())
            bots.Resize(m_Arena.routes.Count() * settings.groupSize);
        int spawned;
        foreach (int lane, DSGRoute route : m_Arena.routes)
        {
            // Only group replacements with units starting from the same spawn this wave.
            eAIGroup squad = null;
            eAIGroup brawlers = null;
            array<float> origin = route.aiStart;
            if (!origin)
                origin = m_Arena.attackers[route.spawn];
            for (int n = 0; n < settings.groupSize; n++)
            {
                int slot = lane * settings.groupSize + n;
                if (bots[slot] && bots[slot].IsAlive())
                    continue;
                if (bots[slot])
                    GetGame().ObjectDelete(bots[slot]);
                vector pos = m_Arena.Ground(origin[0] + 1.2 * n, origin[1]);
                eAIBase bot = eAIBase.Cast(GetGame().CreateObject(eAISurvivor.GetQuasiRandom(), pos));
                bots[slot] = bot;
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
                spawned++;
            }
        }
        if (spawned > 0)
            Print("[DSG.AI] Spawned " + spawned.ToString());
    }

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
        if (!m_Operational)
            return;
        if (m_Clock.phase != 2)
        {
            if (bots.Count())
                RemoveBots();
            return;
        }
        int now = GetGame().GetTime();
        if (now >= waveAt)
        {
            Wave();
            waveAt = m_Clock.NextAIWave(now, m_Rules.respawnSeconds * 1000);
        }
    }
}
