# Sirocco local development build

This unsigned build is for a private loopback server. Keep it off public servers.
The automated server tests use DayZDiag from a standard DayZ installation.
Rebuilding requires DayZ Tools and the Python dependencies in DEVELOPMENT.md.
From the source checkout, run `./local.ps1 Test` with DayZ closed. This
builds and checks a private server with synthetic players and exits.
It never launches the client. Keep mission and server files separate from
the client mod.

## Play against Expansion AI

Use Windows with Steam running, DayZ, DayZ Tools and the
[build environment](DEVELOPMENT.md#build-from-a-clean-checkout). Subscribe
to CF, Dabs Framework, Expansion Licensed, Expansion Core and Expansion AI.
For a separate Workshop library, set `DSG_WORKSHOP` to its
`steamapps\workshop\content\221100` directory. Close other DayZ processes.

~~~powershell
.\.venv\Scripts\python.exe build.py
.\local.ps1 Test -AI
.\local.ps1 Start -AI
~~~

Test runs headlessly against the latest built ZIP. Start opens a silent
window on the secondary display for interactive play. For an operator-requested
primary display session use ` .\local.ps1 Start -AI -Primary `. Exit the
client completely to end the private diagnostic server. The standalone
server and its Stop command are independent of this mode.

One connected player starts a 20-second countdown in the staging field.
The local launcher opens one client. For multiplayer hosting, see
[the AI server setup](SERVER.md#choose-one-mode). Up to four humans
defend together by default. With six humans, five defend and one attacks.
Four bots attack each gate by default. Defenders must survive 15 minutes. Losing the
last defender ends the round. Select Respawn after death. If defenders
remain, you return as an attacker on the default 30-second wave.

Change the human team split, group size, accuracy and ordered approach points in
[ai/ai-assault.json](ai/ai-assault.json). Each route uses a zero-based
attacker spawn index and absolute east/north coordinates in metres.
The headless test checks entry on every route and replacement on the next
wave. To shorten the wait for a real hit, the test raises the replacement
bot's accuracy to 0.95–1.0 and removes the synthetic defender's vest and
helmet. It requires a drop in health before forcing elimination. After
checking cleanup and a solo timeout, it deploys six synthetic players at
distinct positions. With the default settings it checks five West defenders
and one East attacker, then verifies that a fallen defender returns East on
the next wave. It also checks all 16 East bots' uniforms and reports server
updates per second. No clients connect during this test.
Edit timing and weighted kits in mission/assault.json and rebuild.
Bots always use synchronized waves. Human attackers follow respawnMode.
The ordinary PvP mission starts with one ready player and supports both respawn modes.

[tools/assault.py](tools/assault.py) verifies and stages the ZIP under
`build/ai/`, then runs DayZDiag and NavMeshGenerator in console mode
on a cache miss. The cache key includes the terrain, gameplay PBO, arena
and AI world configuration. Keep the generated mesh and all profiles
private. The optional PBO supplies the mesh. The server refreshes the
path graph after assembling runtime objects. The staged mission disables
ambient Expansion patrols. [ai/assault.c](ai/assault.c) controls groups
and reinforcements. Bots use weighted attacker weapons and a Nasdara desert uniform.
Only Test stages [tests/ai.c](tests/ai.c) with synthetic players and
accelerated timings. Inspect the session's profile and client log folders
for diagnostics. The play server binds to 127.0.0.1 on a free port
starting at 2302. The startup log shows the chosen port.

## Run locally

Use a separate DayZ Server installation for development. Keep the supplied
mission in mpmissions/dayzOffline.Sirocco. Use the repository's local.ps1
helper or unpack the archive into an empty staging directory, copy the mission
to the server's mpmissions folder without overwriting existing work, and run
the following command from the DayZ Server directory. Set $stage to the full
staging directory first.

~~~powershell
.\DayZServer_x64.exe "-config=$stage\serverDZ.cfg" "-profiles=$stage\profile" "-mod=$stage\@DSG-Compound-Assault" -ip=127.0.0.1 -port=2402 -dologs -adminlog
~~~

Load the same @DSG-Compound-Assault folder on the client. Connect to
127.0.0.1 port 2402. Only start a graphical client when the operator is
ready and silent, windowed secondary display use is guaranteed without
primary focus or input capture. Otherwise defer. The server has no hive.
Each restart begins in the lobby.

Before changing configuration, copy the example files. Restart the server
after edits. In assault.json, set respawnMode to wave or cooldown, adjust
respawnSeconds and roundSeconds, and set seed to a positive integer to repeat
draws for the same join and event order. Zero uses a random seed logged at
start. smallRatio and largeRatio are attackers per defender. smallLobbyMax
selects the cutoff. Change team spawn points in arena.json using pairs of
east and north coordinates in metres. The server supplies ground height.

## First live session

1. Inspect server and client RPT and script logs for world, material, missing
   asset, inventory or script errors. Expect the DSG arena count and lobby
   messages. Capture version, build hashes and both logs.
2. Check the four gates, stairs, ground, interior doors, wall seams, lighting
   and spawn clearance. Save screenshots and coordinates for defects.
3. One ready player starts the countdown. Only an empty ready list cancels it.
   Check solo defence, a 1/1 split with two players and 4/2 with six.
   Late arrivals queue as attackers. A defender
   stays a defender while unconscious. Death or disconnect forfeits the life.
   Select Respawn in DayZ after death. The server holds the fresh character
   until the countdown expires. Rejoining must never restore a defender.
4. Win by removing all defenders, then run to timeout with one surviving.
   Final elimination wins if both happen on one server tick. Confirm gear and
   bodies clear between rounds. Repeat with individual cooldown. Compare HUD
   and server logs through reconnect and a restart. Verify no client request
   grants gear, changes teams or changes time.
5. Record player counts, server and client FPS and memory for consecutive
   rounds. Track balance and traversal findings in the project. A successful
   file build alone proves none of these runtime checks.
