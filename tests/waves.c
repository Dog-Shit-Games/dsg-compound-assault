// Extends the stock AI probe with two synthetic humans and real Expansion AI.
class DSGWaveProbe : DSGProbe
{
    int attempts;
    string openingStatus;
    eAIBase survivor;

    override bool EquipBot(eAIBase bot, DSGKit kit)
    {
        attempts++;
        if (attempts == 2)
            return false; // A required loadout fails after a successful spawn.
        if (attempts != 3)
            return super.EquipBot(bot, kit);

        // Reproduce the original tight AKM inventory with lights packed first.
        foreach (DSGKit candidate : m_Rules.attackers)
        {
            if (candidate.role != "Habibi")
                continue;
            array<string> oldOrder = {"Flashlight", "Roadflare", "Rope", "Rope", "OrientalMachete", "BandageDressing"};
            ref array<string> saved = candidate.cargo;
            candidate.cargo = oldOrder;
            bool issued = super.EquipBot(bot, candidate);
            candidate.cargo = saved;
            if (!issued || !bot.GetHumanInventory().GetEntityInHands())
                FailProbe("optional cargo blocked deployment");
            return issued;
        }
        FailProbe("missing Habibi fixture");
        return false;
    }

    override void Wave()
    {
        SpawnWave();
        if (m_Clock.phase != 2 || m_Clock.roundNumber != 1 || !m_Operational)
            FailProbe("wave stopped the round");
        if (waveIndex == 1)
        {
            if (attempts != 4 || bots.Count() != 3)
                FailProbe("one failed spawn must leave three bots");
            survivor = bots[0];
        }
        else if (!survivor || bots.Find(survivor) < 0 || bots.Count() <= 3)
            FailProbe("lost survivor or no reinforcements");
        foreach (eAIBase unit : bots)
            unit.SetAllowDamage(false);
    }

    override void Probe()
    {
        if (!m_Operational || GetGame().GetTime() > deadline)
        {
            FailProbe("mission suspended or deadline reached");
            return;
        }
        if (step == 0)
        {
            if (m_Arena.name != "Military")
                FailProbe("expected Military");
            deadline = GetGame().GetTime() + 130000;
            CheckPool(m_Rules.attackers);
            Print("[DSG.AI] All attacker inventories complete");
            m_Rules.countdownSeconds = 1;
            roster.Insert(ActorAt(0));
            roster.Insert(ActorAt(1));
            step++;
            return;
        }
        if (m_Clock.phase != 2)
            return;
        DSGSeat first = m_Seats.Get("probe0");
        DSGSeat second = m_Seats.Get("probe1");
        roster[1].SetAllowDamage(false);
        if (step == 1 && waveIndex == 1)
        {
            if (!first.deployed || !second.deployed || second.lastStatus == "")
                FailProbe("defenders or initial status missing");
            openingStatus = second.lastStatus;
            roster[0].SetAllowDamage(true);
            roster[0].SetHealth("", "Health", 0);
            step++;
        }
        else if (step == 2 && !first.deployed)
        {
            roster[0] = ActorAt(0);
            roster[0].SetAllowDamage(false);
            step++;
        }
        else if (step == 3 && waveIndex >= 3)
        {
            if (!first.deployed || first.defender || first.body != roster[0] || !first.body.IsAlive())
                FailProbe("replacement attacker failed");
            else if (second.lastStatus == "" || second.lastStatus == openingStatus)
                FailProbe("status stopped advancing");
            else
            {
                Print("[DSG.AI] PASS Military waves, replacement attacker and status");
                GetGame().RequestExit(0);
            }
            step++;
        }
    }
}
