// Five synthetic identities with real bodies, mission spawns and flagpoles.
// Simulate completed interactions at the same server hook as the native action.
class DSGProbe : DSGAssaultMission
{
    ref array<PlayerBase> roster = new array<PlayerBase>;
    int step;
    bool failedFlag;
    bool sawReset;

    override bool CreateFlag()
    {
        if (checked == 4 && !failedFlag)
        {
            failedFlag = true;
            return false;
        }
        return super.CreateFlag();
    }

    int victim;
    int deadline;
    int checked;
    int previousRound;
    bool sawPreparation;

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

    PlayerBase Actor(int index)
    {
        return PlayerBase.Cast(GetGame().CreatePlayer(null, "SurvivorM_Mirek", HoldingPoint(index), 0, "NONE"));
    }

    override void OnMissionStart()
    {
        super.OnMissionStart();
        if (!m_Operational || m_Playlist.entries.Count() != 2)
        {
            Fail("profile");
            return;
        }
        // Exercise every OPFOR inventory regardless of the random team draw.
        foreach (DSGKit kit : m_Rules.attackers)
        {
            if (!m_Rules.TownRole(kit, true))
                continue;
            PlayerBase sample = Actor(0);
            Strip(sample);
            if (!kit.Issue(sample))
                Fail("incomplete kit " + kit.role);
            GetGame().ObjectDelete(sample);
        }
        DSGPlaylist legacy = new DSGPlaylist;
        string old = "{\"ai\":{\"enable\":0,\"intervalSeconds\":17},\"attackDelaySeconds\":45}";
        if (!legacy.Parse(old, m_Rules, m_Rotation) || legacy.entries.Count() != 1)
        {
            Fail("legacy load");
            return;
        }
        DSGMode original = legacy.entries[0].mode;
        if (original.Town() || original.ai.enable || original.ai.intervalSeconds != 17 || original.attackDelaySeconds != 45 || original.roundSeconds != m_Rules.roundSeconds)
            Fail("legacy settings");
        DSGMode town = m_Playlist.entries[1].mode;
        if (m_Playlist.Select(1).mode.Town())
            Fail("solo mission");
        m_Playlist.current = 1;
        if (m_Playlist.Select(1).mode.Town() || !m_Playlist.Select(2).mode.Town())
            Fail("solo fallback");
        m_Playlist.current = 0;
        if (!town.Town() || town.attackDelaySeconds != 120 || town.flag.holdSeconds != 120)
            Fail("town defaults");
        town.attackDelaySeconds = 2;
        town.flag.holdSeconds = 2;
        town.respawnSeconds = 2;
        // Keep AI enabled in the Town Assault settings to test the hard guard.
        town.ai.enable = true;
        // Real waves in the intervening defense rounds must disappear on reset.
        m_Mode.ai.enable = true;
        m_Mode.attackDelaySeconds = 0;
        m_Mode.roundSeconds = 1;
        m_Rules.countdownSeconds = 2;
        m_Rules.resultSeconds = 1;
        for (int i = 0; i < 5; i++)
            roster.Insert(Actor(i));
        deadline = GetGame().GetTime() + 210000;
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Probe, 100, true);
    }

    bool HasTownGun(string weapon, bool opfor)
    {
        array<ref DSGKit> pool = m_Rules.defenders;
        if (opfor)
            pool = m_Rules.attackers;
        foreach (DSGKit kit : pool)
        {
            if (kit.weapon == weapon && m_Rules.TownRole(kit, opfor))
                return true;
        }
        return false;
    }

    void Interact(PlayerBase player, bool raise)
    {
        ActionData data = new ActionData;
        data.m_Player = player;
        data.m_Target = new ActionTarget(m_Pole, null, -1, FlagPoint(), 0);
        if (raise)
        {
            ActionRaiseFlag up = new ActionRaiseFlag;
            if (!up.ActionCondition(player, data.m_Target, null))
                Fail("raise unavailable");
            up.OnFinishProgressServer(data);
        }
        else
        {
            ActionLowerFlag down = new ActionLowerFlag;
            if (!down.ActionCondition(player, data.m_Target, null))
                Fail("lower unavailable");
            down.OnFinishProgressServer(data);
        }
    }

    override void RoundWeather()
    {
        // Force transitions between clear defense rounds and both wet and
        // dry assaults. Seeds 1..4 draw presets 3, 2, 1, 0 respectively.
        m_WeatherDraw.state = 4;
        if (m_Clock.town)
            m_WeatherDraw.state = checked + 1;
        super.RoundWeather();
    }

    void CheckWeather()
    {
        int year, month, day, hour, minute;
        GetGame().GetWorld().GetDate(year, month, day, hour, minute);
        bool night = GetGame().GetWorld().IsNight();
        float rain = GetGame().GetWeather().GetRain().GetActual();
        Print(string.Format("[DSG.AI] Weather round=%1 hour=%2 night=%3 rain=%4", m_Clock.roundNumber, hour, night, rain));
        if (night != m_Clock.town || (night && hour != 0) || (!night && hour != 12))
            Fail("wrong time of day");
        if (m_Clock.town && checked < 2)
        {
            if (rain < 0.349 || rain > 0.651)
                Fail("rain outside configured range");
        }
        else if (rain > 0.001)
            Fail("rain persisted into a dry round");
    }

    void Probe()
    {
        int now = GetGame().GetTime();
        if (!m_Operational || now > deadline || (m_Clock.town && bots.Count()))
        {
            Fail("startup, timeout or bots");
            return;
        }
        if (checked == 4)
        {
            if (m_Clock.phase == 4 && m_Pole)
                Fail("leaked objective");
            if (failedFlag && m_Clock.phase == 3 && m_Clock.outcome == 4)
                sawReset = true;
            if (failedFlag && m_Clock.phase == 2 && m_Clock.town && now >= m_Clock.start + 500)
            {
                if (!sawReset || !m_Pole || m_Clock.roundNumber != 18)
                {
                    Fail("failed flag recovery");
                    return;
                }
                foreach (PlayerBase recovered : roster)
                {
                    if (!recovered || !recovered.IsAlive() || !recovered.GetAllowDamage())
                    {
                        Fail("recovered player still protected");
                        return;
                    }
                }
                Print("[DSG.AI] PASS all four Town Assault arenas and failed flag recovery");
                GetGame().RequestExit(0);
            }
            return;
        }
        if (!m_Clock.town)
        {
            if (m_Clock.phase == 2 && now >= m_Clock.start + 500 && previousRound != m_Clock.roundNumber)
            {
                CheckWeather();
                previousRound = m_Clock.roundNumber;
            }
            if (m_Clock.phase == 2 && (!waveIndex || !bots.Count()))
                Fail("missing defense wave");
            if (m_Pole)
                Fail("leaked objective");
            return;
        }
        if (m_Clock.phase == 3 && previousRound != m_Clock.roundNumber)
        {
            int expectedResult = 1;
            if (checked == 3)
                expectedResult = 2;
            if (step != 2 || m_Clock.outcome != expectedResult)
                Fail("hold or elimination result");
            previousRound = m_Clock.roundNumber;
            checked++;
            // The fourth arena ends by wiping the remaining SEALs. Simulate
            // their respawn requests before testing recovery with all five.
            if (checked == 4)
            {
                for (int slot = 0; slot < roster.Count(); slot++)
                {
                    if (!roster[slot] || !roster[slot].IsAlive())
                        roster[slot] = Actor(slot);
                }
            }
            step = 0;
            sawPreparation = false;
            return;
        }
        if (m_Clock.phase != 2)
            return;
        if (waveIndex)
            Fail("Town Assault spawned a wave");
        array<string> expected = {"Red Church", "Schoolyard", "Rail Station", "Power Station"};
        if (m_Arena.name != expected[checked] || m_Clock.roundNumber != (checked + 1) * 3 || !m_Pole || !m_Pole.FindAttachmentBySlotName("Material_FPole_Flag"))
        {
            Fail("arena or flag setup");
            return;
        }
        int seals;
        int defenders;
        PlayerBase attacker;
        PlayerBase defender;
        foreach (int index, PlayerBase body : roster)
        {
            DSGSeat seat = m_Seats.Get(UserKey(body));
            if (seat && seat.deployed && seat.body == body && body.IsAlive())
            {
                EntityAI gun = body.GetHumanInventory().GetEntityInHands();
                if (!gun || !HasTownGun(gun.GetType(), seat.defender))
                    Fail("unexpected town kit");
                if (seat.defender)
                {
                    defenders++;
                    defender = body;
                }
                else
                {
                    seals++;
                    attacker = body;
                    if (step == 0)
                        victim = index;
                }
            }
        }
        if (now < m_Clock.start)
        {
            if (seals || defenders != 2)
                Fail("preparation");
            if (!sawPreparation)
            {
                // Simulate a server clock jumping into daytime.
                GetGame().GetWorld().SetDate(2012, 6, 9, 12, 0);
                m_Heartbeat = 0;
            }
            sawPreparation = true;
            return;
        }
        if (now < m_Clock.start + 300)
            return;
        if (step == 0)
        {
            CheckWeather();
            if (!sawPreparation || seals != 3 || defenders != 2)
            {
                Fail("initial teams");
                return;
            }
            DSGFlagFinished.Invoke(m_Pole, attacker, true);
            if (m_Clock.captureAt)
                Fail("remote capture");
            attacker.SetPosition(FlagPoint() + "1 0 0");
            defender.SetPosition(FlagPoint() - "1 0 0");
            DSGFlagFinished.Invoke(m_Pole, defender, true);
            if (m_Clock.captureAt)
                Fail("wrong team");
            Interact(attacker, true);
            if (!m_Clock.captureAt || !m_Pole.m_DSGUp)
                Fail("raise");
            Interact(defender, false);
            if (m_Clock.captureAt || m_Pole.m_DSGUp)
                Fail("lower");
            if (checked == 1)
            {
                // Replace a living body with the same UID during combat.
                LoseBody(m_Seats.Get(UserKey(attacker)));
                GetGame().ObjectDelete(attacker);
                roster[victim] = Actor(victim);
            }
            else
                attacker.SetHealth("", "Health", 0);
            step++;
        }
        else if (step == 1)
        {
            DSGSeat converted = m_Seats.Get("probe" + victim.ToString());
            if (!roster[victim].IsAlive() && !converted.deployed)
            {
                if (!converted.defender || converted.respawnAt <= now)
                    Fail("conversion timer");
                roster[victim] = Actor(victim);
            }
            if (defenders != 3)
                return;
            if (seals != 2 || now < converted.respawnAt || roster[victim].m_DSGTeam != 2)
                Fail("OPFOR reinforcement");
            attacker.SetPosition(FlagPoint() + "1 0 0");
            Interact(attacker, true);
            if (checked == 3)
            {
                foreach (PlayerBase survivor : roster)
                {
                    if (survivor.m_DSGTeam == 1)
                        survivor.SetHealth("", "Health", 0);
                }
            }
            step++;
        }
    }
}
