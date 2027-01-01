class DSGMount
{
    string parent;
    string item;
}

class DSGSidearm
{
    string weapon;
    string magazine;
    int spares;
    string holster;
    string suppressor;
}

class DSGKit
{
    string role;
    int weight;
    ref array<string> clothes;
    ref array<string> attachments;
    ref array<ref DSGMount> mounts;
    ref array<string> cargo;
    string weapon;
    string magazine;
    int spares;
    bool brawler;
    ref DSGSidearm sidearm;

    // DayZ can instantiate an empty object for an omitted JSON field.
    bool HasSidearm()
    {
        return sidearm && (sidearm.weapon != "" || sidearm.magazine != "" || sidearm.holster != "" || sidearm.suppressor != "" || sidearm.spares != 0);
    }

    bool Valid()
    {
        if (!clothes || clothes.Count() == 0 || weight < 1 || weight > 10000 || spares < 0 || spares > 11)
            return false;
        if (role == "" || !attachments || !mounts || !cargo)
            return false;
        array<string> parents = new array<string>;
        foreach (string piece : clothes)
        {
            if (piece == "" || (!GetGame().ConfigIsExisting("CfgVehicles " + piece) && !GetGame().ConfigIsExisting("CfgWeapons " + piece)))
                return false;
            parents.Insert(piece);
        }
        foreach (string part : attachments)
        {
            if (part == "" || !GetGame().ConfigIsExisting("CfgVehicles " + part))
                return false;
            parents.Insert(part);
        }
        foreach (DSGMount mount : mounts)
        {
            if (!mount || parents.Find(mount.parent) < 0 || mount.item == "" || !GetGame().ConfigIsExisting("CfgVehicles " + mount.item))
                return false;
            parents.Insert(mount.item);
        }
        foreach (string supply : cargo)
        {
            if (supply == "" || (!GetGame().ConfigIsExisting("CfgVehicles " + supply) && !GetGame().ConfigIsExisting("CfgMagazines " + supply)))
                return false;
        }
        if (HasSidearm())
        {
            if (brawler || sidearm.spares < 0 || sidearm.spares > 11)
                return false;
            if (sidearm.holster != "" && parents.Find(sidearm.holster) < 0)
                return false;
            if (sidearm.suppressor != "" && !GetGame().ConfigIsExisting("CfgVehicles " + sidearm.suppressor))
                return false;
            if (!Compatible(sidearm.weapon, sidearm.magazine))
                return false;
        }
        if (brawler)
            return weapon != "" && GetGame().ConfigIsExisting("CfgVehicles " + weapon) && magazine == "" && spares == 0 && !attachments.Count() && !mounts.Count();
        if (magazine.IndexOf("Ammo_") == 0)
        {
            TStringArray ammo = new TStringArray;
            GetGame().ConfigGetTextArray("CfgWeapons " + weapon + " chamberableFrom", ammo);
            return ammo.Find(magazine) >= 0 && GetGame().ConfigIsExisting("CfgMagazines " + magazine);
        }
        return Compatible(weapon, magazine);
    }

    bool Compatible(string gunName, string magName)
    {
        TStringArray compatible = new TStringArray;
        GetGame().ConfigGetTextArray("CfgWeapons " + gunName + " magazines", compatible);
        return compatible.Find(magName) >= 0 && GetGame().ConfigIsExisting("CfgMagazines " + magName);
    }

    bool Prepare(EntityAI entity, string name)
    {
        if (!entity)
        {
            Print("[DSG] Cannot issue " + name + " for " + weapon);
            return false;
        }
        Magazine mag = Magazine.Cast(entity);
        if (mag)
            mag.ServerSetAmmoCount(mag.GetAmmoMax());
        else if (name == "Battery9V")
            entity.GetCompEM().SetEnergy(entity.GetCompEM().GetEnergyMax());
        else if (name == "BandageDressing")
            ItemBase.Cast(entity).SetQuantityMax();
        return true;
    }

