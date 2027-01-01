class DSGSeat : DSGLife
{
    PlayerBase body;
    int slot;
    string lastStatus;
    string lastKills;
}

class DSGMissionBase : MissionServer
{
    protected ref DSGConfig m_Rules;
    protected ref DSGRotation m_Rotation;
    protected DSGMap m_Arena;
    protected DSGBreach m_Breach;
    protected ref DSGPlaylist m_Playlist = new DSGPlaylist;
    protected DSGEntry m_Entry;
    protected DSGMode m_Mode;
    protected StaticFlagPole m_Pole;
    protected ref DSGClock m_Clock = new DSGClock;
    protected ref DSGDraw m_Draw = new DSGDraw;
    protected ref DSGDraw m_WeatherDraw = new DSGDraw;
    protected ref map<string, ref DSGSeat> m_Seats = new map<string, ref DSGSeat>;
    protected ref array<PlayerBase> m_Corpses = new array<PlayerBase>;
    protected bool m_Operational;
    protected int m_NextTick;
    protected int m_Heartbeat;
    protected int m_AttackSlot;
    protected ref array<vector> m_DefencePlan = new array<vector>;
    protected int m_DefenceSlot;
    protected bool m_WaitingForSpawns;

    override void OnInit()
    {
        super.OnInit();
        string reason;
        m_Rules = new DSGConfig;
        string world = GetGame().GetWorldName();
        world.ToLower();
        if (world != "deerisle")
        {
            Error("[DSG] Load the DeerIsle Workshop mod and the DSG.deerisle mission.");
            return;
        }
        m_Rotation = new DSGRotation;
        if (!JsonFileLoader<DSGConfig>.LoadFile("$mission:assault.json", m_Rules, reason) || !m_Rules || !m_Rules.Valid())
        {
            Error("[DSG] Invalid assault.json. Check timings and gear classes. " + reason);
            return;
        }
        if (!JsonFileLoader<DSGRotation>.LoadFile("$mission:arenas.json", m_Rotation, reason) || !m_Rotation || !m_Rotation.Valid())
        {
            Error("[DSG] Invalid arenas.json. " + reason);
            return;
        }
        if (!m_Playlist.Load(m_Rules, m_Rotation))
            return;
        SelectMission(32);
        m_Draw.state = m_Rules.seed;
        if (m_Draw.state == 0)
            m_Draw.state = Math.RandomInt(1, 1000000000);
        m_WeatherDraw.state = Math.RandomInt(1, 1000000000);
        Print("[DSG] Lobby ready. Draw seed " + m_Draw.state.ToString());
        m_Operational = true;
        DSGDeaths.Insert(RecordKill);
        DSGFlagFinished.Insert(FinishFlag);
    }

    override void OnMissionFinish()
    {
        if (m_Breach)
            m_Breach.Reset();
        DSGFlagFinished.Remove(FinishFlag);
        DSGDeaths.Remove(RecordKill);
        RemoveFlag();
        super.OnMissionFinish();
    }

    void RecordKill(PlayerBase victim, PlayerBase shooter)
    {
        if (!m_Operational || m_Clock.phase != 2 || GetGame().GetTime() < m_Clock.start)
            return;
        DSGSeat scorer = m_Seats.Get(UserKey(shooter));
        if (!scorer || scorer.body != shooter)
            return;
        if (victim.Expansion_IsAI())
        {
            scorer.CreditKill(true, false);
            return;
        }
        DSGSeat targetSeat = m_Seats.Get(UserKey(victim));
        if (targetSeat && targetSeat.body == victim && targetSeat.deployed)
            scorer.CreditKill(false, targetSeat.defender);
    }

