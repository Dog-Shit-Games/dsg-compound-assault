ref DSGMap g_PreviewArena;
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
        Error("[DSG.PREVIEW] Arena error " + reason);
        return;
    }
    Print("[DSG.PREVIEW] Ready at south gate " + visitor.GetPosition().ToString());
}

Mission CreateCustomMission(string path)
{
    return new MissionGameplay();
}
