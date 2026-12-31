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
        Wave();
        if (bots.Count() || FindAttackSlot() || failures)
        {
            Print("[DSG.AI] FAIL blocked pool or legacy route start");
            failures++;
        }
    }

    void Scan()
    {
        foreach (int lane, DSGRoute route : m_Arena.routes)
        {
            for (int slot = 0; slot < DSGRoute.POOL_SIZE; slot++)
            {
                vector pos = m_Arena.AttackPoint(lane, slot);
                if (!route.spawnPool || !AttackClear(pos))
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
            if (!failures && m_Operational)
                Print("[DSG.AI] PASS");
            GetGame().RequestExit(0);
        }
    }
}