    bool Issue(PlayerBase player, bool botCargo = false)
    {
        // Resolve each mount against this deployment only, in configuration order.
        array<EntityAI> pouches = new array<EntityAI>;
        map<string, EntityAI> parents = new map<string, EntityAI>;
        foreach (string piece : clothes)
        {
            EntityAI worn = player.GetInventory().CreateAttachment(piece);
            if (!Prepare(worn, piece))
                return false;
            // Shoulder weapons with internal magazines use the first compatible loose ammo.
            Weapon_Base shoulder = Weapon_Base.Cast(worn);
            if (shoulder && shoulder.HasInternalMagazine(0))
            {
                TStringArray compatible = new TStringArray;
                GetGame().ConfigGetTextArray("CfgWeapons " + piece + " chamberableFrom", compatible);
                foreach (string ammo : cargo)
                {
                    if (compatible.Find(ammo) >= 0)
                    {
                        if (!shoulder.SpawnAmmo(ammo))
                            return false;
                        break;
                    }
                }
                if (shoulder.IsChamberEmpty(0) || shoulder.GetInternalMagazineCartridgeCount(0) != shoulder.GetInternalMagazineMaxCartridgeCount(0))
                    return false;
            }
            parents.Set(piece, worn);
        }
        if (brawler)
        {
            ItemBase melee = ItemBase.Cast(player.GetHumanInventory().CreateInHands(weapon));
            if (!melee || !melee.Expansion_IsMeleeWeapon())
                return false;
        }
        else if (!IssueFirearm(player, parents, pouches))
            return false;
        foreach (string supply : cargo)
        {
            EntityAI item = player.GetInventory().CreateInInventory(supply);
            // Player inventory search can skip nested vest storage.
            foreach (EntityAI pouch : pouches)
            {
                if (item)
                    break;
                item = pouch.GetInventory().CreateInInventory(supply);
            }
            // Only spare tools and lights may be omitted for AI. Primary
            // weapons, ammunition and player inventories remain mandatory.
            if (!Prepare(item, supply))
            {
                if (botCargo && (supply == "OrientalMachete" || supply == "Flashlight" || supply == "Roadflare"))
                    continue;
                return false;
            }
            if (supply == "Flashlight" && !Prepare(item.GetInventory().CreateAttachment("Battery9V"), "Battery9V"))
            {
                if (!botCargo)
                    return false;
                GetGame().ObjectDelete(item);
            }
        }
        return true;
    }

    bool IssueFirearm(PlayerBase player, map<string, EntityAI> parents, array<EntityAI> pouches)
    {
        Weapon_Base gun = Weapon_Base.Cast(player.GetHumanInventory().CreateInHands(weapon));
        if (!gun || !gun.SpawnAmmo(magazine))
            return false;
        // Chambering can consume a round from the fitted magazine.
        if (!gun.HasInternalMagazine(0) && !Prepare(gun.GetMagazine(0), magazine))
            return false;
        foreach (string part : attachments)
        {
            EntityAI accessory = gun.GetInventory().CreateAttachment(part);
            if (!Prepare(accessory, part))
                return false;
            parents.Set(part, accessory);
        }
        foreach (DSGMount mount : mounts)
        {
            EntityAI parent = parents.Get(mount.parent);
            if (!parent)
                return false;
            EntityAI child = parent.GetInventory().CreateAttachment(mount.item);
            if (!Prepare(child, mount.item))
                return false;
            parents.Set(mount.item, child);
            // Repeated pouches share a class name but have separate inventories.
            if (child.GetInventory().GetCargo())
                pouches.Insert(child);
        }
        if (HasSidearm())
        {
            EntityAI pistol;
            if (sidearm.holster != "")
                pistol = parents.Get(sidearm.holster).GetInventory().CreateAttachment(sidearm.weapon);
            else
                pistol = player.GetInventory().CreateInInventory(sidearm.weapon);
            Weapon_Base secondary = Weapon_Base.Cast(pistol);
            if (!secondary || !secondary.SpawnAmmo(sidearm.magazine))
                return false;
            if (sidearm.suppressor != "" && !Prepare(secondary.GetInventory().CreateAttachment(sidearm.suppressor), sidearm.suppressor))
                return false;
            if (!Prepare(secondary.GetMagazine(0), sidearm.magazine))
                return false;
        }
        if (!IssueSpares(player, magazine, spares))
            return false;
        return !HasSidearm() || IssueSpares(player, sidearm.magazine, sidearm.spares);
    }

