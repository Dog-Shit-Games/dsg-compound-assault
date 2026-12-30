class DSGKit
{
    int weight;
    ref array<string> clothes;
    ref array<string> attachments;
    string weapon;
    string magazine;
    int spares;

    bool Valid()
    {
        if (!clothes || clothes.Count() == 0 || weight < 1 || weight > 10000 || spares < 0 || spares > 6)
            return false;
        foreach (string piece : clothes)
        {
            if (piece == "" || !GetGame().ConfigIsExisting("CfgVehicles " + piece))
                return false;
        }
        if (!attachments)
            return false;
        foreach (string part : attachments)
        {
            if (part == "" || !GetGame().ConfigIsExisting("CfgVehicles " + part))
                return false;
        }
        TStringArray compatible = new TStringArray;
        GetGame().ConfigGetTextArray("CfgWeapons " + weapon + " magazines", compatible);
        return compatible.Find(magazine) >= 0 && GetGame().ConfigIsExisting("CfgMagazines " + magazine);
    }

    bool Issue(PlayerBase player, array<string> uniform = null)
    {
        if (!uniform)
            uniform = clothes;
        foreach (string piece : uniform)
        {
            if (!player.GetInventory().CreateAttachment(piece))
                return false;
        }
        Weapon_Base gun = Weapon_Base.Cast(player.GetHumanInventory().CreateInHands(weapon));
        if (!gun || !gun.SpawnAmmo(magazine))
            return false;
        foreach (string part : attachments)
        {
            if (!gun.GetInventory().CreateAttachment(part))
                return false;
        }
        for (int i = 0; i < spares; i++)
        {
            Magazine spare = Magazine.Cast(player.GetInventory().CreateInInventory(magazine));
            if (!spare)
                return false;
            spare.ServerSetAmmoCount(spare.GetAmmoMax());
        }
        return player.GetInventory().CreateInInventory("BandageDressing") != null;
    }
}

class DSGConfig
{
    int countdownSeconds;
    int roundSeconds;
    int resultSeconds;
    int respawnSeconds;
    string respawnMode;
    int seed;
    ref array<ref DSGKit> attackers;
    ref array<ref DSGKit> defenders;

    bool KitsOK(array<ref DSGKit> pool)
    {
        if (!pool || pool.Count() == 0 || pool.Count() > 100)
            return false;
        foreach (DSGKit kit : pool)
        {
            if (!kit || !kit.Valid())
                return false;
        }
        return true;
    }

    bool Valid()
    {
        if (countdownSeconds < 1 || countdownSeconds > 600 || roundSeconds < 1 || roundSeconds > 7200)
            return false;
        if (respawnSeconds < 1 || respawnSeconds > 600 || resultSeconds < 1 || resultSeconds > 600)
            return false;
        if (respawnMode != "wave" && respawnMode != "cooldown")
            return false;
        return seed >= 0 && seed < 2147483647 && KitsOK(attackers) && KitsOK(defenders);
    }

    DSGKit Choose(bool defence, DSGDraw draw)
    {
        array<ref DSGKit> pool = attackers;
        if (defence)
            pool = defenders;
        int total = 0;
        foreach (DSGKit kit : pool)
            total += kit.weight;
        int ticket = draw.Next(total);
        foreach (DSGKit option : pool)
        {
            ticket -= option.weight;
            if (ticket < 0)
                return option;
        }
        return null;
    }
}

class DSGRoute
{
    string gate;
    int spawn;
    ref array<float> aiStart;
    ref array<ref array<float>> points;
}

class DSGMap
{
    string name;
    ref array<float> center;
    float cleanupRadius;
    ref array<ref array<float>> attackers;
    ref array<ref array<float>> defenders;
    ref array<float> staging;
    ref array<ref DSGRoute> routes;

    bool PointOK(array<float> point)
    {
        if (!point || point.Count() != 2)
            return false;
        float size = GetGame().GetWorld().GetWorldSize();
        return point[0] > 0 && point[0] < size && point[1] > 0 && point[1] < size;
    }

    bool Valid()
    {
        if (name == "" || !PointOK(center) || !PointOK(staging) || cleanupRadius < 1 || cleanupRadius > 750)
            return false;
        if (!attackers || !defenders || !routes || attackers.Count() < 1 || defenders.Count() < 1 || routes.Count() < 1 || routes.Count() > 4)
            return false;
        foreach (array<float> a : attackers)
        {
            if (!PointOK(a))
                return false;
        }
        foreach (array<float> d : defenders)
        {
            if (!PointOK(d))
                return false;
        }
        foreach (DSGRoute route : routes)
        {
            if (!route || route.spawn < 0 || route.spawn >= attackers.Count() || !route.points || route.points.Count() < 2)
                return false;
            if (route.aiStart && !PointOK(route.aiStart))
                return false;
            foreach (array<float> point : route.points)
            {
                if (!PointOK(point))
                    return false;
            }
        }
        return true;
    }

    vector Ground(float x, float z)
    {
        return Vector(x, GetGame().SurfaceY(x, z) + 0.15, z);
    }
}

class DSGRotation
{
    ref array<ref DSGMap> arenas;

    bool Valid()
    {
        if (!arenas || arenas.Count() < 2)
            return false;
        array<string> names = new array<string>;
        foreach (DSGMap arena : arenas)
        {
            if (!arena || !arena.Valid() || names.Find(arena.name) >= 0)
                return false;
            names.Insert(arena.name);
        }
        return true;
    }
}
