// Real Expansion groups against a synthetic, stationary defender.
class DSGProbe : DSGPractice
{
    PlayerBase actor;
    int step;
    int deadline;
    int lastReport;
    int entered;
    eAIBase casualty;
    int waveDeadline;

    override string UserKey(PlayerBase player)
    {
        if (actor && actor == player)
            return "probe";
        return "";
    }

    override void CollectPlayers(array<Man> users)
    {
        if (actor)
            users.Insert(actor);
    }

    override void OnMissionStart()
    {
        super.OnMissionStart();
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Probe, 250, true);
        deadline = GetGame().GetTime() + 80000;
    }

    void Probe()
    {
        int now = GetGame().GetTime();
        if (!m_Operational || now > deadline)
        {
            Print("[DSG.AI] FAIL " + step.ToString());
            GetGame().RequestExit(1);
            return;
        }
        if (step == 0)
        {
            m_Rules.countdownSeconds = 1;
            m_Rules.resultSeconds = 1;
            m_Rules.respawnSeconds = 5;
            actor = PlayerBase.Cast(GetGame().CreatePlayer(null, "SurvivorM_Mirek", HoldingPoint(0), 0, "NONE"));
            step++;
        }
        else if (step == 1 && bots.Count() == 8 && m_Seats.Get("probe").defender)
        {
            actor.SetAllowDamage(false);
            // Keep the probe out of sight until the four entry checks finish.
            actor.SetPosition(m_Arena.Ground(112,108));
            step++;
        }
        else if (step == 2)
        {
            foreach (int i, eAIBase unit : bots)
            {
                if (!unit)
                    continue;
                vector pos = unit.GetPosition();
                int flag = 1 << (i / 2);
                if (now > lastReport && i % 2 == 0)
                    Print("[DSG.AI] " + i.ToString() + " " + pos.ToString());
                float dx = Math.AbsFloat(pos[0] - 512);
                float dz = Math.AbsFloat(pos[2] - 512);
                if ((entered & flag) == 0 && dx < 88 && dz < 70)
                {
                    entered = entered | flag;
                    Print("[DSG.AI] Entered " + settings.routes[i/2].gate + " " + pos.ToString());
                }
            }
            if (now > lastReport)
                lastReport = now + 5000;
            if (entered == 15)
            {
                casualty = bots[0];
                casualty.SetHealth("", "Health", 0);
                waveDeadline = waveAt;
                step++;
            }
        }
        else if (step == 3 && bots[0] && bots[0] != casualty && bots[0].IsAlive() && now >= waveDeadline)
        {
            Print("[DSG.AI] Replacement arrived");
            actor.SetPosition(m_Arena.Ground(515,514));
            actor.SetAllowDamage(true);
            step++;
        }
        else if (step == 4 && actor.IsAlive() && actor.GetHealth("", "Health") < 100)
        {
            Print("[DSG.AI] Defender hit");
            actor.SetHealth("", "Health", 0);
        }
        else if (step == 4 && m_Clock.outcome == 1 && bots.Count() == 0)
        {
            Print("[DSG.AI] Elimination and cleanup");
            actor = PlayerBase.Cast(GetGame().CreatePlayer(null, "SurvivorM_Mirek", HoldingPoint(0), 0, "NONE"));
            m_Rules.roundSeconds = 2;
            step++;
        }
        else if (step == 5 && m_Clock.outcome == 2 && bots.Count() == 0 && m_Clock.roundNumber == 2)
        {
            Print("[DSG.AI] PASS");
            GetGame().RequestExit(0);
            step++;
        }
    }
}
