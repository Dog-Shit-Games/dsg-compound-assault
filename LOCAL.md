# Sirocco local development build

This unsigned build is for a private loopback server. Keep it off public servers.
The automated server tests use DayZDiag from a standard DayZ installation.
Rebuilding requires DayZ Tools and the Python dependencies in DEVELOPMENT.md.
From the source checkout, run `./local.ps1 Test` with DayZ closed. This
builds and checks a private server with synthetic players and exits.
It never launches the client. Keep mission and server files separate from
the client mod.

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
3. Three players start a countdown. Six should split 4/2. A player who leaves
   during countdown can cancel it. Late arrivals queue as attackers. A defender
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