    void SelectMission(int population)
    {
        DSGEntry entry = m_Playlist.Select(population);
        DSGMap arena = m_Playlist.Arena(entry);
        if (entry != m_Entry || arena != m_Arena)
            Print("[DSG] " + entry.mode.type + " at " + arena.name);
        m_Entry = entry;
        m_Mode = entry.mode;
        m_Arena = arena;
        m_Breach = DSGBreach.Cast(arena);
        m_Clock.breach = m_Mode.Breach();
        if (m_Clock.town != m_Mode.Town())
        {
            m_Clock.town = m_Mode.Town();
            KeepMissionTime(true);
        }
        m_Clock.minimumPlayers = m_Mode.minimumPlayers;
        m_Clock.attackDelaySeconds = m_Mode.attackDelaySeconds;
        if (m_Breach)
            m_Clock.attackDelaySeconds = 0;
        if (m_Clock.town)
            m_Clock.overtime = m_Mode.flag.overtime;
    }

    vector FlagPoint()
    {
        return m_Arena.Ground(m_Arena.flag[0], m_Arena.flag[1]);
    }

    bool CreateFlag()
    {
        vector point = FlagPoint();
        if (!ClearGround(point))
            return false;
        point[1] = point[1] - 0.15;
        m_Pole = StaticFlagPole.Cast(GetGame().CreateObjectEx("StaticFlagPole", point, ECE_NONE));
        if (!m_Pole)
            return false;
        m_Pole.FullyBuild();
        m_Pole.SetAllowDamage(false);
        EntityAI cloth = m_Pole.GetInventory().CreateAttachment("Flag_Bohemia");
        if (!cloth)
        {
            RemoveFlag();
            return false;
        }
        cloth.SetAllowDamage(false);
        m_Pole.m_DSGRaise = m_Mode.flag.raiseSeconds;
        m_Pole.m_DSGLower = m_Mode.flag.lowerSeconds;
        m_Pole.DSGSetFlag(false);
        return true;
    }

    void RemoveFlag()
    {
        if (m_Pole)
            GetGame().ObjectDelete(m_Pole);
        m_Pole = null;
    }

    void FinishFlag(StaticFlagPole pole, PlayerBase player, bool raise)
    {
        if (!m_Operational || !pole || pole != m_Pole || !pole.DSGCanUse(player, raise))
            return;
        DSGSeat seat = m_Seats.Get(UserKey(player));
        if (!seat || seat.body != player || !seat.deployed || seat.defender == raise)
            return;
        if (m_Clock.ChangeFlag(GetGame().GetTime(), raise, m_Mode.flag.holdSeconds))
            pole.DSGSetFlag(raise);
    }

    void KeepMissionTime(bool reset = false)
    {
        int year, month, day, hour, minute;
        GetGame().GetWorld().GetDate(year, month, day, hour, minute);
        if (m_Clock.town)
        {
            // Keep preparation, combat and overtime in the midnight hour
            // even when the host accelerates world time.
            if (reset || hour != 0)
                GetGame().GetWorld().SetDate(2012, 6, 9, 0, 0);
        }
        else if (reset || hour < 9 || hour >= 17)
            GetGame().GetWorld().SetDate(2012, 6, 9, 12, 0);
    }

    void RoundWeather()
    {
        KeepMissionTime(true);
        int preset = m_WeatherDraw.WeatherPreset(m_Clock.town);
        float clouds = 0.05;
        float rain = 0;
        float fog = 0.025;
        if (preset == 1)
            clouds = 0.55;
        else if (preset == 2)
        {
            clouds = 0.9;
            rain = 0.35 + 0.01 * m_WeatherDraw.Next(31);
        }
        else if (preset == 3)
        {
            clouds = 0.45;
            fog = 0.18 + 0.01 * m_WeatherDraw.Next(18);
        }

        Weather weather = GetGame().GetWeather();
        weather.MissionWeather(true);
        // Pin each phenomenon until the next draw. Rain requires actual
        // overcast inside the permitted range before it can start.
        weather.SetRainThresholds(0.6, 1, 1);
        weather.GetOvercast().SetLimits(clouds, clouds);
        weather.GetOvercast().Set(clouds, 0, 86400);
        weather.GetRain().SetLimits(rain, rain);
        weather.GetRain().Set(rain, 0, 86400);
        weather.GetFog().SetLimits(fog, fog);
        weather.GetFog().Set(fog, 0, 86400);
        if (weather.IsDynVolFogEnabled())
            weather.SetDynVolFogDistanceDensity(fog, 0);
        Print(string.Format("[DSG] round=%1 overcast=%2 rain=%3 fog=%4", m_Clock.roundNumber, clouds, rain, fog));
    }

