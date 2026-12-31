# Host DSG Compound Assault on Deer Isle

Use a **dedicated match instance**. Back up your mission, profile and server
config. Select the supplied mission instead of merging its `init.c` into a
survival mission. Use fresh storage and a separate profile. DSG owns spawning,
inventory and rounds. It runs without the Central Economy and deletes loose
inventory within the previous arena's cleanup radius on reset.

## Compatibility

First confirm the server and clients can run stock DeerIsle with CF.
On local Windows DayZDiag 1.30.164484, DeerIsle (1602372402) with CF alone
failed before mission startup with unexpected `ref` in JMC_AreaTriggerEvents
and AdmiralsDivingMod. Verify your server build separately. A compatible
map and game version are required. No map scripts or overrides are shipped.

## Load order

Load all nine mods in order on both the server and clients. Use `-mod` on the server.

| Order | Workshop item | ID | Example server folder |
| --- | --- | --- | --- |
| 1 | [CF](https://steamcommunity.com/sharedfiles/filedetails/?id=1559212036) | `1559212036` | `@CF` |
| 2 | [Dabs Framework](https://steamcommunity.com/sharedfiles/filedetails/?id=2545327648) | `2545327648` | `@DabsFramework` |
| 3 | [DayZ-Expansion-Licensed](https://steamcommunity.com/sharedfiles/filedetails/?id=2116157322) | `2116157322` | `@ExpansionLicensed` |
| 4 | [DayZ-Expansion-Core](https://steamcommunity.com/sharedfiles/filedetails/?id=2291785308) | `2291785308` | `@ExpansionCore` |
| 5 | [DayZ-Expansion-AI](https://steamcommunity.com/sharedfiles/filedetails/?id=2792982069) | `2792982069` | `@ExpansionAI` |
| 6 | [DeerIsle](https://steamcommunity.com/sharedfiles/filedetails/?id=1602372402) | `1602372402` | `@DeerIsle` |
| 7 | [SNAFU Weapons](https://steamcommunity.com/sharedfiles/filedetails/?id=2443122116) | `2443122116` | `@SNAFUWeapons` |
| 8 | [Forward Operator Gear](https://steamcommunity.com/sharedfiles/filedetails/?id=2931560672) | `2931560672` | `@ForwardOperatorGear` |
| 9 | [DSG Compound Assault](https://steamcommunity.com/sharedfiles/filedetails/?id=3866568234) | `3866568234` | `@DSG-Compound-Assault` |

Copy each loaded mod's public `.bikey` into the server's `keys/` folder.
Keep the `.bisign` files beside their PBOs. Use your installed folder names
or paths in place of the example aliases.

```text
"-mod=@CF;@DabsFramework;@ExpansionLicensed;@ExpansionCore;@ExpansionAI;@DeerIsle;@SNAFUWeapons;@ForwardOperatorGear;@DSG-Compound-Assault"
```

## Install the mission

1. Stop the server. Use the same release on both sides. The development
   ZIP is unsigned. For signed hosting, sign the gameplay PBO and distribute
   the matching mod and public key before deployment. Replace the DSG mod
   folder as a unit so obsolete addons cannot load.
2. Copy the complete `mpmissions/DSG.deerisle/` from the build or matching
   Workshop server files to `<server>/mpmissions/DSG.deerisle/`. Verify
   `init.c` is directly inside it. Leave the existing Deer Isle mission intact.
3. Edit your existing server config as below. The bundled `serverDZ.cfg`
   is only for unsigned loopback development. Keep signature verification
   enabled when hosting.
4. Start with all nine mods. Check the server logs and connect a client.

### Server configuration

In the active server config, set the existing `class Missions` block to
load deerisle.

```cpp
class Missions
{
    class DayZ
    {
        template = "DSG.deerisle";
    };
};
```

| Top-level setting | Example | Administrator guidance |
| --- | --- | --- |
| `maxPlayers` | 32 in development | Use 1 to 32 human slots. Performance at 32 is unverified. |
| `verifySignatures`, `forceSameBuild` | `2`, `1` | Keep signature checks enabled. The repository's development config disables them. |
| `respawnTime` | `1` | Keep the engine delay short. Configure attacker timing in `assault.json`. |
| `disableVoN`, `disable3rdPerson`, `disableCrosshair` | All `1` | The examples disable voice, third person and crosshairs. |

## Mission configuration

All paths below are relative to `mpmissions/DSG.deerisle/`.
DSG reads its JSON from the active mission at startup. Edit the deployed
copy and restart the server. No PBO rebuild or DSG profile directory is needed.

| File | Purpose |
| --- | --- |
| `init.c` | Use the supplied entry point with Expansion AI and the map-provided navigation. |
| `assault.json` | Round rules and weighted loadouts. |
| `arenas.json` | Ordered rotation, staging, team spawns, cleanup and AI routes. AI routes can override the indexed attacker spawn with an absolute position. |
| `cfgeffectarea.json`, `cfgundergroundtriggers.json` | Keep the supplied empty area and trigger lists. |
| `ai-assault.json` | Human team split, group size and accuracy. |
| `expansion/settings/AIPatrolSettings.json` | Keep `Enabled` at `0` to suppress ambient Expansion patrols. DSG controls the attacking groups. |

### Round rules and kits

The default `assault.json` includes both kit pools.
Keep all fields. Timings are whole seconds.

| Field | Default | Effect and valid values |
| --- | --- | --- |
| `countdownSeconds` | 20 | Wait before defenders deploy, 1–600. |
| `roundSeconds` | 900 | Survival time after attackers deploy, 1–7200. |
| `resultSeconds` | 15 | Result display before reset, 1–600. |
| `respawnSeconds` | 30 | AI reinforcement interval in seconds, 1–600. |
| `seed` | 0 | Zero chooses a seed at startup. Use 1–2147483646 for repeatable draws with the same event order. |

Defenders draw US Operators kits. Human and AI attackers draw OpFor kits.
Each player rolls independently with a 25% chance each for Rifleman,
Medic, Heavy and Marksman. Roles can repeat. The [source presets](https://github.com/jsirianni/dayz_config/tree/3058045b59af9ffcd7cf2ebc872d451c9cfbde61/loadouts_kits)
provide the base gear. Default kits include at least one bandage and omit
blood bags. They carry 50% more magazines (including the fitted one), smoke
grenades and each type of 40 mm round, rounded up once per item type.
Batteries, bandages and magazines start full, including
the magazine in the primary weapon. Heavy kits carry an M79 and loose rounds.

When upgrading, install the matching `init.c` and `assault.json` with the PBO.
Reapply custom weights and timings to the new template. Both `attackers`
and `defenders` need 1–100 kits. Each kit requires these fields.

| Field | Meaning |
| --- | --- |
| `role`, `weight` | Role name and relative draw weight (1–10000) within this team. |
| `clothes` | Nonempty list of items worn directly, including a shoulder weapon if present. |
| `weapon`, `magazine`, `spares` | Primary in hands, fitted magazine class and number of additional magazines (attackers 1–8, defenders 0–8). |
| `attachments` | Parts fitted directly to the primary. |
| `mounts` | Ordered pairs of `parent` and `item` class names. Use a worn item, weapon part or earlier mount as the parent. Fit goggles before their battery. |
| `cargo` | Additional supplies. Repeat class names for multiple copies. |

Use empty lists for unused attachments, mounts or cargo. Test edits in game
to confirm items fit. An equipment failure suspends the round.

### Daylight and weather

The server starts each round at noon on June 9 and selects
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

After the lobby countdown, defenders deploy with their kits and have 30
seconds to move. The HUD counts down to the attack. Human attackers wait
in staging until the first AI wave. The survival timer and reinforcement
waves start at that point. Losing the last defender still ends the round
during preparation.

Late arrivals and eliminated defenders join the attackers while the round
continues. Once the attack begins, human attackers deploy with gear
as soon as their character is available. The server ignores the legacy
respawnMode setting. Each deployment assigns a
separate Expansion group to anyone in a shared group and sets West for
defenders or East for attackers. Teams are drawn again next round.

In `ai-assault.json`, `groupSize` (1–4, default 4)
applies to each of the 1–4 entries in each arena’s `routes`. The four default routes
produce 16 bots. Each wave replaces only casualties on each route.
Each bot rolls independently across all eight OpFor kits on every spawn.
Four equally weighted melee kits give a combined 50% Brawler chance.
Slugger, Axeman and Smasher wear civilian clothes and carry a baseball bat,
firefighter axe or sledgehammer. Knight carries a sword and wears a Great
Helm, chestplate, chainmail shirt and leggings, medieval boots and gloves.
Brawlers sprint along the same routes in separate groups with looting off.
The mod makes Expansion East and Brawlers mutually friendly. Both oppose West.

For AI-only melee kits set `brawler` to true in `attackers`, give `weapon` a
melee class, omit `magazine`, set `spares` to 0 and leave `attachments` and
`mounts` empty. Keep at least one firearm kit for human attackers. Remove
the Brawler entries to return to firearm-only waves.

Set `accuracyMin` and `accuracyMax` between 0 and 1
with the minimum no higher than the maximum. Defaults are 0.1875 and 0.4375.
Bots with firearms have unlimited reloads against all targets. Keep at least one spare
magazine in each attacker firearm kit so Expansion can reload.

Each route has a `gate` label, a zero-based `spawn` index into the
`attackers` array in `arenas.json` and at least two ordered `points`.
The optional `aiStart` overrides the indexed spawn for bots on every wave.
The supplied AI starts are 50% farther from the arena center along the
same bearings. To install the 16-arena rotation, back up any customizations
and replace the mission’s `arenas.json` before restarting.
Each point is an absolute `[east, north]` pair in metres. Both coordinates
must be greater than 0 and less than 16384. The server uses the terrain height at each point.
Keep spawns outdoors, clear of walls, water and raised floors. Allow room
for the staging grid (21 m east by 9 m north), bot lines (3.6 m east)
and human attackers (6 m north). `center` and `cleanupRadius` apply only
to loose-item cleanup. They never restrict movement.

The mission starts at the first entry in `arenas.json`. It advances once
after each result and wraps around. A cancelled countdown keeps the same
arena. Restarting begins at Military with the supplied config. Keep at
least two distinct named arenas. For a quick rotation test set
`roundSeconds` to 30 and `resultSeconds` to 5, then restore the defaults.

## Verify startup and updates

Check the server profile's script logs for both `[DSG] Lobby ready` and
`[DSG.AI] Ready`. After deployment look for `[DSG.AI] Spawned 16` with
default settings. If these are missing, check the mission version, DeerIsle installation and mod load order before admitting players.

| Log message | Check first |
| --- | --- |
| `[DSG] Invalid assault.json` | Restore the matching kit and rule defaults, then reapply edits within the ranges above. |
| `[DSG] Invalid arenas.json` | Check names, coordinates, route indices and waypoint lists. |
| `[DSG.AI] Invalid ai-assault.json` | Check team settings, group size and accuracy bounds against the active mission. |
| `[DSG] Cannot issue` | Check the named item's slot, attachment parent and available space. Confirm SNAFU Weapons and Forward Operator Gear match the mission. |

After a Workshop update, compare the new mission template with your deployed
mission. Updating the mod leaves the separate copy in `mpmissions/` unchanged.
Start from the new template, reapply compatible custom settings, refresh
changed public keys and confirm startup again. Each restart begins in the lobby.
