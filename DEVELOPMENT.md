# Build Sirocco

Install DayZ and DayZ Tools on Windows. Set `DSG_DAYZ` and `DSG_DAYZ_TOOLS`
to the respective Steam installation folders if outside the default library.
Use Python 3.11 or newer. The shared rule harness also requires g++ with C++17.

~~~powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe -m unittest discover -s tests -v
.\.venv\Scripts\python.exe build.py --source-only
.\.venv\Scripts\python.exe build.py
.\local.ps1 Test
.\tools\inspect-map.ps1
~~~

The last command launches a silent, timed graphical client on a secondary
monitor. Run it only when ready for a visible preview. It stages the ZIP in
a new directory under build/inspection and replaces only its temporary
mission entry point. It visits the south checkpoint, courtyard, southern
approach and east gate, then exits. Check that roads run through the gates,
terrain obscures the bases of buildings, sunlit ridges and shadows are visible
and there are no holes between tiles. A successful process exit alone cannot
establish any of these visual checks.

The unsigned **dist/Sirocco-dev.zip** includes the two PBOs, server and mission
files, local guide and SHA-256 manifest. See [the mission guide](LOCAL.md).
Only the @DSG-Compound-Assault directory belongs on a client.

## Terrain pipeline

- Edit terrain/sirocco.json for routes, paved yards, gate and prop positions,
  player spawns, brush and seed. Coordinates are metres relative to the centre.
  The playable yard is 180 × 144 m inside a 1,024 m square basin.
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
- The mission assembles 1,015 placements from arena.json. The mod references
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
Sirocco load record, correct ground height, 1,015 placements, 327 panel
raycasts, clear gates and spawns, a working guardhouse door, six kits,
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
after a rebuild. The helper never launches the game client or changes system
volume. Stop terminates only the tracked development process after verifying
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
