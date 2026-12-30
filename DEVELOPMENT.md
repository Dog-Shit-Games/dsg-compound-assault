# Build Sirocco

From the repository root, use Python 3.11 or later. The build uses the standard
library. The shared rule tests also use g++ with C++17 support. No Steam
account or DayZ installation is required to produce the unsigned archive.

~~~powershell
python -m unittest discover -s tests -v
python build.py
python build.py --check-config mission/assault.json
.\local.ps1 Check -ServerRoot 'D:\Games\DayZServer'
~~~

Open [the mission guide](LOCAL.md) for joining, configuration and the live
test checklist. The archive in **dist/Sirocco-dev.zip** contains the two
unsigned PBOs, editable server config, mission, local guide and SHA-256
manifest. Only the @DSG-Compound-Assault folder belongs on a client.
The GitHub Actions artifact also includes the scaled placement plan. Keep
plan.svg and sat.png together. The drawing uses estimated building envelopes.

## Design

- **World** — terrain/sirocco.json describes an original 1,024 m square
  landscape, a level 180 × 144 m compound, entries, courtyards, spawn
  locations, cover and seeded scrub. The generator checks coordinates, gate
  alignment, estimated clearances and role boundaries. Edit the inputs and
  rebuild. Do not edit dist in place.
- **Terrain export** — tools/formats.py writes an OPRW 32 heightfield with a
  single gravel layer, an ENFI surface grid and empty road and model tables.
  The terrain material uses a generated ochre satellite texture and a flat
  normal. The server places the 347 objects from arena.json once on mission
  initialization. An empty baked object table is intentional. The current
  world has no AI navigation or loot economy.
- **Inspection** — build/ contains height.asc (southwest origin, 2 m cells,
  north row first), sat.png, a one-layer mask.png, plan.svg and sirocco.wrp.
  These are also the inputs for an official-tool fallback if the engine
  rejects the direct export. Use DayZ Tools with a separate work drive, a
  512 × 512 grid, 2 m cells, 16 m texture layers, the grey mask mapped to
  cp_gravel, and the same Sirocco prefix. Re-export and binarize the terrain
  plus generated layer materials as a unit. This fallback has not been run.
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
  CI checks config, geometry, package contents, hashes, two identical builds
  and the shared rules. Windows runtime checks stay separate.

## Headless acceptance on Windows

Run `./local.ps1 Test` with DayZ closed. It builds the ZIP and runs
`python tools/engine.py`. The latter command can test an already built
ZIP. Both use the diagnostic executable bundled with DayZ. Set DSG_DAYZ
to the folder containing DayZDiag_x64.exe for a nonstandard installation.
A separate DayZ Server or DayZ Tools installation is unnecessary for this test.

The runner follows the [Overland diagnostic workflow](https://github.com/Dog-Shit-Games/dsg-overland-vehicles/blob/b4c4cc46e58a2212422c4efdc7ee31dc26d40c68/tools/bench.py).
It checks the archive manifest, stages unmodified PBOs and the mission in
a fresh scratch directory, and adds a temporary server subclass to the
scratch mission. The subclass supplies a roster of local DayZ characters
and stable test IDs. No test commands are included in the mod. The server
runs silently on a private desktop with its own profile, storage, generated
password and loopback ports 24582 and 24583. It exits automatically.

Keep raw logs under build/engine private. The run's results.json gives the
package digest, DayZ version, checks and frame counts. A pass requires the
Sirocco load record, correct ground height, 347 placements, 327 panel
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

Verify the material appearance,
world boundaries, original structure layout, door access, ramps, stairs, brush
heights, line of sight, role spawns and HUD in the engine. The colour palette
uses vanilla gravel and original procedural inputs. A visual pass may reveal
a need for further surface or building work. Check respawn selection, stacked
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