    override void OnClientPrepareEvent(PlayerIdentity identity, out bool useDB, out vector pos, out float yaw, out int preloadTimeout)
    {
        useDB = false;
        yaw = 0;
        preloadTimeout = 10;
        pos = vector.Zero;
        if (m_Operational)
            pos = m_Arena.Ground(m_Arena.staging[0], m_Arena.staging[1]);
    }

    override void EquipCharacter(MenuDefaultCharacterData char_data)
    {
        // Do not grant default mission equipment while waiting for a round.
        m_player.SetAllowDamage(false);
    }

    void Eliminate(DSGSeat seat)
    {
        if (seat.body && seat.body.m_DSGTeam)
            seat.body.DSGTeam(0);
        seat.Lose(m_Clock.town, GetGame().GetTime(), m_Mode.respawnSeconds * 1000);
    }

    void LoseBody(DSGSeat seat)
    {
        if (seat.body && !seat.body.IsAlive() && m_Corpses.Find(seat.body) == -1)
            m_Corpses.Insert(seat.body);
        if (m_Clock.phase == 2)
            Eliminate(seat);
        seat.body = null;
        seat.lastStatus = "";
    }

    override void PlayerDisconnected(PlayerBase player, PlayerIdentity identity, string uid)
    {
        DSGSeat seat = m_Seats.Get(uid);
        if (seat && seat.body == player)
            LoseBody(seat);
        super.PlayerDisconnected(player, identity, uid);
    }

    // Keep round history by UID, but only connected bodies occupy field slots.
    int FreeHoldingSlot()
    {
        array<int> occupied = new array<int>;
        foreach (string uid, DSGSeat member : m_Seats)
        {
            if (UserKey(member.body) == uid)
                occupied.Insert(member.slot);
        }
        int index = 0;
        while (occupied.Find(index) != -1)
            index++;
        return index;
    }

    vector HoldingPoint(int index)
    {
        int column = index % 8;
        int row = index / 8;
        return m_Arena.Ground(m_Arena.staging[0] + 3 * column, m_Arena.staging[1] + 3 * row);
    }

    void Strip(PlayerBase player)
    {
        // Delete each inventory root once. Destroying a rifle also destroys its
        // magazine and fittings, whose old inventory locations are then invalid.
        EntityAI held = player.GetHumanInventory().GetEntityInHands();
        if (held)
            GetGame().ObjectDelete(held);
        GameInventory inventory = player.GetInventory();
        for (int i = inventory.AttachmentCount() - 1; i >= 0; i--)
        {
            EntityAI item = inventory.GetAttachmentFromIndex(i);
            if (item && item.IsItemBase() && !item.IsInherited(SurvivorBase))
                GetGame().ObjectDelete(item);
        }
    }

    void Hold(DSGSeat seat)
    {
        PlayerBase p = seat.body;
        Strip(p);
        Restore(p);
        p.DSGTeam(0);
        p.SetAllowDamage(false);
        p.SetPosition(HoldingPoint(seat.slot));
    }

