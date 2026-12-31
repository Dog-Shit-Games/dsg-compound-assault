// Exercise the packaged pools with the map loaded around a synthetic player.
class DSGProbe : DSGAssaultMission
{
    PlayerBase observer;
    int arenaIndex;
    int checkedPoints;
    int failures;

    override void OnMissionStart()
    {
        super.OnMissionStart();
        Visit();
    }

    void Visit()
    {
        m_Arena = m_Rotation.arenas[arenaIndex];
        vector pos = m_Arena.Ground(m_Arena.center[0], m_Arena.center[1]);
        if (!observer)
            observer = PlayerBase.Cast(GetGame().CreatePlayer(null, "SurvivorM_Mirek", pos, 0, "NONE"));
        observer.SetPosition(pos);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Scan, 2500);
    }

    void CheckDefenders()
    {
        int count = m_Arena.defenders.Count();
        // Regression control from the original Apartments defender list.
        if (m_Arena.name == "Apartments" && SpawnClear(m_Arena.Ground(11394, 10320)))
        {
            Print("[DSG.AI] FAIL former Apartments slot passed clearance");
            failures++;
        }
        if (!PlanDefence(count, count - 1))
        {
            Print("[DSG.AI] FAIL defender pool " + m_Arena.name);
            foreach (int slot, array<float> origin : m_Arena.defenders)
            {
                vector candidate = m_Arena.Ground(origin[0], origin[1]);
                if (!SpawnClear(candidate))
                    Print(string.Format("[DSG.AI] Blocked defender slot %1 at %2", slot, candidate));
            }
            failures++;
            return;
        }
        foreach (int index, vector pos : m_DefencePlan)
        {
            array<float> point = m_Arena.defenders[(index + count - 1) % count];
            if (pos != m_Arena.Ground(point[0], point[1]))
                failures++;
            checkedPoints++;
        }
    }

    void CheckDefenceRetry(array<float> blocked)
    {
        ref array<float> first = m_Arena.defenders[0];
        ref array<float> last = m_Arena.defenders[1];
        // An occupied slot, a duplicate and an obstruction leave only one spot.
        DSGSeat occupied = new DSGSeat;
        occupied.body = observer;
        occupied.Assign(true);
        observer.SetPosition(m_Arena.Ground(first[0], first[1]));
        m_Seats.Set("occupied", occupied);
        m_Arena.defenders = new array<ref array<float>>;
        m_Arena.defenders.Insert(first);
        m_Arena.defenders.Insert(blocked);
        m_Arena.defenders.Insert(last);
        m_Arena.defenders.Insert(last);
        if (!PlanDefence(1, 0) || m_DefencePlan[0] != m_Arena.Ground(last[0], last[1]))
            failures++;
        m_Clock.phase = 1;
        m_Clock.until = 100;
        AdvanceRound(100, 2, 0);
        if (m_Clock.phase != 1 || m_Clock.roundNumber || m_DefencePlan.Count() || !m_WaitingForSpawns)
            failures++;
        m_Seats.Clear();
        observer.SetPosition(HoldingPoint(0));
        AdvanceRound(2100, 2, 0);
        if (m_Clock.phase != 2 || m_Clock.roundNumber != 1 || m_DefencePlan.Count() != 2 || m_WaitingForSpawns)
            failures++;
        if (m_Clock.start != 2100 + m_Clock.attackDelaySeconds * 1000)
            failures++;
        m_Clock = new DSGClock;
        if (failures)
            Print("[DSG.AI] FAIL defender reservation or retry");
    }

    void CheckBlockedPool()
    {
        // Exercise both legacy fallbacks before replacing the surveyed points.
        DSGRoute first = m_Arena.routes[0];
        first.spawnPool = null;
        array<float> start = first.aiStart;
        if (m_Arena.AttackPoint(0, 0) != m_Arena.Ground(start[0], start[1]))
            failures++;
        first.aiStart = null;
        start = m_Arena.attackers[first.spawn];
        if (m_Arena.AttackPoint(0, 0) != m_Arena.Ground(start[0], start[1]))
            failures++;

        // Only mutate this disposable test arena after its survey is complete.
        // This former Military slot must fail even with no players occupying it.
        array<float> blocked = {13372, 9861};
        foreach (DSGRoute route : m_Arena.routes)
        {
            route.spawnPool = new array<ref array<float>>;
            for (int i = 0; i < DSGRoute.POOL_SIZE; i++)
                route.spawnPool.Insert(blocked);
        }
        CheckDefenceRetry(blocked);
        Wave();
        if (bots.Count() || FindAttackSlot() || failures)
        {
            Print("[DSG.AI] FAIL blocked pool or legacy route start");
            failures++;
        }
    }

    void Scan()
    {
        observer.SetPosition(HoldingPoint(0));
        CheckDefenders();
        foreach (int lane, DSGRoute route : m_Arena.routes)
        {
            for (int slot = 0; slot < DSGRoute.POOL_SIZE; slot++)
            {
                vector pos = m_Arena.AttackPoint(lane, slot);
                if (!route.spawnPool || !SpawnClear(pos))
                {
                    Print(string.Format("[DSG.AI] FAIL %1 %2 slot %3 at %4", m_Arena.name, route.gate, slot, pos));
                    failures++;
                }
                checkedPoints++;
            }
        }
        if (arenaIndex == 0)
            CheckBlockedPool();
        Print(string.Format("[DSG.AI] Checked %1 through %2", checkedPoints, m_Arena.name));
        arenaIndex++;
        if (arenaIndex < m_Rotation.arenas.Count())
            Visit();
        else
        {
            if (failures)
                Print("[DSG.AI] FAIL spawn checks " + failures.ToString());
            if (!failures && m_Operational)
                Print("[DSG.AI] PASS");
            GetGame().RequestExit(0);
        }
    }
}
