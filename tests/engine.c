// Only staged in the disposable mission. Drive the production server loop
// with local characters, substituting only roster discovery and identity.
class DSGAcceptance : DSGMissionBase
{
    ref array<PlayerBase> roster = new array<PlayerBase>;
    int step;
    int target;
    int waitUntil;
    int frames;
    int firstFrame;
    int deadline;
    int oldRound;
    int deathAt;
    int leaveAt;
    int forfeitedSlot;
    int forfeitedDue;
    PlayerBase casualty;
    PlayerBase survivor;
    int survivorBloodType;

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
        if (m_Clock.phase == 2 && !finished)
        {
            if (oldRound != m_Clock.roundNumber)
            {
                frames = 0;
                firstFrame = GetGame().GetTime();
                oldRound = m_Clock.roundNumber;
            }
            frames++;
        }
    }

    void ReportTicks()
    {
        int elapsed = GetGame().GetTime() - firstFrame;
        Print(string.Format("[DSG.TEST] round=%1 frames=%2 elapsed_ms=%3",oldRound,frames,elapsed));
    }
    bool finished;
    Object dropped;

    override void CollectPlayers(array<Man> users)
    {
        foreach (PlayerBase actor : roster)
        {
            if (actor)
                users.Insert(actor);
        }
    }

    override string UserKey(PlayerBase player)
    {
        if (!player)
            return "";
        int i = roster.Find(player);
        if (i < 0)
            return "";
        return "test" + i.ToString();
    }

    PlayerBase Actor(int slot)
    {
        return PlayerBase.Cast(GetGame().CreatePlayer(null, "SurvivorM_Mirek", HoldingPoint(slot), 0, "NONE"));
    }

    void Fail(string reason)
    {
        Print(string.Format("[DSG.TEST] FAIL step=%1 %2",step,reason));
        finished = true;
        GetGame().RequestExit(1);
    }

    override void OnMissionStart()
    {
        super.OnMissionStart();
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Probe, 100, true);
        waitUntil = GetGame().GetTime() + 45000;
    }

    bool KitCheck(DSGKit kit, int slot)
    {
        PlayerBase subject = Actor(slot);
        if (!subject || !kit.Issue(subject))
            return false;
        Weapon_Base gun = Weapon_Base.Cast(subject.GetHumanInventory().GetEntityInHands());
        if (!gun || gun.GetType() != kit.weapon || !gun.GetMagazine(0))
            return false;
        Print("[DSG.TEST] kit " + kit.weapon);
        GetGame().ObjectDelete(subject);
        return true;
    }

    int Defence()
    {
        int count = 0;
        foreach (string key, DSGSeat member : m_Seats)
        {
            if (member.defender)
                count++;
        }
        return count;
    }

    Building gatehouse;

    bool Obstruction(vector pos, vector size)
    {
        array<Object> ignore = new array<Object>;
        array<Object> hits = new array<Object>;
        if (!GetGame().IsBoxCollidingGeometry(pos, "0 0 0", size, ObjIntersectGeom, ObjIntersectNone, ignore, hits))
            return false;
        foreach (Object hit : hits)
        {
            if (hit)
                Print(string.Format("[DSG.GEO] %1 hits %2 at %3", pos, hit.GetType(), hit.GetPosition()));
        }
        return true;
    }

    bool Geometry()
    {
        array<Object> scene = new array<Object>;
        array<CargoBase> proxies = new array<CargoBase>;
        GetGame().GetObjectsAtPosition("512 38 512", 735, scene, proxies);
        int doors = 0;
        int apartments = 0;
        int brick = 0;
        int wood = 0;
        int wallCount = 0;
        int bad = 0;
        foreach (Object obj : scene)
        {
            if (!obj)
                continue;
            Building building = Building.Cast(obj);
            if (building && building.GetDoorCount() > 0)
            {
                doors += building.GetDoorCount();
                if (obj.GetType() == "Land_Tenement_Small")
                    apartments++;
                if (obj.GetType() == "Land_House_2B01")
                    brick++;
                if (obj.GetType() == "Land_House_2W01")
                    wood++;
                if (!gatehouse && obj.GetType() == "Land_Mil_Guardhouse1" && !building.IsDoorLocked(0))
                {
                    gatehouse = building;
                    gatehouse.OpenDoor(0);
                }
            }
            bool wall = obj.GetType() == "StaticObj_Wall_IndCnc_4";
            if (wall)
                wallCount++;
        }
        int hits = 0;
        foreach (DSGPlacement part : m_Arena.objects)
        {
            if (part.kind != "StaticObj_Wall_IndCnc_4")
                continue;
            vector face = Vector(part.x,39.4,part.z);
            vector across = "0 0 2";
            if (part.yaw == 90)
                across = "2 0 0";
            vector contact;
            vector normal;
            int component;
            for (int point = -1; point <= 1; point++)
            {
                vector test = face + Vector(point * 2.95,0,0);
                if (part.yaw == 90)
                    test = face + Vector(0,0,point * 2.95);
                if (DayZPhysics.RaycastRV(test - across,test + across,contact,normal,component,null,null,null,false,false,ObjIntersectGeom))
                    hits++;
            }
        }
        Print(string.Format("[DSG.TEST] panel hits=%1",hits));
        array<vector> gates = {"476 39 584","533 39 440","602 39 548","422 39 491"};
        foreach (vector at : gates)
        {
            if (Obstruction(at,"2 1.7 2"))
                bad++;
        }
        array<vector> offsets = {"0 0 0","2 0 0","-2 0 0","0 0 2","0 0 -2"};
        foreach (vector offset : offsets)
        {
            foreach (array<float> a : m_Arena.attackers)
            {
                if (Obstruction(Vector(a[0],39,a[1])+offset,"0.8 1.8 0.8"))
                    bad++;
            }
            foreach (array<float> d : m_Arena.defenders)
            {
                if (Obstruction(Vector(d[0],39,d[1])+offset,"0.8 1.8 0.8"))
                    bad++;
            }
        }
        Print(string.Format("[DSG.TEST] walls=%1 blocked=%2 apartments=%3 brick=%4 wood=%5 doors=%6",wallCount,bad,apartments,brick,wood,doors));
        return gatehouse && wallCount == 109 && hits == 3 * wallCount && bad == 0 && apartments == 2 && brick == 1 && wood == 1;
    }

    void Probe()
    {
        if (finished)
            return;
        int now = GetGame().GetTime();
        if (!m_Operational || now > waitUntil)
        {
            Fail("server not ready or stalled");
            return;
        }
        DSGSeat seat;
        int i;
        if (step == 0)
        {
            // Force rain, then fog, without changing the gameplay draw stream.
            m_WeatherDraw.state = 2;
            GetGame().GetWorld().SetDate(2012, 6, 9, 23, 0);
            KeepDaylight();
            int year, month, day, hour, minute;
            GetGame().GetWorld().GetDate(year, month, day, hour, minute);
            if (hour != 12)
            {
                Fail("lobby daylight guard");
                return;
            }
            string world;
            GetGame().GetWorldName(world);
            float y = GetGame().SurfaceY(512, 512);
            Print(string.Format("[DSG.TEST] world=%1 y=%2 ready=%3", world, y, m_Operational));
            world.ToLower();
            if (world != "sirocco" || Math.AbsFloat(y - 38) > 0.2 || m_Arena.objects.Count() != 1044)
            {
                Fail("world mismatch");
                return;
            }
            if (!Geometry())
            {
                Fail("collision, gates or spawns");
                return;
            }
            DSGClock tie = new DSGClock();
            tie.Tick(0, 1, 0, 10, 100, 10);
            tie.Tick(1, 0, 0, 10, 100, 10);
            if (tie.phase != 0)
            {
                Fail("countdown did not cancel");
                return;
            }
            tie.Tick(10, 3, 0, 10, 100, 10);
            tie.Tick(20, 3, 0, 10, 100, 10);
            tie.Tick(120, 3, 0, 10, 100, 10);
            if (tie.outcome != 1 || tie.DefenceSize(4) != 4 || tie.DefenceSize(6) != 5)
            {
                Fail("tie or team rules");
                return;
            }
            Print("[DSG.TEST] countdown, tie and team rules passed");
            int slot = 10;
            foreach (DSGKit a : m_Rules.attackers)
            {
                if (!KitCheck(a,slot))
                {
                    Fail("attacker kit " + a.weapon);
                    return;
                }
                slot++;
            }
            foreach (DSGKit d : m_Rules.defenders)
            {
                if (!KitCheck(d,slot))
                {
                    Fail("defender kit " + d.weapon);
                    return;
                }
                slot++;
            }
            m_Rules.countdownSeconds = 1;
            m_Rules.roundSeconds = 15;
            m_Rules.resultSeconds = 1;
            m_Rules.respawnSeconds = 2;
            m_Rules.respawnMode = "wave";
            m_Draw.state = 41;
            for (i = 0; i < 6; i++)
                roster.Insert(Actor(i));
            step++;
        }
        else if (step == 1 && m_Clock.phase == 2)
        {
            if (GetGame().GetWeather().GetRain().GetActual() < 0.34 || GetGame().GetWeather().GetOvercast().GetActual() < 0.6)
            {
                Fail("rainy first round");
                return;
            }
            if (Defence() != 5 || m_Seats.Count() != 6)
            {
                Fail("expected 1 attacker and 5 defenders");
                return;
            }
            for (i = 0; i < 6; i++)
            {
                seat = m_Seats.Get(UserKey(roster[i]));
                if (seat.defender)
                    target = i;
            }
            Print("[DSG.TEST] six deployed, 5 defenders and 1 attacker");
            casualty = roster[target];
            deathAt = now;
            casualty.SetHealth("", "Health", 0);
            step++;
        }
        else if (step == 2 && now >= deathAt + 300)
        {
            seat = m_Seats.Get(UserKey(roster[target]));
            if (seat.defender || seat.due < 0 || Defence() != 4)
            {
                Fail("confirmed death did not convert defender");
                return;
            }
            deadline = seat.due;
            if (deadline <= deathAt || deadline > deathAt + 2200 || (deadline - m_Clock.start) % 2000 != 0)
            {
                Fail("not on wave boundary");
                return;
            }
            roster[target] = Actor(target);
            step++;
        }
        else if (step == 3)
        {
            seat = m_Seats.Get(UserKey(roster[target]));
            if (!seat.deployed)
                return;
            if (now < deadline || seat.defender || !seat.body.GetHumanInventory().GetEntityInHands() || seat.body.FindAttachmentBySlotName("Vest"))
            {
                Fail("wave conversion loadout");
                return;
            }
            Print("[DSG.TEST] converted and redeployed on wave");
            survivor = seat.body;
            survivorBloodType = survivor.GetStatBloodType().Get();
            survivor.SetHealth("", "Health", 65);
            survivor.SetHealth("", "Blood", 4200);
            survivor.SetHealth("", "Shock", 70);
            survivor.SetBrokenLegs(eBrokenLegs.BROKEN_LEGS);
            survivor.GetBleedingManagerServer().DebugActivateBleedingSource(0);
            survivor.GetStatToxicity().Set(25);
            survivor.InsertAgent(eAgents.CHOLERA, 500);
            if (!survivor.GetBleedingSourceCount() || !survivor.GetSingleAgentCount(eAgents.CHOLERA) || survivor.GetHealth("LeftLeg", "Health") > 1)
            {
                Fail("survivor injury and sickness fixture");
                return;
            }
            dropped = GetGame().CreateObjectEx("BandageDressing", "512 38 512", ECE_PLACE_ON_SURFACE);
            foreach (string uid, DSGSeat defender : m_Seats)
            {
                if (defender.defender)
                    defender.body.SetHealth("", "Health", 0);
            }
            step++;
        }
        else if (step == 4 && m_Clock.phase == 3)
        {
            if (m_Clock.outcome != 1)
            {
                Fail("elimination result");
                return;
            }
            ReportTicks();
            if (!gatehouse || !gatehouse.IsDoorOpened(0) || !dropped)
            {
                Fail("door or loose inventory fixture");
                return;
            }
            Print(string.Format("[DSG.TEST] door=%1 open=%2",gatehouse.GetType(),gatehouse.IsDoorOpened(0)));
            gatehouse.CloseDoor(0);
            Print("[DSG.TEST] elimination win");
            for (i = 0; i < 6; i++)
            {
                if (!roster[i].IsAlive())
                    roster[i] = Actor(i);
            }
            m_Rules.respawnMode = "cooldown";
            m_Rules.roundSeconds = 7;
            step++;
        }
        else if (step == 5 && m_Clock.phase == 2 && m_Clock.roundNumber == 2)
        {
            if (GetGame().GetWeather().GetFog().GetActual() < 0.17 || GetGame().GetWeather().GetRain().GetActual() > 0.01)
            {
                Fail("foggy second round or stale rain");
                return;
            }
            if (dropped || casualty || Defence() != 5 || !gatehouse.IsDoorClosed(0))
            {
                Fail("loose item or roster survived reset");
                return;
            }
            Print("[DSG.TEST] round two, cleanup and reassignment");
            if (!survivor || !survivor.IsAlive() || survivor.GetHealth01("", "Health") < 1 || survivor.GetHealth01("", "Blood") < 1 || survivor.GetHealth01("", "Shock") < 1)
            {
                Fail("survivor vitals after reset");
                return;
            }
            if (survivor.GetHealth01("LeftLeg", "Health") < 1 || survivor.GetBrokenLegs() != eBrokenLegs.NO_BROKEN_LEGS || survivor.GetBleedingSourceCount() || survivor.IsUnconscious())
            {
                Fail("survivor injuries after reset");
                return;
            }
            if (survivor.GetSingleAgentCount(eAgents.CHOLERA) || survivor.HasDisease() || survivor.GetStatToxicity().Get() || survivor.GetStatBloodType().Get() != survivorBloodType)
            {
                Fail("survivor illness or changed blood type after reset");
                return;
            }
            Print("[DSG.TEST] survivor health restored");
            for (i = 0; i < 6; i++)
            {
                seat = m_Seats.Get(UserKey(roster[i]));
                if (seat.defender)
                    forfeitedSlot = i;
            }
            GetGame().ObjectDelete(roster[forfeitedSlot]);
            roster[forfeitedSlot] = null;
            roster.Insert(Actor(6));
            step++;
        }
        else if (step == 6 && m_Seats.Contains("test6"))
        {
            seat = m_Seats.Get("test6");
            if (!seat || seat.deployed || seat.due <= now || seat.defender)
            {
                Fail("late join bypassed cooldown");
                return;
            }
            DSGSeat absent = m_Seats.Get("test" + forfeitedSlot.ToString());
            if (seat.slot != absent.slot || vector.Distance(seat.body.GetPosition(), HoldingPoint(seat.slot)) > 2)
            {
                Fail("late join did not reuse vacant field position");
                return;
            }
            if (absent.defender || absent.deployed || absent.due <= now || Defence() != 4)
            {
                Fail("disconnected defender kept a life");
                return;
            }
            forfeitedDue = absent.due;
            target = seat.due;
            GetGame().ObjectDelete(roster[6]);
            roster[6] = null;
            leaveAt = now;
            step++;
        }
        else if (step == 7 && now >= leaveAt + 400)
        {
            roster[forfeitedSlot] = Actor(forfeitedSlot);
            roster[6] = Actor(6);
            step++;
        }
        else if (step == 8)
        {
            seat = m_Seats.Get("test6");
            if (seat.defender || (!seat.deployed && seat.due != target) || (seat.deployed && now < target))
            {
                Fail("rejoin changed cooldown");
                return;
            }
            DSGSeat returning = m_Seats.Get("test" + forfeitedSlot.ToString());
            if (seat.body && returning.body && seat.slot == returning.slot)
            {
                Fail("reconnecting players shared a field position");
                return;
            }
            if (returning.defender || (!returning.deployed && returning.due != forfeitedDue) || (returning.deployed && now < forfeitedDue))
            {
                Fail("reconnecting defender regained benefits");
                return;
            }
            if (!seat.deployed || !returning.deployed)
                return;
            if (returning.body.FindAttachmentBySlotName("Vest") || returning.lastStatus.IndexOf("ATTACK") != 0)
            {
                Fail("stale kit or HUD after rejoin");
                return;
            }
            Print("[DSG.TEST] disconnected defender returned as attacker");
            Print("[DSG.TEST] late join and reconnect retained cooldown");
            step++;
        }
        else if (step == 9 && m_Clock.phase == 3)
        {
            if (m_Clock.outcome != 2)
            {
                Fail("timeout result");
                return;
            }
            ReportTicks();
            Print("[DSG.TEST] timeout win");
            step++;
        }
        else if (step == 10 && m_Clock.phase == 4)
        {
            if (m_Seats.Count() != 0 || Defence() != 0)
            {
                Fail("second cleanup");
                return;
            }
            foreach (PlayerBase subject : roster)
            {
                if (subject)
                    GetGame().ObjectDelete(subject);
            }
            Print("[DSG.TEST] PASS");
            finished = true;
            GetGame().RequestExit(0);
        }
    }
}
