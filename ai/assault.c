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

class DSGAssaultMission : DSGMissionBase
{
    ref DSGAssaultOptions settings;
    ref array<eAIBase> bots = new array<eAIBase>;
    int waveAt;
    int waveIndex;
    int nextLane;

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
        if (m_Clock.phase != 2)
            return;
        waveAt = m_Clock.start;
        waveIndex = 0;
        nextLane = 0;
        Print("[DSG.AI] Humans assigned " + ready.Count().ToString());
    }

    override void Deploy(DSGSeat seat, bool defence)
    {
        super.Deploy(seat, defence);
        if (m_Clock.phase != 2)
            return;
        // Expansion factions belong to groups. Never switch other members' teams.
        eAIGroup group = seat.body.GetGroup();
        if (!group || group.Count() > 1)
        {
            group = eAIGroup.CreateGroup();
            seat.body.SetGroup(group);
        }
        if (defence != (m_Clock.town || m_Clock.breach))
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

    bool EquipBot(eAIBase bot, DSGKit kit)
    {
        return kit && kit.Issue(bot, true);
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
        int count = m_Mode.ai.WaveSize(waveIndex, bots.Count());
        waveIndex++;
        int lanes = m_Arena.routes.Count();
        int spawned = 0;
        // Start the next uneven wave where this one left off.
        for (int offset = 0; offset < lanes && offset < count; offset++)
        {
            int lane = (nextLane + offset) % lanes;
            DSGRoute route = m_Arena.routes[lane];
            int first = Math.RandomInt(0, DSGRoute.POOL_SIZE);
            eAIGroup squad = null;
            eAIGroup brawlers = null;
            int assigned = 0;
            int attempted = 0;
            for (int n = 0; n < DSGRoute.POOL_SIZE && offset + attempted * lanes < count; n++)
            {
                vector pos = m_Arena.AttackPoint(lane, (first + n) % DSGRoute.POOL_SIZE);
                if (!SpawnClear(pos))
                    continue;
                eAIBase bot = eAIBase.Cast(GetGame().CreateObject(eAISurvivor.GetQuasiRandom(), pos));
                // Consume one planned slot even on failure. Never retry the entire
                // spawn pool for a broken kit or remove surviving squads.
                attempted++;
                DSGKit kit = m_Rules.Choose(false, m_Draw, true);
                if (!bot || !EquipBot(bot, kit))
                {
                    if (bot)
                        GetGame().ObjectDelete(bot);
                    Print(string.Format("[DSG.AI] Skipped bot at %1 gate=%2 wave=%3", m_Arena.name, route.gate, waveIndex));
                    continue;
                }
                bots.Insert(bot);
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
        if (m_Clock.phase != 2 || m_Clock.town || m_Clock.breach)
        {
            if (bots.Count())
                RemoveBots();
            return;
        }
        if (m_Mode.ai.enable && now >= waveAt && now < m_Clock.until)
        {
            Wave();
            waveAt = m_Clock.NextAIWave(now, m_Mode.ai.intervalSeconds * 1000);
        }
    }
}
