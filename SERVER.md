# Host DSG Compound Assault

Use the signed [DayZ Workshop item **3866568234**](https://steamcommunity.com/sharedfiles/filedetails/?id=3866568234).
It includes Sirocco, the game mode and two server mission templates.
You can deploy directly from the download. The [local development guide](LOCAL.md)
covers a separate unsigned build.

**Pre-alpha.** Expect breaking changes. Back up your active mission and
server configuration before updating. Live multiplayer testing is still underway.

## Choose one mode

| Mode | Players | Folder inside the Workshop download | Additional mods |
| --- | --- | --- | --- |
| PvP | Countdown starts at 1 ready player | `ServerFiles/PvP/` | None |
| AI practice | 1–32 humans with 16 attacking bots by default | `ServerFiles/AI/` | All five dependencies below |

Multiplayer AI requires the updated mission and matching gameplay mod.
Check for `minimumDefenders` in the supplied AI template before enabling
multiple slots. Older solo releases should stay at one slot.

## Load order

Load the same mods on the server and clients. Use `-mod` on the server.
Clients need the terrain and gameplay scripts too. For PvP load only row 6.
For AI load rows 1 through 6 in order.

| Order | Workshop item | ID | Example server folder |
| --- | --- | --- | --- |
| 1 | [CF](https://steamcommunity.com/sharedfiles/filedetails/?id=1559212036) | `1559212036` | `@CF` |
| 2 | [Dabs Framework](https://steamcommunity.com/sharedfiles/filedetails/?id=2545327648) | `2545327648` | `@DabsFramework` |
| 3 | [DayZ-Expansion-Licensed](https://steamcommunity.com/sharedfiles/filedetails/?id=2116157322) | `2116157322` | `@ExpansionLicensed` |
| 4 | [DayZ-Expansion-Core](https://steamcommunity.com/sharedfiles/filedetails/?id=2291785308) | `2291785308` | `@ExpansionCore` |
| 5 | [DayZ-Expansion-AI](https://steamcommunity.com/sharedfiles/filedetails/?id=2792982069) | `2792982069` | `@ExpansionAI` |
| 6 | [DSG Compound Assault](https://steamcommunity.com/sharedfiles/filedetails/?id=3866568234) | `3866568234` | `@DSG-Compound-Assault` |

Copy each loaded mod's public `.bikey` into the server's `keys/` folder.
Keep the `.bisign` files beside their PBOs. Use your installed folder names
or paths in place of the example aliases.

**PvP**

```text
"-mod=@DSG-Compound-Assault"
```

**AI practice**

```text
"-mod=@CF;@DabsFramework;@ExpansionLicensed;@ExpansionCore;@ExpansionAI;@DSG-Compound-Assault"
```

## Install the mission

1. Stop the server. Open the selected mode folder inside the DSG download.
2. Copy its entire `dayzOffline.Sirocco` directory to
   `<server>/mpmissions/dayzOffline.Sirocco/`. Check that `init.c` is directly
   inside that directory. Both modes use this same destination. When switching,
   move the previous mission aside first so files from the two modes cannot mix.
3. Start with the selected mode's `serverDZ.example.cfg` or merge the settings
   below into the existing file passed to `-config`. Set your hostname and
   access settings. Preserve any unrelated host settings.
4. Start the server with the selected mod list and check the logs below.

### Server configuration

In the active server config, set the existing `class Missions` block to
load Sirocco. Both modes use the same template. The installed `init.c`
selects the game mode.

```cpp
class Missions
{
    class DayZ
    {
        template = "dayzOffline.Sirocco";
    };
};
```

| Top-level setting | Workshop example | Administrator guidance |
| --- | --- | --- |
| `maxPlayers` | PvP `32`, AI `1` | Use 3–32 slots for PvP or 1–32 for multiplayer AI. Performance at 32 is unverified. |
| `verifySignatures`, `forceSameBuild` | `2`, `1` | Keep signature checks enabled. The repository's development config disables them. |
| `respawnTime` | `1` | Keep the engine delay short. Configure attacker timing in `assault.json`. |
| `disableVoN`, `disable3rdPerson`, `disableCrosshair` | All `1` | The examples disable voice, third person and crosshairs. |

## Mission configuration

All paths below are relative to `mpmissions/dayzOffline.Sirocco/`.
DSG reads its JSON from the active mission at startup. Edit the deployed
copy and restart the server. No PBO rebuild or DSG profile directory is needed.

| File | Purpose |
| --- | --- |
| `init.c` | Use the supplied entry point for the chosen mode. PvP starts `DSGMission` and AI starts `DSGPractice`. |
| `assault.json` | Round rules and weighted loadouts for both modes. |
| `arena.json` | Generated placements, staging point and team spawns. Keep matched to the terrain. AI routes reference attacker spawns by index. |
| `cfgeffectarea.json`, `cfgundergroundtriggers.json` | Keep the supplied empty area and trigger lists. |
| `ai-assault.json` | AI only. Human team split, group size, accuracy and approach routes. |
| `expansion/settings/AIPatrolSettings.json` | AI only. Keep `Enabled` at `0` to suppress ambient Expansion patrols. DSG controls the attacking groups. |

### Round rules and kits

The [default assault.json](mission/assault.json) includes both kit pools.
Keep all fields in both modes. Timings are whole seconds.

| Field | Default | Effect and valid values |
| --- | --- | --- |
| `smallLobbyMax` | 6 | PvP uses the small ratio at or below this player count. Range 3–128. |
| `smallRatio`, `largeRatio` | 2, 3 | Target attackers per defender in PvP. Each accepts 2–100. |
| `countdownSeconds` | 20 | Wait before the round starts, 1–600. |
| `roundSeconds` | 900 | Time defenders must survive, 1–7200. |
| `resultSeconds` | 15 | Result display before reset, 1–600. |
| `respawnSeconds` | 30 | Wave interval or individual delay, 1–600. |
| `respawnMode` | `"wave"` | PvP accepts `"wave"` or `"cooldown"`. AI reinforcements always use waves. |
| `seed` | 0 | Zero chooses a seed at startup. Use 1–2147483646 for repeatable draws with the same event order. |

`attackers` and `defenders` each need 1–100 kits. Set each kit's relative
`weight` (1–10000), nonempty `clothes` list, `weapon`, `magazine`,
`attachments` list and `spares` (0–6). Use compatible DayZ class names.
Test changes in game to confirm items fit their slots.

### Daylight and weather

In both modes the server starts each round at noon on June 9 and selects
clear skies, cloud cover, rain or fog with equal probability. Consecutive
rounds can repeat. Rain intensity varies from 35–65% and fog density on
foggy rounds from 18–35%. The server logs the chosen values and holds them
until the next round. Weather uses its own random stream, so `seed` still
controls team and gear draws independently.

The server checks world time every two seconds, including in the lobby.
Before 09:00 or from 17:00 onward it resets the clock to noon.

### AI teams, difficulty and routes

One live human starts the countdown. Each round the server shuffles ready
humans and fills up to `minimumDefenders` defensive slots (1–32, default 4).
Of the remaining humans, `additionalPlayerAttackerPercentage` percent
(0–100, default 50) attack, rounded up. The rest defend. Six humans give
five defenders and one attacker. Set the percentage to 0 for everyone
to start on defence. Bots always attack and never count toward this split.

Late arrivals and eliminated defenders join the attackers while the round
continues. Human attackers use `respawnMode`. Each deployment assigns a
separate Expansion group to anyone in a shared group and sets West for
defenders or East for attackers. Teams are drawn again next round.

In [ai-assault.json](ai/ai-assault.json), `groupSize` (1–4, default 4)
applies to each of the 1–4 entries in `routes`. The four default routes
produce 16 bots. Each wave replaces only casualties on each route.
Bots use weighted attacker weapons and wear a Nasdara desert hunting jacket,
hunter pants, boonie hat and beige military boots. Human attackers keep
their preset clothing. Set `accuracyMin` and `accuracyMax` between 0 and 1
with the minimum no higher than the maximum. Defaults are 0.15 and 0.35.

Each route has a `gate` label, a zero-based `spawn` index into the
`attackers` array in `arena.json` and at least two ordered `points`.
Each point is an absolute `[east, north]` pair in metres. Both coordinates
must be greater than 0 and less than 1024.

## Verify startup and updates

Check the server profile's script logs for `[DSG] Lobby ready`. AI also
requires `[DSG.AI] Ready`. With one defender deployed and default routes,
look for `[DSG.AI] Spawned 16`. In PvP, a solo player starts as a defender.
Two players start one per side. Team ratios apply from three players onward.

| Log message | Check first |
| --- | --- |
| `[DSG] Invalid assault.json` | Restore the matching kit and rule defaults, then reapply edits within the ranges above. |
| `[DSG] Invalid arena.json or placement error` | Restore the arena from the same Workshop build as the loaded terrain. |
| `[DSG.AI] Invalid ai-assault.json` | Check team settings, spawn indices, waypoints and accuracy bounds against the active mission. |
| `[DSG.AI] Missing bot clothing` | AI practice stops before deployment. Verify the server installation includes the Nasdara character files and matches the client version. |

After a Workshop update, compare the new mode template with your deployed
mission. Updating the mod leaves the separate copy in `mpmissions/` unchanged.
Start from the new template, reapply compatible custom settings, refresh
changed public keys and confirm startup again. Each restart begins in the lobby.
