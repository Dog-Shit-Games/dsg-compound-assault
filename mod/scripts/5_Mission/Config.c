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
    int smallLobbyMax;
    int smallRatio;
    int largeRatio;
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
        if (smallLobbyMax < 3 || smallLobbyMax > 128 || smallRatio < 2 || largeRatio < 2 || smallRatio > 100 || largeRatio > 100)
            return false;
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

class DSGPlacement
{
    string kind;
    float x;
    float z;
    float yaw;
}

class DSGMap
{
    ref array<ref DSGPlacement> objects;
    ref array<ref array<float>> attackers;
    ref array<ref array<float>> defenders;
    ref array<float> staging;

    bool PointOK(array<float> point)
    {
        return point && point.Count() == 2 && point[0] > 0 && point[0] < 1024 && point[1] > 0 && point[1] < 1024;
    }

    bool Valid()
    {
        if (!objects || !attackers || !defenders || !PointOK(staging))
            return false;
        if (objects.Count() < 1 || attackers.Count() < 1 || defenders.Count() < 1)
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
        foreach (DSGPlacement obj : objects)
        {
            if (!obj || obj.kind == "" || obj.x <= 0 || obj.x >= 1024 || obj.z <= 0 || obj.z >= 1024)
                return false;
            if (!GetGame().ConfigIsExisting("CfgVehicles " + obj.kind))
            {
                Print("[DSG] Unknown object " + obj.kind);
                return false;
            }
        }
        return true;
    }

    vector Ground(float x, float z)
    {
        return Vector(x, GetGame().SurfaceY(x, z) + 0.15, z);
    }

    bool Assemble()
    {
        bool navigation = GetGame().ConfigIsExisting("CfgPatches DSG_Sirocco_AI");
        foreach (DSGPlacement row : objects)
        {
            Object obj = GetGame().CreateObjectEx(row.kind, Ground(row.x, row.z), ECE_SETUP | ECE_PLACE_ON_SURFACE | ECE_NOLIFETIME | ECE_NOPERSISTENCY_WORLD);
            if (!obj)
            {
                Print("[DSG] Failed to place " + row.kind);
                return false;
            }
            obj.SetOrientation(Vector(row.yaw, 0, 0));
            // World-space static models use their centre as the pivot.
            // Seat them just below grade instead of burying half the mesh.
            if (row.kind.IndexOf("StaticObj_") == 0)
            {
                vector box[2];
                if (!obj.GetCollisionBox(box))
                {
                    Print("[DSG] No collision bounds for " + row.kind);
                    return false;
                }
                float grade = GetGame().SurfaceY(row.x, row.z);
                obj.SetPosition(Vector(row.x, grade - box[0][1] - 0.07, row.z));
            }
            else
                obj.PlaceOnSurface();
            if (navigation)
                obj.SetAffectPathgraph(true, false);
        }
        Print(string.Format("[DSG] Loaded arena objects: %1", objects.Count()));
        return true;
    }
}
