// KMUC is a multi-level interior. Never project its positions onto terrain.
class DSGBreach : DSGMap
{
    vector entrance = "7050.219 573.363 11619.488";
    vector objective = "7075 573.52 11620";
    Jmc_Security_Door door;
    ref array<vector> outside = {};
    ref array<vector> inside = {};
    ref array<vector> plan = {};

    void DSGBreach()
    {
        name = "KMUC";
        staging = {13460, 9874}; // Existing Military lobby, away from the tunnel.
        cleanupRadius = 250;
        for (int x = 7040; x <= 7046; x += 2)
        {
            for (int z = 11615; z <= 11625; z += 2)
                outside.Insert(Vector(x, 573.51, z));
        }
        for (int i = 7070; i <= 7078; i += 2)
        {
            for (int j = 11619; j <= 11623; j += 2)
                inside.Insert(Vector(i, 573.67, j));
        }
        for (int a = 7084; a <= 7088; a += 2)
        {
            for (int b = 11618; b <= 11624; b += 2)
                inside.Insert(Vector(a, 573.67, b));
        }
    }

    bool FindDoor()
    {
        array<Object> nearby = {};
        array<CargoBase> proxies = {};
        GetGame().GetObjectsAtPosition(entrance, 3, nearby, proxies);
        foreach (Object obj : nearby)
        {
            if (Class.CastTo(door, obj))
                return true;
        }
        return false;
    }

    bool Clear(vector pos)
    {
        array<Object> ignore = {};
        array<Object> hits = {};
        if (GetGame().IsBoxCollidingGeometry(pos + "0 0.95 0", "0 0 0", "1.5 2 1.5", ObjIntersectGeom, ObjIntersectNone, ignore, hits))
            return false;
        // Check the floor underneath the feet and each corner, not the ceiling.
        array<vector> offsets = {"0 0 0", "-0.5 0 -0.5", "0.5 0 -0.5", "-0.5 0 0.5", "0.5 0 0.5"};
        foreach (vector offset : offsets)
        {
            vector foot = pos + offset;
            vector hit, normal;
            int component;
            if (!DayZPhysics.RaycastRV(foot + "0 0.3 0", foot - "0 0.4 0", hit, normal, component, null, null, null, false, false, ObjIntersectGeom))
                return false;
            if (Math.AbsFloat(hit[1] - (pos[1] - 0.15)) > 0.08)
                return false;
        }
        return true;
    }

    bool Reserve(DSGMissionBase mission, array<vector> pool, int first, int count)
    {
        for (int i = 0; i < pool.Count(); i++)
        {
            vector pos = pool[(first + i) % pool.Count()];
            if (mission.Occupied(pos) || !Clear(pos))
                continue;
            bool available = true;
            foreach (vector other : plan)
            {
                if (vector.Distance(pos, other) < 2)
                    available = false;
            }
            if (!available)
                continue;
            plan.Insert(pos);
            count--;
            if (!count)
                return true;
        }
        return false;
    }

    bool Prepare(DSGMissionBase mission, DSGDraw draw, int opfor, int us)
    {
        plan.Clear();
        if (!FindDoor() || !Reserve(mission, inside, draw.Next(inside.Count()), opfor) || !Reserve(mission, outside, draw.Next(outside.Count()), us))
        {
            plan.Clear();
            return false;
        }
        door.DSGReset(true);
        return true;
    }

    void Reset()
    {
        if (door && door.m_DSGBreach)
            door.DSGReset(false);
        plan.Clear();
    }

    bool InZone(PlayerBase player)
    {
        vector pos = player.GetPosition();
        return !player.IsUnconscious() && Math.AbsFloat(pos[1] - objective[1]) < 1.5 && vector.Distance(pos, objective) <= 4;
    }
}