    void Restore(PlayerBase p)
    {
        p.SetAllowDamage(true);
        // PlayerBase.ResetPlayer is diagnostic-only. Clear the underlying
        // damage and infections too, or modifiers can return on the next tick.
        p.GetStomach().ClearContents();
        DamageSystem.ResetAllZones(p);
        p.GetModifiersManager().ResetAll();
        if (p.GetBrokenLegs() != eBrokenLegs.NO_BROKEN_LEGS)
            p.SetBrokenLegs(eBrokenLegs.NO_BROKEN_LEGS);
        if (p.GetBleedingManagerServer())
            p.GetBleedingManagerServer().RemoveAllSources();
        p.RemoveAllAgents();
        p.m_DiseaseCount = 0;
        int bloodType = p.GetStatBloodType().Get();
        p.GetPlayerStats().ResetAllStats();
        p.GetStatBloodType().Set(bloodType);
        if (p.GetStaminaHandler())
            p.GetStaminaHandler().SetStamina(GameConstants.STAMINA_MAX);
        if (p.IsUnconscious())
            DayZPlayerSyncJunctures.SendPlayerUnconsciousness(p, false);
        p.GetStatWater().Set(4000);
        p.GetStatEnergy().Set(4000);
    }

    vector AttackPosition(int index)
    {
        int lanes = m_Arena.routes.Count();
        int slot = index / lanes;
        return m_Arena.AttackPoint(index % lanes, slot % DSGRoute.POOL_SIZE);
    }

    bool Occupied(vector point)
    {
        float spacing = 1;
        if (m_Breach)
            spacing = 2;
        foreach (string uid, DSGSeat seat : m_Seats)
        {
            if (seat.deployed && seat.body && seat.body.IsAlive() && vector.Distance(point, seat.body.GetPosition()) < spacing)
                return true;
        }
        return false;
    }

    // Check a standing body, then cast from above the scenery. A short
    // ray starting inside a large rock can miss its outer surface.
    bool ClearGround(vector pos)
    {
        float x = pos[0];
        float z = pos[2];
        float h = pos[1] - 0.15;
        if (h <= 0 || GetGame().SurfaceIsSea(x, z) || GetGame().SurfaceIsPond(x, z))
            return false;

        array<Object> ignore = new array<Object>;
        array<Object> hits = new array<Object>;
        if (GetGame().IsBoxCollidingGeometry(pos + "0 1 0", "0 0 0", "1.5 2 1.5", ObjIntersectGeom, ObjIntersectNone, ignore, hits))
            return false;

        vector contact, normal;
        int component;
        for (int i = 0; i < 5; i++)
        {
            float dx = 0;
            float dz = 0;
            if (i > 0)
            {
                dx = 0.65;
                dz = 0.65;
                if (i <= 2)
                    dx = -dx;
                if (i % 2 == 0)
                    dz = -dz;
            }
            float y = GetGame().SurfaceY(x + dx, z + dz);
            if (Math.AbsFloat(y - h) > 0.32)
                return false;
            vector foot = Vector(x + dx, y + 0.05, z + dz);
            if (DayZPhysics.RaycastRV(foot + "0 40 0", foot, contact, normal, component, null, null, null, false, false, ObjIntersectGeom))
                return false;
        }
        return true;
    }

    bool SpawnClear(vector point)
    {
        return !Occupied(point) && ClearGround(point);
    }

    bool FindAttackSlot(bool reinforcement = false)
    {
        // Check every lane before retrying from protected staging next tick.
        int count = m_Arena.routes.Count() * DSGRoute.POOL_SIZE;
        for (int attempt = 0; attempt < count; attempt++)
        {
            m_AttackSlot = m_AttackSlot % count;
            // Reserve a surveyed far lane (16 slots) for the
            // original SEAL squad. OPFOR reinforcements use the others.
            int lanes = m_Arena.routes.Count();
            bool sealLane = m_AttackSlot % lanes == m_Arena.sealLane;
            if ((!m_Clock.town || sealLane != reinforcement) && SpawnClear(AttackPosition(m_AttackSlot)))
                return true;
            m_AttackSlot++;
        }
        return false;
    }

