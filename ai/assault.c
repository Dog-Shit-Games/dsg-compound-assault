// Server mission staged only with the local Expansion mod set.
class DSGRoute
{
    string gate;
    int spawn;
    ref array<ref array<float>> points;
}

class DSGAssaultOptions
{
    int minimumDefenders = 4;
    int additionalPlayerAttackerPercentage = 50;
    int groupSize;
    float accuracyMin;
    float accuracyMax;
    ref array<ref DSGRoute> routes;

    bool Valid(DSGMap arena)
    {
        if (groupSize < 1 || groupSize > 4 || !routes || routes.Count() < 1 || routes.Count() > 4)
            return false;
        if (accuracyMin < 0 || accuracyMax > 1 || accuracyMin > accuracyMax)
            return false;
        foreach (DSGRoute route : routes)
        {
            if (!route || route.spawn < 0 || route.spawn >= arena.attackers.Count() || !route.points || route.points.Count() < 2)
                return false;
            foreach (array<float> point : route.points)
            {
                if (!arena.PointOK(point))
                    return false;
            }
        }
        return true;
    }
}

class DSGPractice : DSGMission
{
    ref DSGAssaultOptions settings;
    ref array<eAIBase> bots = new array<eAIBase>;
    ref array<string> botUniform = {"HuntingJacket_Desert", "HunterPants_Desert", "BoonieHat_Desert", "MilitaryBoots_Beige"};
    int waveAt;

    override void OnInit()
    {
        super.OnInit();
        if (!m_Operational)
            return;
        string reason;
        settings = new DSGAssaultOptions;
        if (!JsonFileLoader<DSGAssaultOptions>.LoadFile("$mission:ai-assault.json", settings, reason) || !settings || !settings.Valid(m_Arena) || !m_Clock.ConfigurePractice(settings.minimumDefenders, settings.additionalPlayerAttackerPercentage))
        {
            m_Operational = false;
            Error("[DSG.AI] Invalid ai-assault.json " + reason);
            return;
        }
        foreach (string piece : botUniform)
        {
            if (!GetGame().ConfigIsExisting("CfgVehicles " + piece))
            {
                m_Operational = false;
                Error("[DSG.AI] Missing bot clothing " + piece);
                return;
            }
        }
        // The WRP is bare terrain. Refresh the arena after all runtime objects settle.
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(GetGame().UpdatePathgraphRegion, 200, false, Vector(310,0,310), Vector(714,100,714));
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
        bots.Resize(settings.routes.Count() * settings.groupSize);
        waveAt = m_Clock.start;
        Print("[DSG.AI] Humans deployed " + ready.Count().ToString());
    }

    override vector DeploymentPoint(float x, float z, bool defence)
    {
        // Bot waves form a line along X at the attacker origin.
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

    void Wave()
    {
        int spawned;
        foreach (int lane, DSGRoute route : settings.routes)
        {
            // Only group replacements with units starting from the same spawn this wave.
            eAIGroup squad = null;
            array<float> origin = m_Arena.attackers[route.spawn];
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
                DSGKit kit = m_Rules.Choose(false, m_Draw);
                if (!bot || !kit || !kit.Issue(bot, botUniform))
                {
                    RemoveBots();
                    m_Operational = false;
                    Error("[DSG.AI] Spawn or equipment failed at " + route.gate);
                    return;
                }
                bot.SetPosition(pos);
                bot.SetMovementSpeedLimits(2, 3);
                bot.eAI_SetAccuracy(settings.accuracyMin, settings.accuracyMax);
                bot.eAI_SetLootingBehavior(eAILootingBehavior.NONE);
                if (squad)
                    bot.SetGroup(squad);
                else
                {
                    squad = bot.GetGroup();
                    squad.SetFaction(new eAIFactionEast());
                    foreach (array<float> point : route.points)
                        squad.AddWaypoint(m_Arena.Ground(point[0], point[1]));
                    squad.SetWaypointBehaviour(eAIWaypointBehavior.ONCE);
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
            waveAt = m_Clock.Eligible(now, m_Rules.respawnSeconds * 1000, true);
        }
    }
}
