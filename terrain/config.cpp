class CfgPatches
{
    class DSG_Sirocco
    {
        requiredAddons[] = {"DZ_Data"};
        units[] = {};
        weapons[] = {};
    };
};
// Vanilla bushes are CfgNonAIVehicles. Give their models spawnable static types.
class CfgVehicles
{
    class HouseNoDestruct;
    class DSG_Scrub_Dry: HouseNoDestruct
    {
        scope = 1;
        model = "dz\plants\bush\b_naked_2s.p3d";
    };
    class DSG_Scrub_Rose: DSG_Scrub_Dry
    {
        model = "dz\plants\bush\b_rosaCanina_1s.p3d";
    };
    class DSG_Scrub_Orchard: DSG_Scrub_Dry
    {
        model = "dz\plants\tree\t_pyruscommunis_2s.p3d";
    };
    class DSG_Scrub_Poplar: DSG_Scrub_Dry
    {
        model = "dz\plants\tree\t_populusalba_2s.p3d";
    };
    class DSG_Scrub_Outcrop: DSG_Scrub_Dry
    {
        model = "dz\rocks\rock_bright_apart1.p3d";
    };
    class DSG_Scrub_Boulder: DSG_Scrub_Dry
    {
        model = "dz\rocks\rock_bright_apart2.p3d";
    };
    class DSG_Scrub_Thorn: DSG_Scrub_Dry
    {
        model = "dz\plants\bush\b_prunusSpinosa_1s.p3d";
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
        spaceObject = "DZ\Data\data\milkyway.p3d";
        atmosphereObject = "DZ\Data\data\atmosphere.p3d";
        farCloudObject = "DZ\Data\data\atmosphere.p3d";
        nearCloudObject = "DZ\Data\data\atmosphere.p3d";
        cloudObject = "DZ\Data\data\cloudObject.p3d";
        horizonObject = "DZ\Data\data\horizont.p3d";
        ilsPosition[] = {0,0};
        ilsDirection[] = {0,0,1};
        ilsTaxiIn[] = {};
        ilsTaxiOff[] = {};
        drawTaxiway = 0;
        ceFiles = "";
        navmeshName = "";
        class Holes {};
        startTime = "15:20";
        startDate = "06/09/2012";
        centerPosition[] = {512,512,75};
        clutterGrid = 1;
        clutterDist = 50;
        noDetailDist = 65;
        fullDetailDist = 10;
        midDetailTexture = "dsg\sirocco\data\sirocco_mco.paa";
        terrainNormalTexture = "dsg\sirocco\data\global_nohq.paa";
        class UsedTerrainMaterials
        {
            material1 = "dz\surfaces\data\terrain\cp_gravel.rvmat";
            material2 = "dz\surfaces\data\terrain\cp_dirt.rvmat";
            material3 = "dz\surfaces\data\terrain\cp_concrete1.rvmat";
            material4 = "dz\surfaces\data\terrain\cp_rock.rvmat";
        };
        class OutsideTerrain
        {
            satellite = "dsg\sirocco\data\outside_lco.paa";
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
