# Build Sirocco

For a local defender session against Expansion AI, see the
[optional AI assault instructions](LOCAL.md#play-against-expansion-ai).
Only the AI launcher adds a navigation overlay and Workshop mods.

## Resume from the working map

Commit [290a8e0](https://github.com/Dog-Shit-Games/dsg-compound-assault/commit/290a8e0ee8c2d54ead47f25c53b5b046b42f6a6f)
is the operator-reviewed visual baseline. Preserve the dry basin, open approaches,
sunlit ridges, tree cover, checkpoints and roads through the gates unless the
task calls for a redesign. The generator uses seed 41073 and installed DayZ
assets. No saved Terrain Builder project, mapped drive, previous build directory
or Workshop subscription is needed.

The clean Windows rebuild of that commit produced the same ZIP as the reviewed
session. Its SHA-256 was
`0838ed42cc46f456afb9c4cd2c7f836646f1068c5f379c4162e2ccc241a98127`
with Python 3.14.6, NumPy 2.6.0 and Pillow 13.0.0. DayZDiag 1.30.164484.93
loaded 1,015 objects. The diagnostic server completed two simulated rounds,
all 327 wall probes hit and no tested gates or spawns were blocked. The
four-view inspection and solo walk established the visual baseline. Live
multiplayer remains [outstanding](#acceptance-still-required). Record new
digests when inputs or tools change. The old digest identifies one build.

| To change | Edit in source |
| --- | --- |
| Placement, roads, paving, brush, gates and spawns | [terrain/sirocco.json](terrain/sirocco.json) and [layout validation](tools/terrain.py) |
| Hand-placed objects from VPP Object Builder | [Contributor handoff and proposed import workflow](VPP.md) |
| Relief, surface selection and tile boundaries | [tools/landscape.py](tools/landscape.py), [ground.rvmat](terrain/ground.rvmat), [world config](terrain/config.cpp) |
| World export, SDK compilation and packaging | [tools/formats.py](tools/formats.py), [tools/dayz.py](tools/dayz.py), [build.py](build.py) |
| Kits, team ratios, waves and timers | [mission/assault.json](mission/assault.json) |
| Object assembly, round logic, server and HUD | [mod/scripts/5_Mission](mod/scripts/5_Mission) |

Edit the tracked inputs. Rebuild after every change that you want to see in
DayZ. A preview reads the last packaged ZIP, so changing generated files under
`build/` or an unpacked mission under `dist/` will not update that preview.

## Build from a clean checkout

Run PowerShell from the repository root. Use Python 3.11 or newer and put
g++ with C++17 on PATH for the rule harness. Create the environment once.

~~~powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
~~~

For quick iteration or a machine without DayZ, run the portable checks
and generate the plan. Check the test summary for skips. The SDK package
test is opt-in and the rules test skips if g++ is missing.

~~~powershell
.\.venv\Scripts\python.exe -m unittest discover -s tests -v
.\.venv\Scripts\python.exe build.py --source-only
~~~

Open `build/sirocco/plan.svg` alongside `sat.png`. Check paths, spawn markers
and footprints before compiling. This command does **not** refresh the ZIP.

For a playable package install **DayZ** and **DayZ Tools** on Windows. The
default library is Steam under Program Files (x86). For another library set
`$env:DSG_DAYZ` to the directory containing `DayZDiag_x64.exe` and
`$env:DSG_DAYZ_TOOLS` to the DayZ Tools directory containing `Bin`.
A separate DayZ Server install is only needed for the [live server](LOCAL.md).

~~~powershell
.\.venv\Scripts\python.exe build.py
Get-FileHash .\dist\Sirocco-dev.zip -Algorithm SHA256
~~~

The unsigned ZIP includes both PBOs, server and mission files, the local
guide and a SHA-256 manifest. Only `@DSG-Compound-Assault` belongs on a
multiplayer client. With DayZ closed, run `.\.venv\Scripts\python.exe tools/engine.py`
to [test this exact ZIP](#headless-acceptance-on-windows), or use
`.\local.ps1 Test` to rebuild and test in one step.

## Preview the map

Choose **one** command. Staging works without a display. The other commands
launch a silent windowed DayZ client. Leave any existing game running and
defer visual checks if focus or input would be disrupted. Use the primary
display only when the operator explicitly requests it for interactive play.

| Purpose | PowerShell from repository root |
| --- | --- |
| Verify and unpack a preview without launching DayZ | `.\tools\inspect-map.ps1 -FreeRoam -StageOnly` |
| Inspect four views on a secondary monitor, then exit automatically | `.\tools\inspect-map.ps1` |
| Explore freely on a secondary monitor | `.\tools\inspect-map.ps1 -FreeRoam` |
| Operator-requested interactive session on the primary monitor | `.\tools\inspect-map.ps1 -FreeRoam -Primary` |

The launcher verifies the ZIP manifest and creates a fresh directory under
`build/inspection/`. Only the staged mission's `init.c` changes. The
[timed tour](tests/inspect.c) visits the south gate, courtyard, southern
approach and east gate in about a minute. The [free-roam mission](tests/roam.c)
starts at the south gate facing north, without a timer or forced movement.
Look for `[DSG.PREVIEW] Ready at south gate` in the printed profile's script
log. Exit through the DayZ menu when done. Neither mode exercises the match
server. A single client on the real server stays in staging until three
players are ready.

Compare the same views before and after an edit. Inspect the road at each
gate, ground under buildings, seams, clipping, shadows and distant ridges.
The tour checks log markers only. Capture the rendered game window separately
when visual evidence is needed. Keep screenshots, profiles and logs private
under `build/`. Record the commit, ZIP digest, DayZ version, checks run and
any remaining defects in the handoff.

## Map editing and regression checks

- East and north offsets are metres from (512, 512). For example the south
  gate offset (21, −72) becomes world (533, 440). The staging point is
  already absolute. A structure or vehicle row gives label, class, east,
  north, yaw in degrees and the estimated width and depth after rotation.
  The courtyard values are half-extents. Gate entries omit six-metre panels.
- If an object blocks a spawn, check the world coordinate in the server
  log, subtract the centre and move the object in the JSON. Rebuild and
  repeat the engine check. Estimated footprints can miss real collisions.
- Intentional layout changes can affect expected counts and probe coordinates.
  Review [portable checks](tests/test_build.py), [server probes](tests/engine.c),
  [log verification](tools/engine.py) and both preview missions together.
  Confirm the geometry and expected changes before updating assertions.
- If collision works but ground is invisible, check the 25 material indices,
  tile overlaps, converted textures and world paths. Check the newly packaged
  ZIP and the client RPT. A single ground material previously produced this
  exact symptom. If a live server shows an older layout, compare its mission
  files with the package before replacing any operator edits.

## Terrain pipeline

- The playable yard is 180 × 144 m inside a 1,024 m square basin.
- tools/landscape.py produces ridges and a dry drainage channel around a
  graded centre. It generates a 2,048² colour raster and separate masks for
  gravel, dirt, concrete and rock. Roads are painted onto the terrain.
  Building pads and access routes share the same coordinate system.
- Portable generation writes build/sirocco/height.asc, sat.png, mask.png,
  plan.svg and dsg/sirocco. Keep the plan and sat.png together. The terrain
  generator produces Terrain Builder's 8WVR intermediate directly. No manual
  editor session or mapped drive is required. The grid uses 512² elevations,
  2 m spacing, 128² texture cells at 8 m and 25 overlapping 512 px tiles.
  Each tile has 480 usable pixels plus 16 pixels on each edge. Replacing this
  with a single material previously left the ground invisible in DayZ.
- tools/dayz.py uses BankRev to extract the installed game's two local
  compiler dependencies into build/sirocco/bin and DZ. **Keep those private.**
  Binarize produces the runtime world. ImageToPAA and CfgConvert convert the
  textures, materials and config. The existing PBO writer packages the
  compiled files. Only the world compile is cached, keyed by source, compiler,
  game data and output digest. The first compile can take several minutes.
  See build/sirocco/binarize.log if it fails.
- The mission assembles 1,044 placements from arena.json. The mod references
  installed models and materials. There is no baked object list, AI navigation
  or loot economy. The layout plan uses estimated envelopes.
- Portable CI publishes terrain source. For a fresh Windows compile and
  package round trip, set `$env:DSG_TEST_SDK='1'` before running the tests.
  That test rebuilds twice using the same compiled world and checks byte
  equality, manifest, conversions, archive contents and staging.

## Gameplay

- **Round ownership** — the server owns the phase, random draw sequence,
  identity roster, team, life and spawn deadline. Death, replacing the body
  and disconnect all consume the current life. Repeated callbacks keep the
  first deadline. Rejoining cannot restore a defender. The client only
  renders a directed status message. A match has no persistence across a
  restart. Normal DayZ respawn selection is still required after death.
- **Tests** — tests/rules.cpp runs the integer methods in Rules.c through a
  C++ harness that adds class terminators and public access. This checks
  decisions independently of engine callbacks. It cannot check Enforce
  compilation, replication, gameplay, widget rendering or engine timing.
  CI checks config, geometry, raster alignment, seam overlap and the shared rules. Windows runtime checks stay separate.

## Headless acceptance on Windows

Run `./local.ps1 Test` with DayZ closed. It builds the ZIP and runs
`python tools/engine.py`. The latter command can test an already built
ZIP. Both use the diagnostic executable bundled with DayZ. Set DSG_DAYZ
to the folder containing DayZDiag_x64.exe for a nonstandard installation.
Testing an existing archive with tools/engine.py needs only DayZ.

The runner follows the [Overland diagnostic workflow](https://github.com/Dog-Shit-Games/dsg-overland-vehicles/blob/b4c4cc46e58a2212422c4efdc7ee31dc26d40c68/tools/bench.py).
It checks the archive manifest, stages unmodified PBOs and the mission in
a fresh scratch directory, and adds a temporary server subclass to the
scratch mission. The subclass supplies a roster of local DayZ characters
and stable test IDs. No test commands are included in the mod. The server
runs silently on a private desktop with its own profile, storage, generated
password and loopback ports 24582 and 24583. It exits automatically.

Keep raw logs under build/engine private. The run's results.json gives the
package digest, DayZ version, checks and frame counts. A pass requires the
Sirocco load record, correct ground height, 1,044 placements, 327 panel
raycasts, clear gates and spawns, a working guardhouse door, doors on both
apartments and both two-storey houses, six kits,
two round outcomes and resets, and clean shutdown. The server fixture
substitutes player discovery and identity. It cannot measure network or
rendering behavior. Its short update-rate samples use a 50 FPS cap.

A stock ChernarusPlus diagnostic run reproduced the PluginConfigDebugProfile
startup trace and single BunkerBroadcastManager shutdown leak. The runner
allows those signatures and fails on other script errors. Sirocco has no AI
navigation mesh, so DayZ reports an unavailable mesh at startup. This PvP
mission does not spawn infected or wildlife. See [Bohemia's navigation guide](https://community.bistudio.com/wiki/DayZ%3AGenerating_navigation_mesh)
before adding any AI. Headless rendering and stock resource diagnostics
remain in the raw RPT for inspection.

## Local server helper

The following commands are for a later test session. Use an isolated copy of
DayZ Server. Start copies the mission only if absent. It preserves existing
configuration, so compare an existing arena.json and assault.json against dist
after a rebuild. Only `Start -AI` launches a game client. Stop terminates
only the tracked standalone development process after verifying
its path and creation time. This mission has no persistent database.

~~~powershell
.\local.ps1 Start -ServerRoot 'D:\Games\DayZServer'
.\local.ps1 Logs
.\local.ps1 Stop
~~~

## Acceptance still required

The timed inspection covers four viewpoints. It does not cover every wall,
roof, road edge, bush, stair or interior. Check world boundaries, traversal,
sightlines, door access, role spawns and the HUD with live players. Check respawn selection, stacked
deaths, interrupted countdowns, late connections, gear cleanup, two full
rounds and server restart on a live build. Measure the sustainable player
count before treating the example 32-slot setting as a capacity claim.

## Asset and format register

DSG created the fictional layout, generated ridges, colour texture, masks,
HUD and scripts for this repository. Their source revision is the build
commit. Distribution stays under the owner's control. No third-party models,
sample artwork, base-game textures, credentials, signing keys or SDK code
are included. The venue and player gear refer to installed DayZ classes by
name. The game supplies those assets under the player's own installation.
Review publication rights separately before any public release.

The residential buildings use classes from the installed DayZ
`structures_residential.pbo`. The two `Land_Tenement_Small` blocks replace
the barracks. `Land_House_2B01` occupies the former infirmary lot and
`Land_House_2W01` faces the southwest alley. The layout reserves 28 × 24,
21 × 16 and 21 × 23 metres respectively, rounded up from model bounds of
roughly 23.2 × 18.3, 17.7 × 11.8 and 17.0 × 19.6 metres.

The north gate has staggered barrier wings, the south a divided inspection
lane, the east a stepped loading approach and the west an offset checkpoint.
`test_compound_lanes` checks one metre of clearance from declared footprints
along each squad leader's route. Check actual geometry, stair access,
upper-floor sightlines and four-bot movement through each gate in DayZ.

- [DSG Design guidance](https://github.com/Dog-Shit-Games/dsg-design/blob/main/docs/licensing.md)
  informed the separation of original and referenced assets. No custom
  Blender models or SDK import are needed for this version.
- [Bohemia terrain sample](https://github.com/BohemiaInteractive/DayZ-Samples/tree/da5e5437c9502620d9853fb6eed14701135ab2ea/Test_Terrain)
  provided world configuration and terrain shader conventions.
- [Bohemia game scripts](https://github.com/BohemiaInteractive/DayZ-Script-Diff/tree/806f1085c4f350b96ea2adfb314d16738f634659/scripts)
  provided mission, inventory, RPC and player callback signatures.
- [DayZ WRP reader](https://github.com/DevilinJake/dayz-wrp-reader/tree/deb7c967bf34e8233c8c9209a48a542badd3f451)
  by DevilinJake (MIT) documents the OPRW 32 layout and served as an
  independent parser for the first export. No reader code ships in the mod.
