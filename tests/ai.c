// Synthetic identities, real Expansion groups and mission deployment.
class DSGProbe : DSGAssaultMission
{
    PlayerBase actor;
    ref array<PlayerBase> roster = new array<PlayerBase>;
    int victim;
    DSGSeat attacker;
    int frames;
    int sampleStart;
    int step;
    int nextDeployment = 4;
    int deadline;
    int lastReport;
    int entered;
    eAIBase casualty;
    int waveDeadline;
    float exposedHealth;
    eAIBase duelist;
    bool reachedMelee;
    Object dropped;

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
        {
            if (member)
                users.Insert(member);
        }
    }

    PlayerBase ActorAt(int index)
    {
        return PlayerBase.Cast(GetGame().CreatePlayer(null, "SurvivorM_Mirek", HoldingPoint(index), 0, "NONE"));
    }

    override void OnUpdate(float timeslice)
    {
        // Sample before round cleanup can delete the attacker after a lethal hit.
        if (step == 4 && duelist && vector.Distance(duelist.GetPosition(), actor.GetPosition()) <= 3)
            reachedMelee = true;
        super.OnUpdate(timeslice);
        if (sampleStart)
            frames++;
    }

    bool CorrectFaction(PlayerBase member, bool defence)
    {
        eAIGroup group = member.GetGroup();
        if (!group || !group.GetFaction())
            return false;
        if (defence)
            return group.GetFaction().Type() == eAIFactionWest;
        if (member.Expansion_IsAI() && group.GetFaction().Type() == eAIFactionBrawlers)
        {
            eAIFaction east = new eAIFactionEast();
            eAIFaction west = new eAIFactionWest();
            return east.IsFriendly(group.GetFaction()) && group.GetFaction().IsFriendly(east) && !group.GetFaction().IsFriendly(west);
        }
        return group.GetFaction().Type() == eAIFactionEast;
    }

    bool CheckKit(PlayerBase member, DSGKit kit)
    {
        EntityAI primary = member.GetHumanInventory().GetEntityInHands();
        if (!primary || primary.GetType() != kit.weapon)
            return false;
        array<string> expected = new array<string>;
        expected.Insert(kit.weapon);
        if (!kit.brawler)
        {
            Weapon_Base gun = Weapon_Base.Cast(primary);
            if (!gun || !gun.GetMagazine(0) || gun.GetMagazine(0).GetType() != kit.magazine)
                return false;
            for (int i = 0; i <= kit.spares; i++)
                expected.Insert(kit.magazine);
        }
        GameInventory gear = member.GetInventory();
        array<string> worn = new array<string>;
        for (int j = 0; j < gear.AttachmentCount(); j++)
            worn.Insert(gear.GetAttachmentFromIndex(j).GetType());
        foreach (string piece : kit.clothes)
        {
            if (worn.Find(piece) < 0)
                return false;
            expected.Insert(piece);
        }
        foreach (string part : kit.attachments)
            expected.Insert(part);
        foreach (DSGMount mount : kit.mounts)
            expected.Insert(mount.item);
        foreach (string supply : kit.cargo)
            expected.Insert(supply);

        array<EntityAI> inventory = new array<EntityAI>;
        member.GetInventory().EnumerateInventory(InventoryTraversalType.PREORDER, inventory);
        foreach (EntityAI entity : inventory)
        {
            if (entity == member)
                continue;
            int index = expected.Find(entity.GetType());
            if (index < 0)
                return false;
            expected.Remove(index);
            Magazine mag = Magazine.Cast(entity);
            if (mag && mag.GetAmmoCount() != mag.GetAmmoMax())
                return false;
            if (entity.GetType() == "Battery9V" && entity.GetCompEM().GetEnergy() != entity.GetCompEM().GetEnergyMax())
                return false;
            ItemBase item = ItemBase.Cast(entity);
            if (entity.GetType() == "BandageDressing" && item.GetQuantity() != item.GetQuantityMax())
                return false;
        }
        return expected.Count() == 0;
    }

    void CheckPool(array<ref DSGKit> kits)
    {
        foreach (DSGKit kit : kits)
        {
            PlayerBase member = ActorAt(0);
            Strip(member);
            if (!kit.Issue(member) || !CheckKit(member, kit))
                FailProbe("incomplete kit " + kit.weapon);
            GetGame().ObjectDelete(member);
        }
    }

    bool TeamGear(PlayerBase member, bool defence)
    {
        array<ref DSGKit> pool = m_Rules.attackers;
        if (defence)
            pool = m_Rules.defenders;
        EntityAI held = member.GetHumanInventory().GetEntityInHands();
        if (!held)
            return false;
        foreach (DSGKit kit : pool)
        {
            if (held.GetType() != kit.weapon)
                continue;
            if (kit.brawler && !member.Expansion_IsAI())
                return false;
            if (member.Expansion_IsAI() && kit.brawler != (member.GetGroup().GetFaction().Type() == eAIFactionBrawlers))
                return false;
            return CheckKit(member, kit);
        }
        return false;
    }

    override void Deploy(DSGSeat seat, bool defence)
    {
        super.Deploy(seat, defence);
        if (!TeamGear(seat.body, defence))
            FailProbe("wrong or incomplete player kit");
    }

    override void Wave()
    {
        // The duel has only one bot slot until the server processes elimination.
        if (step == 4 || step == 5)
            return;
        array<eAIBase> survivors = new array<eAIBase>;
        foreach (eAIBase unit : bots)
        {
            if (unit && unit.IsAlive())
                survivors.Insert(unit);
        }
        // The first draw from seed 1 is 16807, selecting the knight (7 of 0..7).
        if (step == 3)
            m_Draw.state = 1;
        super.Wave();
        foreach (eAIBase bot : bots)
        {
            if (survivors.Find(bot) < 0 && !TeamGear(bot, false))
                FailProbe("wrong or incomplete OpFor kit");
        }
    }

    bool CheckBots()
    {
        if (bots.Count() != 16)
            return false;
        foreach (eAIBase bot : bots)
        {
            if (!bot || !bot.IsAlive() || !CorrectFaction(bot, false))
                return false;
            if (bot.GetGroup().GetFaction().Type() == eAIFactionEast && !bot.eAI_IsTargetUnlimitedReload())
                return false;
        }
        return true;
    }

    bool CheckHumans(int expectedDefenders)
    {
        int defenders;
        if (m_Seats.Count() != 6)
            return false;
        foreach (int index, PlayerBase member : roster)
        {
            DSGSeat seat = m_Seats.Get(UserKey(member));
            if (!seat || !seat.deployed || seat.body != member || !member.IsAlive() || !CorrectFaction(member, seat.defender))
                return false;
            if (seat.defender)
            {
                defenders++;
                if (expectedDefenders == 5)
                    victim = index;
            }
            else if (expectedDefenders == 5)
                attacker = seat;
            for (int j = 0; j < index; j++)
            {
                if (vector.Distance(member.GetPosition(), roster[j].GetPosition()) < 1)
                    return false;
            }
            foreach (eAIBase unit : bots)
            {
                if (vector.Distance(member.GetPosition(), unit.GetPosition()) < 1)
                    return false;
            }
        }
        return defenders == expectedDefenders;
    }

    void FailProbe(string reason)
    {
        Print(string.Format("[DSG.AI] FAIL step=%1 %2", step, reason));
        GetGame().RequestExit(1);
    }

    override void OnMissionStart()
    {
        super.OnMissionStart();
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Probe, 250, true);
        deadline = GetGame().GetTime() + 770000;
    }

    override void Begin(array<DSGSeat> ready)
    {
        super.Begin(ready);
        array<string> expected = {
            "Military", "Fairgrounds", "Dairy Farm", "Apartments",
            "Industrial", "Red Church", "Rail Station", "Hospital",
            "Prison", "Sawmill", "Hotel", "Radio Hill",
            "Airfield", "Schoolyard", "Power Station", "Castle Gates",
            "Military"
        };
        int index = m_Clock.roundNumber - 1;
        if (index >= expected.Count() || m_Arena.name != expected[index])
            FailProbe("rotation order");
        foreach (DSGSeat seat : ready)
        {
            if (vector.Distance(seat.body.GetPosition(), m_Arena.Ground(m_Arena.center[0], m_Arena.center[1])) > m_Arena.cleanupRadius)
                FailProbe("wrong arena");
        }
    }

    void Probe()
    {
        int now = GetGame().GetTime();
        if (!m_Operational || now > deadline)
        {
            FailProbe("mission suspended or deadline reached");
            return;
        }
        if (m_Clock.phase == 2 && now < m_Clock.start)
        {
            foreach (PlayerBase player : roster)
            {
                DSGSeat waiting = m_Seats.Get(UserKey(player));
                if (bots.Count() || (waiting.deployed && !waiting.defender))
                    FailProbe("attacker deployed during preparation");
            }
            return;
        }
        // Human deployment runs on the 200 ms server tick, AI on frame updates.
        if (m_Clock.phase == 2 && now < m_Clock.start + 250)
            return;
        if (step == 0)
        {
            CheckPool(m_Rules.attackers);
            CheckPool(m_Rules.defenders);
            Print("[DSG.AI] Checked both kit pools and full supplies");
            m_Draw.state = 41;
            m_WeatherDraw.state = 4; // Clear sky for the solo damage check.
            m_Rules.countdownSeconds = 1;
            m_Rules.resultSeconds = 1;
            m_Rules.respawnSeconds = 5;
            actor = ActorAt(0);
            roster.Insert(actor);
            step++;
        }
        else if (step == 1 && bots.Count() && m_Seats.Get("probe0").defender)
        {
            if (!CheckBots() || !CorrectFaction(actor, true))
            {
                FailProbe("solo factions or bot uniform");
                return;
            }
            actor.SetAllowDamage(false);
            // Keep the probe out of sight until the four entry checks finish.
            DSGMap distant = m_Rotation.arenas[1];
            actor.SetPosition(distant.Ground(distant.center[0], distant.center[1]));
            dropped = GetGame().CreateObject("Rag", m_Arena.Ground(m_Arena.center[0], m_Arena.center[1]));
            if (!dropped)
                FailProbe("cleanup fixture");
            step++;
        }
        else if (step == 2)
        {
            foreach (int i, eAIBase unit : bots)
            {
                if (!unit || !unit.IsAlive())
                    continue;
                vector pos = unit.GetPosition();
                int lane = i / settings.groupSize;
                int flag = 1 << lane;
                if (now > lastReport && i % settings.groupSize == 0)
                    Print("[DSG.AI] " + i.ToString() + " " + pos.ToString());
                float dx = Math.AbsFloat(pos[0] - m_Arena.center[0]);
                float dz = Math.AbsFloat(pos[2] - m_Arena.center[1]);
                if ((entered & flag) == 0 && dx < 35 && dz < 35)
                {
                    entered = entered | flag;
                    Print("[DSG.AI] Entered " + m_Arena.routes[lane].gate + " " + pos.ToString());
                }
            }
            if (now > lastReport)
                lastReport = now + 5000;
            if (entered == (1 << m_Arena.routes.Count()) - 1 && bots[0] && bots[0].IsAlive())
            {
                casualty = bots[0];
                casualty.ProcessDirectDamage(DT_FIRE_ARM, actor.GetHumanInventory().GetEntityInHands(), "Head", "Bullet_308Win", vector.Zero, 100);
                waveDeadline = waveAt;
                step++;
            }
        }
        else if (step == 3 && bots[0] && bots[0] != casualty && bots[0].IsAlive() && now >= waveDeadline)
        {
            if (!CheckBots())
            {
                FailProbe("replacement faction or uniform");
                return;
            }
            if (m_Seats.Get("probe0").aiKills != 1 || !m_Seats.Get("probe0").lastKills.Contains("AI kills  1"))
                FailProbe("AI kill credit or HUD");
            Print("[DSG.AI] Replacement arrived");
            duelist = bots[0];
            if (duelist.GetGroup().GetFaction().Type() != eAIFactionBrawlers)
            {
                FailProbe("expected a Brawler replacement");
                return;
            }
            // Remove all other attackers before bringing the defender back.
            for (int other = bots.Count() - 1; other > 0; other--)
            {
                GetGame().ObjectDelete(bots[other]);
                bots.RemoveOrdered(other);
            }
            EntityAI vest = actor.FindAttachmentBySlotName("Vest");
            EntityAI helmet = actor.FindAttachmentBySlotName("Headgear");
            if (vest)
                GetGame().ObjectDelete(vest);
            if (helmet)
                GetGame().ObjectDelete(helmet);
            // Expose the defender 12 m ahead of the replacement on its open approach.
            vector start = bots[0].GetPosition();
            array<float> point = m_Arena.routes[0].points[0];
            vector direction = vector.Direction(start, Vector(point[0], start[1], point[1]));
            direction.Normalize();
            vector target = start + direction * 12;
            actor.SetPosition(m_Arena.Ground(target[0], target[2]));
            if (vector.Distance(actor.GetPosition(), start) < 10)
            {
                FailProbe("melee approach too short");
                return;
            }
            exposedHealth = actor.GetHealth("", "Health");
            actor.SetAllowDamage(true);
            step++;
        }
        else if (step == 4 && actor.GetHealth("", "Health") < exposedHealth)
        {
            if (!reachedMelee)
            {
                FailProbe("defender took damage before Brawler reached melee range");
                return;
            }
            Print("[DSG.AI] Defender hit by isolated Brawler");
            if (actor.IsAlive())
                actor.SetHealth("", "Health", 0);
            step++;
        }
        else if (step == 5 && m_Clock.outcome == 1 && bots.Count() == 0)
        {
            Print("[DSG.AI] Elimination and cleanup");
            actor = ActorAt(0);
            roster[0] = actor;
            m_Rules.roundSeconds = 2;
            step++;
        }
        else if (step == 6 && m_Clock.outcome == 2 && bots.Count() == 0 && m_Clock.roundNumber == 2)
        {
            if (m_Seats.Get("probe0").aiKills != 0)
                FailProbe("AI kills carried into next round");
            if (dropped)
            {
                FailProbe("loose item left behind in Military");
                return;
            }
            Print("[DSG.AI] Solo timeout and cleanup");
            m_Rules.roundSeconds = 30;
            for (int slot = 1; slot < 6; slot++)
                roster.Insert(ActorAt(slot));
            step++;
        }
        else if (step == 7 && m_Clock.roundNumber == 3 && bots.Count())
        {
            if (!CheckBots() || !CheckHumans(5))
            {
                FailProbe("initial deployment, factions or bot uniform");
                return;
            }
            Print("[DSG.AI] Six distinct deployments, 5 West / 1 East, 16 OpFor bots");
            foreach (PlayerBase human : roster)
                human.SetAllowDamage(false);
            sampleStart = now;
            waveDeadline = m_Clock.start + 5000;
            roster[victim].SetAllowDamage(true);
            roster[victim].ProcessDirectDamage(DT_FIRE_ARM, attacker.body.GetHumanInventory().GetEntityInHands(), "Head", "Bullet_308Win", vector.Zero, 100);
            step++;
        }
        else if (step == 8)
        {
            DSGSeat dead = m_Seats.Get(UserKey(roster[victim]));
            if (dead.deployed)
                return;
            if (dead.defender)
            {
                FailProbe("defender role retained after death");
                return;
            }
            roster[victim] = ActorAt(victim);
            step++;
        }
        else if (step == 9)
        {
            DSGSeat returned = m_Seats.Get(UserKey(roster[victim]));
            if (!returned.deployed && now < sampleStart + 2000)
                return;
            if (now >= waveDeadline || !returned.deployed || returned.defender || !CheckBots() || !CheckHumans(4) || !returned.body.GetHumanInventory().GetEntityInHands())
            {
                FailProbe("converted defender did not immediately return equipped before next AI wave");
                return;
            }
            if (attacker.playerKills != 1 || !attacker.lastKills.Contains("Player kills  1") || returned.playerKills != 0)
                FailProbe("personal PvP kill credit or HUD");
            Print("[DSG.AI] Kill counts passed");
            float rate = frames * 1000.0 / (now - sampleStart);
            Print(string.Format("[DSG.AI] Converted before AI wave, 4 West / 2 East, 16 OpFor bots, updates/s=%1 frames=%2 elapsed_ms=%3", rate, frames, now - sampleStart));
            m_Clock.until = now;
            m_Rules.roundSeconds = 3;
            step++;
        }
        else if (step == 10 && m_Clock.roundNumber == nextDeployment && bots.Count())
        {
            if (!CheckBots() || !CheckHumans(5))
            {
                FailProbe("deployment at " + m_Arena.name);
                return;
            }
            if (nextDeployment <= m_Rotation.arenas.Count())
            {
                foreach (PlayerBase survivor : roster)
                    survivor.SetAllowDamage(false);
                nextDeployment++;
                return;
            }
            Print("[DSG.AI] PASS");
            GetGame().RequestExit(0);
            step++;
        }
    }
}