    bool IssueSpares(PlayerBase player, string magName, int count)
    {
        for (int i = 0; i < count; i++)
        {
            if (!Prepare(player.GetInventory().CreateInInventory(magName), magName))
                return false;
        }
        return true;
    }
}

class DSGConfig
{
    int countdownSeconds;
    int roundSeconds;
    int resultSeconds;
    int seed;
    ref array<ref DSGKit> attackers;
    ref array<ref DSGKit> defenders;

    bool KitsOK(array<ref DSGKit> pool, bool attacking)
    {
        if (!pool || pool.Count() == 0 || pool.Count() > 100)
            return false;
        bool humanKit = false;
        foreach (DSGKit kit : pool)
        {
            if (!kit || !kit.Valid() || (kit.brawler && !attacking))
                return false;
            if (!kit.brawler)
            {
                if (attacking && kit.spares < 1)
                    return false;
                humanKit = true;
            }
        }
        return humanKit;
    }

    bool Valid()
    {
        if (countdownSeconds < 1 || countdownSeconds > 600 || roundSeconds < 1 || roundSeconds > 7200)
            return false;
        if (resultSeconds < 1 || resultSeconds > 600)
            return false;
        return seed >= 0 && seed < 2147483647 && KitsOK(attackers, true) && KitsOK(defenders, false);
    }

    // Town Assault draws exclusively from the five PR #53 roles.
    bool TownRole(DSGKit kit, bool opfor)
    {
        if (!opfor)
            return kit.role == "Seal";
        return kit.role == "Habibi" || kit.role == "Habibi 2" || kit.role == "Habibi 3" || kit.role == "Habibi 4";
    }

    bool HasTownRoles()
    {
        array<string> roles = new array<string>;
        foreach (DSGKit kit : attackers)
        {
            if (!kit.brawler && TownRole(kit, true) && roles.Find(kit.role) == -1)
                roles.Insert(kit.role);
        }
        foreach (DSGKit seal : defenders)
        {
            if (TownRole(seal, false) && roles.Count() == 4)
                return true;
        }
        return false;
    }

    DSGKit Choose(bool defence, DSGDraw draw, bool ai = false, bool town = false)
    {
        array<ref DSGKit> pool = attackers;
        if (defence != town)
            pool = defenders;
        int total = 0;
        foreach (DSGKit kit : pool)
        {
            if ((ai || !kit.brawler) && (!town || TownRole(kit, defence)))
                total += kit.weight;
        }
        if (!total)
            return null;
        int ticket = draw.Next(total);
        foreach (DSGKit option : pool)
        {
            if ((option.brawler && !ai) || (town && !TownRole(option, defence)))
                continue;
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
    ref array<ref array<float>> spawnPool;
    static const int POOL_SIZE = 16;
    ref array<ref array<float>> points;
}

class DSGMap
{
    string name;
    ref array<float> center;
    ref array<float> flag;
    int sealLane;
    float cleanupRadius;
    ref array<ref array<float>> attackers;
    ref array<ref array<float>> defenders;
    ref array<float> staging;
    ref array<ref DSGRoute> routes;

    array<float> RouteStart(int lane)
    {
        DSGRoute route = routes[lane];
        if (route.aiStart)
            return route.aiStart;
        return attackers[route.spawn];
    }

    vector AttackPoint(int lane, int slot)
    {
        DSGRoute route = routes[lane];
        if (route.spawnPool)
        {
            array<float> point = route.spawnPool[slot];
            return Ground(point[0], point[1]);
        }
        // Older custom rotations have only a route start. Bound the search
        // around it and apply the same runtime checks to every candidate.
        array<float> start = RouteStart(lane);
        int row = slot / 4;
        int column = slot % 4;
        return Ground(start[0] + 2 * column, start[1] - 2 * row);
    }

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
        if (flag && flag.Count() && !PointOK(flag))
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
            if (route.spawnPool)
            {
                if (route.spawnPool.Count() != DSGRoute.POOL_SIZE)
                    return false;
                foreach (array<float> candidate : route.spawnPool)
                {
                    if (!PointOK(candidate))
                        return false;
                }
            }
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
