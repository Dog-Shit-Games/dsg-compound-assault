class CfgPatches
{
    class DSG_Sirocco
    {
        requiredAddons[] = {"DZ_Data"};
        units[] = {};
        weapons[] = {};
    };
};
class CfgMissions
{
    class Cutscenes
    {
        class SiroccoMenu { directory = "\intro.sirocco"; };
    };
};
class CfgCharacterScenes
{
    class Sirocco
    {
        class Yard
        {
            target[] = {512, 40, 512};
            position[] = {470, 49, 448};
            fov = 0.86;
            date[] = {2012, 6, 9, 16, 30};
            overcast = 0.05;
            rain = 0;
            fog = 0;
        };
    };
};
class CfgWorlds
{
    class CAWorld;
    class Sirocco: CAWorld
    {
        description = "Sirocco";
        worldName = "dsg\sirocco\sirocco.wrp";
        cutscenes[] = {"SiroccoMenu"};
        longitude = 8;
        latitude = -31;
        startTime = "15:20";
        startDate = "06/09/2012";
        centerPosition[] = {512,512,75};
        clutterGrid = 1;
        clutterDist = 50;
        noDetailDist = 65;
        fullDetailDist = 10;
        midDetailTexture = "dsg\sirocco\data\land_lco.paa";
        terrainNormalTexture = "dsg\sirocco\data\flat_nohq.paa";
        class UsedTerrainMaterials
        {
            material1 = "dz\surfaces\data\terrain\cp_gravel.rvmat";
        };
        class OutsideTerrain
        {
            satellite = "dsg\sirocco\data\land_lco.paa";
            enableTerrainSynth = false;
            class Layers
            {
                class Layer0
                {
                    nopx = "dz\surfaces\data\terrain\cp_gravel_nopx.paa";
                    texture = "dz\surfaces\data\terrain\cp_gravel_ca.paa";
                };
            };
        };
        class Grid
        {
            offsetX = 0;
            offsetY = 0;
            class Zoom1
            {
                zoomMax = 1e+030;
                format = "XY";
                formatX = "000";
                formatY = "000";
                stepX = 100;
                stepY = 100;
            };
        };
        class SecondaryAirports {};
        class Ambient {};
        class Sounds { sounds[] = {}; };
    };
};