    // Reserve the full team before starting the clock or assigning any lives.
    bool PlanDefence(int needed, int first)
    {
        m_DefencePlan.Clear();
        int count = m_Arena.defenders.Count();
        for (int i = 0; i < count; i++)
        {
            array<float> origin = m_Arena.defenders[(first + i) % count];
            vector pos = m_Arena.Ground(origin[0], origin[1]);
            if (m_Clock.town && vector.Distance(pos, FlagPoint()) < 3)
                continue;
            if (!SpawnClear(pos))
                continue;
            bool available = true;
            foreach (vector reserved : m_DefencePlan)
            {
                if (vector.Distance(pos, reserved) < 2)
                {
                    available = false;
                    break;
                }
            }
            if (available)
                m_DefencePlan.Insert(pos);
            if (m_DefencePlan.Count() == needed)
                return true;
        }
        m_DefencePlan.Clear();
        return false;
    }

    bool PlanDeployment(int population, int needed)
    {
        if (m_Breach)
            return m_Breach.Prepare(this, m_Draw, needed, population - needed);
        return PlanDefence(needed, m_Draw.Next(m_Arena.defenders.Count()));
    }

    void AdvanceRound(int now, int population, int remaining, int usAlive)
    {
        if (m_Clock.phase == 1 && population >= m_Clock.minimumPlayers && now >= m_Clock.until)
        {
            int needed = m_Clock.DefenceSize(population);
            if (!PlanDeployment(population, needed))
            {
                if (!m_WaitingForSpawns)
                    Print("[DSG] Waiting in staging for safe deployment at " + m_Arena.name);
                m_WaitingForSpawns = true;
                m_Clock.until = now + 2000;
                return;
            }
            m_WaitingForSpawns = false;
        }
        m_Clock.Tick(now, population, remaining, m_Rules.countdownSeconds*1000, m_Mode.roundSeconds*1000, m_Rules.resultSeconds*1000, usAlive);
        if (m_Clock.phase != 1)
            m_WaitingForSpawns = false;
    }

    void RecoverRound(string reason)
    {
        Print(string.Format("[DSG] round=%1 arena=%2 reset in 5s: %3", m_Clock.roundNumber, m_Arena.name, reason));
        m_Clock.AbortRound(GetGame().GetTime());
    }

    void Deploy(DSGSeat seat, bool defence)
    {
        PlayerBase p = seat.body;
        vector pos;
        if (m_Breach)
        {
            pos = m_Breach.plan[m_DefenceSlot];
            m_DefenceSlot++;
        }
        else if (defence && m_DefenceSlot < m_DefencePlan.Count())
        {
            pos = m_DefencePlan[m_DefenceSlot];
            m_DefenceSlot++;
        }
        else
        {
            pos = AttackPosition(m_AttackSlot);
            m_AttackSlot++;
        }
        Strip(p);
        Restore(p);
        p.SetPosition(pos);
        if (m_Breach)
            p.SetDirection(vector.Direction(pos, m_Breach.entrance).Normalized());
        // Town filters its own role pools. KMUC uses all human kits with sides reversed.
        DSGKit kit = m_Rules.Choose(defence != m_Clock.breach, m_Draw, false, m_Clock.town);
        if (!kit || !kit.Issue(p) || (m_Breach && !defence && !p.GetInventory().CreateInInventory("Jmc_Keycard")))
        {
            Hold(seat);
            RecoverRound("Equipment creation failed");
            return;
        }
        seat.Assign(defence);
        if (m_Clock.town || m_Breach)
        {
            if (defence)
                p.DSGTeam(2);
            else
                p.DSGTeam(1);
        }
    }

