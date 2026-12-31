class CfgPatches
{
    class DSG_Assault
    {
        requiredAddons[] = {"DZ_Data", "DZ_Scripts", "JM_CF_Scripts", "deerisle",
                            "DF_Scripts", "DayZExpansion_Vehicles_Data", "DayZExpansion_Core_Scripts", "DayZExpansion_AI_Scripts",
                            "FOG_MOD_Clothes", "SNAFU_Guns", "GCGN_Guns"};
        units[] = {};
        weapons[] = {};
    };
};
class CfgMods
{
    class DSG_Assault
    {
        type = "mod";
        name = "DSG Compound Assault";
        dependencies[] = {"Game", "World", "Mission"};
        class defs
        {
            class gameScriptModule
            {
                value = "";
                files[] = {"dsg/assault/scripts/3_Game"};
            };
            class worldScriptModule
            {
                value = "";
                files[] = {"dsg/assault/scripts/4_World"};
            };
            class missionScriptModule
            {
                value = "";
                files[] = {"dsg/assault/scripts/5_Mission"};
            };
        };
    };
};
