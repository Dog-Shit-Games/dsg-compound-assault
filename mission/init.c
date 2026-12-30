void main()
{
    // No hive or Central Economy. This mission owns its roster and inventory.
    // Clear initial lobby. DSGMissionBase takes over at the first deployment.
    GetGame().GetWorld().SetDate(2012, 6, 9, 12, 0);
    Weather weather = GetGame().GetWeather();
    weather.MissionWeather(true);
    weather.GetOvercast().Set(0.05, 0, 86400);
    weather.GetRain().Set(0, 0, 86400);
    weather.GetFog().Set(0.025, 0, 86400);
}

Mission CreateCustomMission(string path)
{
    return new DSGAssaultMission();
}
