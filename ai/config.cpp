// Loaded only by the local assault launcher, after the original terrain.
class CfgPatches
{
    class DSG_Sirocco_AI
    {
        requiredAddons[] = {"DSG_Sirocco"};
        units[] = {};
        weapons[] = {};
    };
};
class CfgWorlds
{
    class CAWorld;
    class Sirocco: CAWorld
    {
        class Navmesh
        {
            navmeshName = "dsg\ai\sirocco.nm";
            filterIsolatedIslandsOnLoad = 1;
            visualiseOffset = 0;
            class GenParams
            {
                tileWidth = 50;
                cellSize1 = 0.25;
                cellSize2 = 0.1;
                cellSize3 = 0.1;
                filterIsolatedIslands = 1;
                seedPosition[] = {512,38,512};
                class Agent
                {
                    diameter = 0.6;
                    standHeight = 1.5;
                    crouchHeight = 1;
                    proneHeight = 0.5;
                    maxStepHeight = 0.45;
                    maxSlope = 60;
                };
                class Links {};
            };
        };
    };
};
