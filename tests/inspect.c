ref DSGMap g_PreviewArena;
void Visit(float east, float north, vector look, string label)
{
    PlayerBase visitor = PlayerBase.Cast(GetGame().GetPlayer());
    vector pos = Vector(east, GetGame().SurfaceY(east, north) + 0.12, north);
    visitor.SetPosition(pos);
    visitor.SetDirection(look);
    Print("[DSG.PREVIEW] " + label + " " + pos.ToString());
}

void FinishInspection()
{
    GetGame().RequestExit(0);
}
void main()
{
    // No hive or Central Economy. This mission owns its roster and inventory.
    GetGame().GetWorld().SetDate(2012, 6, 9, 15, 20);
    Weather weather = GetGame().GetWeather();
    weather.MissionWeather(true);
    weather.GetOvercast().Set(0.05, 0, 86400);
    weather.GetRain().Set(0, 0, 86400);
    weather.GetFog().Set(0.025, 0, 86400);
    vector spawnPos = Vector(533, GetGame().SurfaceY(533,425) + 0.2, 425);
    PlayerBase visitor = PlayerBase.Cast(GetGame().CreatePlayer(null,"SurvivorM_Mirek",spawnPos,0,"NONE"));
    if (!visitor)
    {
        Error("[DSG.PREVIEW] No player");
        return;
    }
    GetGame().SelectPlayer(null,visitor);
    visitor.SetDirection("0 0 1");
    visitor.SetAllowDamage(false);
    visitor.GetInventory().CreateInInventory("TShirt_Grey");
    visitor.GetInventory().CreateInInventory("Jeans_Blue");
    visitor.GetInventory().CreateInInventory("AthleticShoes_Black");
    string reason;
    if (!JsonFileLoader<DSGMap>.LoadFile("$mission:arena.json", g_PreviewArena, reason) || !g_PreviewArena || !g_PreviewArena.Valid() || !g_PreviewArena.Assemble())
    {
        Print("[DSG.PREVIEW] Arena error " + reason);
        GetGame().RequestExit(1);
        return;
    }
    Print("[DSG.PREVIEW] Ready at south gate " + visitor.GetPosition().ToString());
    GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Visit, 16000, false, 526.0, 485.0, Vector(-0.67,0,0.74), "yard");
    GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Visit, 30000, false, 503.0, 340.0, Vector(0.24,0,0.97), "approach");
    GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Visit, 44000, false, 611.0, 549.0, Vector(-1,0,0), "east");
    GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(FinishInspection, 57500, false);
}

// Only the timed inspection should keep a clear view when running in the background.
class DSGInspectionMission : MissionGameplay
{
    override void Pause()
    {
        if (!g_Game.IsAppActive())
        {
            m_PauseQueued = false;
            return;
        }
        super.Pause();
    }
}

Mission CreateCustomMission(string path)
{
    return new DSGInspectionMission();
}
