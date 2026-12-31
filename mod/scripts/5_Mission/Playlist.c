class DSGFlagSettings
{
    int raiseSeconds = 10;
    int lowerSeconds = 10;
    int holdSeconds = 120;
    bool overtime = true;

    bool Valid()
    {
        return raiseSeconds >= 1 && raiseSeconds <= 600 && lowerSeconds >= 1 && lowerSeconds <= 600 && holdSeconds >= 1 && holdSeconds <= 7200;
    }
}

class DSGMode
{
    string type;
    bool enabled = true;
    int roundsPerRotation = 1;
    int minimumPlayers = 1;
    int roundSeconds = 900;
    int attackDelaySeconds = 30;
    int respawnSeconds = 30;
    ref array<string> arenas = new array<string>;
    ref DSGWaveSettings ai = new DSGWaveSettings;
    ref DSGFlagSettings flag = new DSGFlagSettings;

    bool Breach()
    {
        return type == "KMUCBreach";
    }

    bool Town()
    {
        return type == "TownAssault";
    }

    bool Valid()
    {
        if (roundsPerRotation < 1 || roundsPerRotation > 100 || minimumPlayers < 1 || minimumPlayers > 32)
            return false;
        if (!arenas || roundSeconds < 1 || roundSeconds > 7200 || attackDelaySeconds < 0 || attackDelaySeconds > 600)
            return false;
        if (Breach())
            return minimumPlayers >= 2 && !arenas.Count();
        if (Town())
            return minimumPlayers >= 2 && respawnSeconds >= 0 && respawnSeconds <= 600 && flag && flag.Valid();
        return type == "CompoundDefense" && ai && ai.Valid();
    }
}

class DSGAssaultProfile
{
    ref array<ref DSGMode> missions;
    // Pre-rotation server profiles have only these two fields.
    ref DSGWaveSettings ai = new DSGWaveSettings;
    int attackDelaySeconds = 30;
}

class DSGEntry
{
    ref DSGMode mode;
    ref array<ref DSGMap> maps = new array<ref DSGMap>;
    int cursor;

    bool Eligible(DSGMap arena)
    {
        if (!mode.Town())
            return true;
        if (!arena.flag || arena.flag.Count() != 2 || arena.routes.Count() < 2)
            return false;
        return arena.sealLane >= 0 && arena.sealLane < arena.routes.Count();
    }

    bool Resolve(DSGRotation rotation)
    {
        if (mode.Breach())
        {
            maps.Insert(new DSGBreach);
            return true;
        }
        if (!mode.arenas.Count())
        {
            foreach (DSGMap arena : rotation.arenas)
            {
                if (Eligible(arena))
                    maps.Insert(arena);
            }
        }
        foreach (string name : mode.arenas)
        {
            DSGMap match = null;
            foreach (DSGMap candidate : rotation.arenas)
            {
                if (candidate.name == name)
                    match = candidate;
            }
            if (!match || maps.Find(match) >= 0 || !Eligible(match))
            {
                Error("[DSG] Unknown, duplicate or ineligible arena for " + mode.type + " " + name);
                return false;
            }
            maps.Insert(match);
        }
        return maps.Count() > 0;
    }
}

// Keep runtime cursors separate from the operator's JSON. A cancelled
// countdown never consumes an arena or a round in the sequence.
class DSGPlaylist
{
    ref array<ref DSGEntry> entries = new array<ref DSGEntry>;
    int current;
    int played;
    DSGMap previous;

    bool Load(DSGConfig rules, DSGRotation rotation)
    {
        string path = "$profile:DSG-Compound-Assault.json";
        if (!FileExist(path) && !CopyFile("$mission:default-profile.json", path))
        {
            Error("[DSG] Cannot create " + path);
            return false;
        }
        // Enforce can materialize an omitted array as an empty array.
        // Distinguish a legacy profile from an explicitly empty playlist.
        FileHandle handle = OpenFile(path, FileMode.READ);
        if (!handle)
        {
            Error("[DSG] Cannot read " + path);
            return false;
        }
        string contents;
        ReadFile(handle, contents, 1000000);
        CloseFile(handle);
        return Parse(contents, rules, rotation);
    }

    bool Parse(string contents, DSGConfig rules, DSGRotation rotation)
    {
        DSGAssaultProfile profile = new DSGAssaultProfile;
        string reason;
        if (!JsonFileLoader<DSGAssaultProfile>.LoadData(contents, profile, reason) || !profile)
        {
            Error("[DSG] Invalid server profile " + reason);
            return false;
        }
        if (!contents.Contains("\"missions\""))
        {
            DSGMode legacy = new DSGMode;
            legacy.type = "CompoundDefense";
            legacy.ai = profile.ai;
            legacy.attackDelaySeconds = profile.attackDelaySeconds;
            legacy.roundSeconds = rules.roundSeconds;
            profile.missions = new array<ref DSGMode>;
            profile.missions.Insert(legacy);
            Print("[DSG] Legacy profile, Compound Defense only");
        }
        if (!profile.missions || !profile.missions.Count())
        {
            Error("[DSG] Empty missions array in server profile");
            return false;
        }
        foreach (int index, DSGMode mode : profile.missions)
        {
            if (!mode || !mode.Valid())
            {
                Error("[DSG] Invalid mission type or settings at missions[" + index.ToString() + "]");
                return false;
            }
            DSGEntry entry = new DSGEntry;
            entry.mode = mode;
            if (!entry.Resolve(rotation))
            {
                Error("[DSG] Check eligible arenas for " + mode.type);
                return false;
            }
            if (!mode.enabled)
                continue;
            if (mode.Town() && !rules.HasTownRoles())
            {
                Error("[DSG] TownAssault requires Seal and all four Habibi roles in assault.json");
                return false;
            }
            entries.Insert(entry);
        }
        if (!entries.Count())
            Error("[DSG] Enable at least one mission in server profile");
        return entries.Count() > 0;
    }

    DSGEntry Select(int population)
    {
        int best = current;
        for (int i = 0; i < entries.Count(); i++)
        {
            int index = (current + i) % entries.Count();
            if (entries[index].mode.minimumPlayers <= population)
                return entries[index];
            if (entries[index].mode.minimumPlayers < entries[best].mode.minimumPlayers)
                best = index;
        }
        return entries[best];
    }

    DSGMap Arena(DSGEntry entry)
    {
        int index = entry.cursor;
        if (entry.maps[index] == previous)
            index = (index + 1) % entry.maps.Count();
        return entry.maps[index];
    }

    void Complete(DSGEntry entry, DSGMap arena)
    {
        previous = arena;
        entry.cursor = (entry.maps.Find(arena) + 1) % entry.maps.Count();
        int index = entries.Find(entry);
        if (current != index)
            played = 0;
        current = index;
        played++;
        if (played >= entry.mode.roundsPerRotation)
        {
            played = 0;
            current = (current + 1) % entries.Count();
        }
    }
}
