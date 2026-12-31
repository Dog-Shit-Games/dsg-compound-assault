# Build Compound Assault

Python 3.12+ builds the gameplay PBO and server mission without third-party
packages or DayZ Tools. Install g++ for the shared C++17 rules test.

```powershell
python -m unittest discover -s tests -v
python build.py
python build.py --check-config mission/assault.json
```

The unsigned `dist/deerisle/Compound-Assault.zip` contains one gameplay
PBO, the complete `mpmissions/DSG.deerisle/` mission, a local server
configuration, host guide, Workshop requirements and checksums. Deploy
from this archive. Historical outputs elsewhere under `dist/` are unrelated.
The mission entry point combines `ai/assault.c` and `mission/init.c`.
Expansion AI uses the navigation supplied by DeerIsle. There is no map build.

## Arena changes

Edit `mission/arenas.json` in rotation order. Use the active world and
[author's building locations](https://github.com/johnmclane666/Deerisle-Stable/blob/master/V5.9/empty.deerisle/mapgrouppos.xml)
to identify candidate sites. After building, run `python -m tools.assault spawns` on
the DayZ test machine. A synthetic player visits each arena before the
server checks all 640 defender and 1,024 attacker positions against local
geometry. The probe also tests defender wraparound, occupancy, duplicate
points and retry timing. Former Military and Apartments positions serve as
negative controls. Investigate failures on the current map before moving
points or updating controls. Use `./local.ps1 Test` for waves and respawns, then confirm
movement and route exits with real clients. Only coordinates and gameplay settings belong here. Keep all
Workshop files external. See [server settings](SERVER.md#mission-configuration).

## Release

For Workshop item 3866568234 use a fresh upload directory with only the
signed `@DSG-Compound-Assault` contents, public key and matching mission
under `ServerFiles/mpmissions/DSG.deerisle/`. Include SERVER.md. In Steam
Workshop's owner controls set Required Items to all eight entries from
`workshop.json` and verify them on the item page. The JSON drives local
load order. Steam manages subscription dependencies separately from the
PBO's `requiredAddons`. Building or pushing a branch does not publish.

Before release run the [headless test](LOCAL.md) with stock dependencies
and verify real player joins, the HUD, respawn, transitions, AI navigation
and cleanup with one and three clients. Keep live acceptance pending until
these checks pass.
