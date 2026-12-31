// Synthetic UIDs, actual survivors, map collision and the native server action.
class DSGProbe : DSGAssaultMission
{
    ref array<PlayerBase> roster = {};
    ref array<vector> seen = {};
    int step;
    int deadline;
    int swipeAt;
    PlayerBase attacker;
    PlayerBase defender;
    PlayerBase replacement;
    Jmc_Security_Door reader;

    override string UserKey(PlayerBase player)
    {
        int index = roster.Find(player);
        if (player && index >= 0)
            return "probe" + index.ToString();
        return "";
    }

    override void CollectPlayers(array<Man> users)
    {
        foreach (PlayerBase member : roster)
            users.Insert(member);
    }

    void Fail(string reason)
    {
        Print("[DSG.AI] FAIL " + reason);
        GetGame().RequestExit(1);
    }

    override void OnMissionStart()
    {
        super.OnMissionStart();
        m_Playlist = new DSGPlaylist;
        string config = "{\"missions\":[{\"type\":\"KMUCBreach\",\"minimumPlayers\":2,\"roundsPerRotation\":1,\"roundSeconds\":900,\"enabled\":1,\"arenas\":[]}]}";
        if (!m_Operational || !m_Playlist.Parse(config, m_Rules, m_Rotation))
        {
            Fail("startup");
            return;
        }
        SelectMission(32);
        if (!m_Breach || m_Clock.attackDelaySeconds || !m_Breach.FindDoor())
        {
            Fail("KMUC door or settings");
            return;
        }
        reader = m_Breach.door;
        // Simulate a blocked pool, then make sure reservations are all-or-nothing.
        array<vector> original = new array<vector>;
        original.Copy(m_Breach.outside);
        m_Breach.outside = { "7040 583.51 11615" };
        if (m_Breach.Prepare(this, m_Draw, 1, 1) || m_Breach.plan.Count() || reader.m_DSGBreach)
            Fail("unsafe floor or partial plan");
        m_Breach.outside = original;
        GetSecurityConfig().door_open_cooldown = 15;
        m_Rules.countdownSeconds = 2;
        m_Rules.resultSeconds = 2;
        for (int i = 0; i < 32; i++)
            roster.Insert(PlayerBase.Cast(GetGame().CreatePlayer(null, "SurvivorM_Mirek", HoldingPoint(i), 0, "NONE")));
        deadline = GetGame().GetTime() + 95000;
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Probe, 100, true);
    }

    override bool PlanDeployment(int population, int needed)
    {
        // Start at opposite ends of the two pools across consecutive rounds.
        m_Draw.state = 297;
        if (m_Clock.roundNumber == 1)
            m_Draw.state = 82;
        return super.PlanDeployment(population, needed);
    }

    void CheckSpawns()
    {
        int us;
        int opfor;
        array<vector> used = {};
        foreach (PlayerBase body : roster)
        {
            DSGSeat seat = m_Seats.Get(UserKey(body));
            if (!seat || !seat.deployed || !body.IsAlive())
            {
                Fail("missing player");
                return;
            }
            vector pos = body.GetPosition();
            bool settled = false;
            foreach (vector point : m_Breach.plan)
            {
                if (vector.Distance(pos, point) > 0.5)
                    continue;
                if (used.Find(point) != -1 || seat.defender != (point[0] > m_Breach.entrance[0]))
                    Fail("duplicate slot or wrong side");
                used.Insert(point);
                if (seen.Find(point) == -1)
                    seen.Insert(point);
                settled = true;
            }
            if (!settled)
                Fail("player drift " + pos.ToString());
            array<EntityAI> inventory = {};
            body.GetInventory().EnumerateInventory(InventoryTraversalType.PREORDER, inventory);
            int cards = 0;
            foreach (EntityAI item : inventory)
            {
                if (Jmc_Keycard.Cast(item))
                    cards++;
            }
            if (seat.defender)
            {
                defender = body;
                if (cards || body.m_DSGTeam != 2)
                    Fail("OPFOR kit");
                opfor++;
            }
            else
            {
                attacker = body;
                if (cards != 1 || body.m_DSGTeam != 1)
                    Fail("US kit");
                us++;
            }
        }
        if (us != 16 || opfor != 16 || reader.IsSecDoorOpen() || !reader.CanChangeDoorState())
            Fail("teams or door state");
        Print("[DSG] KMUC settled 32. Unique positions " + seen.Count().ToString());
    }

    void Swipe()
    {
        attacker.SetPosition("7048 573.51 11619");
        GetGame().ObjectDelete(attacker.GetItemInHands());
        if (!attacker.GetHumanInventory().CreateInHands("Jmc_Keycard"))
        {
            Fail("card in hands");
            return;
        }
        ActionData data = new ActionData;
        data.m_Player = attacker;
        data.m_Target = new ActionTarget(reader, null, -1, reader.GetPosition(), 0);
        ActionOpenSecurityDoor action = new ActionOpenSecurityDoor;
        if (!action.ActionCondition(attacker, data.m_Target, null))
            Fail("native action");
        action.OnStartServer(data);
        swipeAt = GetGame().GetTime();
        if (reader.CanChangeDoorState() || reader.DSGCanSwipe(attacker) || !reader.m_DSGOpensAt)
            Fail("swipe did not arm once");
    }

    void Probe()
    {
        int now = GetGame().GetTime();
        if (!m_Operational || now > deadline || bots.Count() || waveIndex)
        {
            Fail("mission, timeout or bots at step " + step.ToString());
            return;
        }
        if (m_Clock.phase == 4)
        {
            if (reader.m_DSGBreach || reader.IsSecDoorOpen() || !reader.CanChangeDoorState())
                Fail("reset");
            if (step == 5)
            {
                if (seen.Count() != m_Breach.inside.Count() + m_Breach.outside.Count())
                    Fail("incomplete spawn coverage");
                Print("[DSG.AI] PASS KMUC two rounds, all positions and native door");
                GetGame().RequestExit(0);
            }
            return;
        }
        if (m_Clock.phase == 3)
        {
            if ((step == 1 && m_Clock.outcome != 2) || (step == 5 && m_Clock.outcome != 1))
                Fail("wrong outcome");
            return;
        }
        if (m_Clock.phase != 2 || now < m_Clock.start + 1500)
            return;
        if (step == 0)
        {
            CheckSpawns();
            Swipe();
            m_Clock.until = now;
            step++;
        }
        else if (step == 1 && m_Clock.roundNumber == 2)
        {
            CheckSpawns();
            Swipe();
            step++;
        }
        else if (step == 2 && reader.IsSecDoorOpen())
        {
            if (now < swipeAt + 14900)
                Fail("stale open from previous round");
            int elapsed = now - swipeAt;
            Print("[DSG] KMUC opened after " + elapsed.ToString() + " ms");
            int free = 0;
            foreach (PlayerBase member : roster)
            {
                if (member.m_DSGTeam != 2)
                    continue;
                while (vector.Distance(m_Breach.inside[free], m_Breach.objective) <= 4)
                    free++;
                member.SetPosition(m_Breach.inside[free]);
                free++;
            }
            attacker.SetPosition(m_Breach.objective);
            // A replacement body for the same UID must stay in staging.
            int replaced = 0;
            if (roster[0] == attacker || roster[0] == defender)
                replaced = 1;
            if (roster[replaced] == attacker || roster[replaced] == defender)
                replaced = 2;
            LoseBody(m_Seats.Get(UserKey(roster[replaced])));
            GetGame().ObjectDelete(roster[replaced]);
            roster[replaced] = PlayerBase.Cast(GetGame().CreatePlayer(null, "SurvivorM_Mirek", HoldingPoint(replaced), 0, "NONE"));
            replacement = roster[replaced];
            step++;
        }
        else if (step == 3 && m_Clock.captureAt)
        {
            defender.SetPosition(m_Breach.objective + "2 0 0");
            step++;
        }
        else if (step == 4 && !m_Clock.captureAt)
        {
            if (m_Seats.Get(UserKey(replacement)).deployed || replacement.m_DSGTeam)
                Fail("reconnect gained a life");
            defender.SetPosition("7088 573.67 11624");
            step++;
        }
    }
}