    void Begin(array<DSGSeat> ready)
    {
        int count = ready.Count();
        int defence = m_Clock.DefenceSize(count);
        if (!m_Breach)
            m_AttackSlot = m_Draw.Next(m_Arena.routes.Count() * DSGRoute.POOL_SIZE);
        m_DefenceSlot = 0;
        for (int i = count - 1; i > 0; i--)
        {
            int j = m_Draw.Next(i+1);
            DSGSeat swap = ready[i];
            ready[i] = ready[j];
            ready[j] = swap;
        }
        if (m_Breach)
        {
            for (int slot = 0; slot < count && m_Clock.phase == 2; slot++)
                Deploy(ready[slot], slot < defence);
            return;
        }
        if (m_Clock.town && !CreateFlag())
        {
            RecoverRound("Cannot place the objective");
            return;
        }
        // Mark staged SEALs as alive for elimination and disconnect checks.
        for (int jSeat = defence; jSeat < count; jSeat++)
        {
            ready[jSeat].defender = false;
            ready[jSeat].respawnAt = 0;
        }
        // Attackers remain in staging until the opening preparation ends.
        for (int k = 0; k < defence && m_Clock.phase == 2; k++)
            Deploy(ready[k], true);
    }

    void Clean()
    {
        DSGMap previous = m_Arena;
        vector cleanup;
        if (m_Breach)
        {
            cleanup = m_Breach.entrance;
            m_Breach.Reset();
        }
        else
            cleanup = previous.Ground(previous.center[0], previous.center[1]);
        RemoveFlag();
        m_Playlist.Complete(m_Entry, previous);
        SelectMission(32);
        foreach (string uid, DSGSeat seat : m_Seats)
        {
            if (seat.body && seat.body.IsAlive())
                Hold(seat);
        }
        for (int i = m_Corpses.Count() - 1; i >= 0; i--)
        {
            PlayerBase corpse = m_Corpses[i];
            if (corpse && corpse.GetIdentity())
                continue;
            if (corpse && !corpse.IsAlive())
                GetGame().ObjectDelete(corpse);
            m_Corpses.Remove(i);
        }
        // This mission has no economy. Only remove loose inventory in the arena.
        array<Object> nearby = new array<Object>;
        array<CargoBase> proxies = new array<CargoBase>;
        GetGame().GetObjectsAtPosition(cleanup, previous.cleanupRadius, nearby, proxies);
        foreach (Object obj : nearby)
        {
            EntityAI ent = EntityAI.Cast(obj);
            if (ent && (ent.IsItemBase() || ent.IsWeapon() || ent.IsMagazine()) && !ent.GetHierarchyParent())
                GetGame().ObjectDelete(ent);
        }
        m_Seats.Clear();
    }

    string TimeLabel(int milliseconds)
    {
        int seconds = Math.Max(0, Math.Ceil(milliseconds / 1000.0));
        int minutes = seconds / 60;
        int rest = seconds % 60;
        string padding = "";
        if (rest < 10)
            padding = "0";
        return minutes.ToString() + ":" + padding + rest.ToString();
    }

