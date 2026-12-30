class CfgPatches
{
    class DSG_Assault
    {
        requiredAddons[] = {"DZ_Data", "DZ_Scripts"};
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
        dependencies[] = {"Mission"};
        class defs
        {
            class missionScriptModule
            {
                value = "";
                files[] = {"dsg/assault/scripts/5_Mission"};
            };
        };
    };
};