    void Status(DSGSeat seat, int now, int remaining, int ready, bool heartbeat)
    {
        string label = "LOBBY   /   " + ready.ToString() + " ready   /   Minimum " + m_Clock.minimumPlayers.ToString();
        if (m_WaitingForSpawns)
            label = "WAITING FOR SAFE DEPLOYMENT";
        else if (m_Clock.phase == 1)
            label = "STARTING   /   " + TimeLabel(m_Clock.until - now);
        if (m_Clock.phase == 2)
        {
            string role = "ATTACK";
            if (seat.defender)
                role = "DEFEND";
            label = role + "   /   " + TimeLabel(m_Clock.until - now) + "   /   Defenders " + remaining.ToString();
            if (now < m_Clock.start)
                label = role + "   /   Attack begins in " + TimeLabel(m_Clock.start - now);
            else if (!seat.deployed && seat.body.IsAlive())
                label = "ATTACK   /   Waiting for a clear spawn";
            if (m_Clock.town)
            {
                role = "SEAL";
                if (seat.defender)
                    role = "OPFOR";
                if (now < m_Clock.start)
                    label = role + " / Assault in " + TimeLabel(m_Clock.start - now);
                else if (!seat.deployed && seat.respawnAt > now)
                    label = role + " / Reinforce in " + TimeLabel(seat.respawnAt - now);
                else if (!seat.deployed)
                    label = role + " / Waiting for spawn";
                else
                {
                    label = role + " / " + TimeLabel(m_Clock.until - now);
                    if (now >= m_Clock.until)
                        label = role + " / OVERTIME";
                    if (m_Clock.captureAt)
                        label += " / Flag up " + TimeLabel(m_Clock.captureAt - now);
                    else
                        label += " / Flag down";
                    int distance = Math.Round(vector.Distance(seat.body.GetPosition(), FlagPoint()));
                    label += " / " + distance.ToString() + " m";
                }
            }
            if (m_Breach)
            {
                role = "US";
                if (seat.defender)
                    role = "OPFOR";
                label = role + " / " + TimeLabel(m_Clock.until - now);
                if (!seat.deployed)
                    label = "Waiting for next round";
                else if (m_Breach.door && m_Breach.door.IsSecDoorOpen())
                {
                    int meters = Math.Round(vector.Distance(seat.body.GetPosition(), m_Breach.objective));
                    label += " / Secure tunnel " + meters.ToString() + " m";
                    if (m_Clock.captureAt)
                        label += " / US hold " + TimeLabel(m_Clock.captureAt - now);
                }
                else if (m_Breach.door && m_Breach.door.m_DSGOpensAt)
                    label += " / Breach in " + TimeLabel(m_Breach.door.m_DSGOpensAt - now);
                else if (seat.defender)
                    label += " / Defend the tunnel";
                else
                    label += " / Use purple card at door";
            }
            if (!seat.body.IsAlive())
                label += "   /   Select Respawn";
        }
        if (m_Clock.phase == 3)
        {
            label = "ROUND ABANDONED";
            if (m_Clock.outcome == 4)
                label = "ROUND SETUP FAILED";
            if (m_Clock.outcome == 1)
                label = "ATTACKERS WIN";
            if (m_Clock.outcome == 2)
                label = "DEFENDERS WIN";
            if (m_Clock.town && m_Clock.outcome == 1)
                label = "SEALs WIN";
            if (m_Clock.town && m_Clock.outcome == 2)
                label = "OPFOR WINS";
            if (m_Breach && m_Clock.outcome == 1)
                label = "US WINS";
            if (m_Breach && m_Clock.outcome == 2)
                label = "OPFOR WINS";
            label += "   /   Reset " + TimeLabel(m_Clock.until - now);
        }
        label = m_Arena.name + "   /   " + label;
        string kills = "AI kills  " + seat.aiKills.ToString() + "     /     Player kills  " + seat.playerKills.ToString();
        if (m_Clock.town)
        {
            kills = "Town Assault";
            if (m_Clock.phase == 2 || m_Clock.phase == 3)
                kills += "   /   SEALs " + remaining.ToString() + "   /   Player kills " + seat.playerKills.ToString();
        }
        if (m_Breach)
            kills = "KMUC Breach   /   One life   /   Player kills " + seat.playerKills.ToString();
        if (heartbeat || label != seat.lastStatus || kills != seat.lastKills)
        {
            PlayerIdentity recipient = seat.body.GetIdentity();
            if (recipient)
                GetGame().RPCSingleParam(null, DSG_STATUS_RPC, new Param2<string, string>(label, kills), true, recipient);
            seat.lastStatus = label;
            seat.lastKills = kills;
        }
    }

    void CollectPlayers(array<Man> users)
    {
        GetGame().GetPlayers(users);
    }

    string UserKey(PlayerBase player)
    {
        if (!player || !player.GetIdentity())
            return "";
        return player.GetIdentity().GetId();
    }

    // Run waves on the same server tick as human deployment and win checks.
    void UpdateWaves(int now)
    {
    }

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
        int now = GetGame().GetTime();
        if (!m_Operational || now < m_NextTick)
            return;
        m_NextTick = now + 200;
        bool heartbeat = now >= m_Heartbeat;
        if (heartbeat)
        {
            KeepMissionTime();
            m_Heartbeat = now + 2000;
        }
        array<Man> users = new array<Man>;
        CollectPlayers(users);
        array<DSGSeat> ready = new array<DSGSeat>;
        foreach (Man man : users)
        {
            PlayerBase p = PlayerBase.Cast(man);
            string id = UserKey(p);
            if (id == "")
                continue;
            DSGSeat seat = m_Seats.Get(id);
            if (!seat)
            {
                seat = new DSGSeat;
                m_Seats.Set(id, seat);
            }
            if (seat.body != p)
            {
                LoseBody(seat);
                seat.slot = FreeHoldingSlot();
                seat.body = p;
                if (p.IsAlive())
                    Hold(seat);
            }
            if (!p.IsAlive())
            {
                if (m_Corpses.Find(p) == -1)
                    m_Corpses.Insert(p);
                if (m_Clock.phase == 2)
                    Eliminate(seat);
                continue;
            }
            ready.Insert(seat);
            if (!seat.deployed && vector.Distance(p.GetPosition(), HoldingPoint(seat.slot)) > 2)
                p.SetPosition(HoldingPoint(seat.slot));
            if (heartbeat)
            {
                p.GetStatWater().Set(4000);
                p.GetStatEnergy().Set(4000);
            }
        }

        int remaining = 0;
        int online = 0;
        int usAlive = 0;
        bool capturing = false;
        bool contested = false;
        foreach (string key, DSGSeat participant : m_Seats)
        {
            if (UserKey(participant.body) != key)
            {
                if (participant.body)
                    LoseBody(participant);
                continue;
            }
            online++;
            if (participant.deployed && !participant.body.IsAlive())
                Eliminate(participant);
            if (m_Breach)
            {
                if (!participant.deployed || !participant.body.IsAlive())
                    continue;
                if (participant.defender)
                {
                    remaining++;
                    if (m_Breach.InZone(participant.body))
                        contested = true;
                }
                else
                {
                    usAlive++;
                    if (m_Breach.InZone(participant.body))
                        capturing = true;
                }
            }
            else if (participant.defender != m_Clock.town && participant.body.IsAlive())
                remaining++;
        }
        int oldPhase = m_Clock.phase;
        int population = ready.Count();
        if (oldPhase == 0 && population > 0)
            SelectMission(population);
        if (oldPhase == 2)
            population = online;
        if (m_Breach && oldPhase == 2)
            m_Clock.Secure(now, capturing && !contested && m_Breach.door && m_Breach.door.IsSecDoorOpen());
        AdvanceRound(now, population, remaining, usAlive);
        if (oldPhase != m_Clock.phase)
            Print(string.Format("[DSG] round=%1 phase=%2 online=%3 result=%4", m_Clock.roundNumber, m_Clock.phase, online, m_Clock.outcome));
        if (m_Clock.phase == 4)
        {
            Clean();
            return;
        }
        if (m_Clock.phase == 2 && oldPhase == 1)
        {
            RoundWeather();
            Begin(ready);
            remaining = m_Clock.DefenceSize(ready.Count());
            if (m_Clock.town)
                remaining = ready.Count() - remaining;
        }
        if (!m_Breach && m_Clock.phase == 2)
        {
            foreach (string keyId, DSGSeat candidate : m_Seats)
            {
                if (UserKey(candidate.body) != keyId || !candidate.body.IsAlive())
                    continue;
                if (candidate.CanSpawn(now, m_Clock.start) && FindAttackSlot(candidate.defender))
                    Deploy(candidate, candidate.defender);
                if (m_Clock.phase != 2)
                    break;
            }
        }
        UpdateWaves(now);
        // A late deployment can abort the round. Publish one consistent result.
        foreach (string userId, DSGSeat member : m_Seats)
        {
            if (UserKey(member.body) != userId)
                continue;
            if (m_Clock.phase == 3 && member.body.IsAlive())
                member.body.SetAllowDamage(false);
            Status(member, now, remaining, ready.Count(), heartbeat);
        }
    }
}
