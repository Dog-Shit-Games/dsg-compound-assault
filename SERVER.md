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
| `respawnTime` | `1` | Keep the engine delay short. Human respawns are independent of AI waves. |
| `disableVoN`, `disable3rdPerson`, `disableCrosshair` | All `1` | The examples disable voice, third person and crosshairs. |

## Server profile

See the [server administration guide](https://github.com/Dog-Shit-Games/dsg-compound-assault/blob/main/SERVER-ADMIN.md)
for mission toggles, arena exclusions, a complete three-mode example and rollback.

At first startup DSG copies `mpmissions/DSG.deerisle/default-profile.json`
into the server's `-profiles` directory as **`DSG-Compound-Assault.json`**.
Edit the profile and restart. Upgrades leave existing profiles intact.

**Upgrading a defense-only server** — A profile without `missions` keeps
its original AI settings, preparation delay and `assault.json` round duration.
To enable both modes, back it up, copy the new template into its place
and transfer your settings into the CompoundDefense entry. An explicit
empty array or a playlist with every entry disabled is invalid.

The following example matches the shipped profile.

```json
{
  "missions": [
    {
      "type": "CompoundDefense",
      "enabled": 1,
      "roundsPerRotation": 2,
      "minimumPlayers": 1,
      "roundSeconds": 900,
      "attackDelaySeconds": 30,
      "arenas": [],
      "ai": {
        "enable": 1,
        "minWave": 4,
        "maxWave": 16,
        "intervalSeconds": 30,
        "maxActive": 32
      }
    },
    {
      "type": "TownAssault",
      "enabled": 1,
      "roundsPerRotation": 1,
      "minimumPlayers": 2,
      "roundSeconds": 900,
      "attackDelaySeconds": 120,
      "arenas": ["Red Church", "Schoolyard", "Rail Station", "Power Station"],
      "respawnSeconds": 30,
      "flag": {
        "raiseSeconds": 10,
        "lowerSeconds": 10,
        "holdSeconds": 120,
        "overtime": 1
      }
    }
  ]
}
```

### Mission rotation

The server walks `missions` in order. Set `enabled` to 0 to skip a mode,
or remove its entry. A one-entry array repeats that mission. Each entry
has its own arena order and advances only after a result.

| Field | How to configure it |
| --- | --- |
| `type` | Use `CompoundDefense`, `TownAssault` or `KMUCBreach` with this capitalization. |
| `roundsPerRotation` | Play 1–100 consecutive rounds before moving to the next entry. |
| `minimumPlayers` | Use 1–32 for defense or 2–32 for Town Assault and KMUC Breach. The lobby skips ineligible entries and waits if none qualify. |
| `roundSeconds` | Set 1–7200 seconds. KMUC includes the keycard delay. |
| `attackDelaySeconds` | Set 0–600 seconds of defender preparation. KMUC ignores this field. |
| `arenas` | List distinct names from `arenas.json` in order. An empty list uses all eligible arenas in file order. |

### KMUC Breach

To enable this optional mode, add the following object to the `missions`
array in `DSG-Compound-Assault.json` and restart the server. Use it as the
only entry for a dedicated KMUC server. Keep `arenas` empty. KMUC uses
fixed tunnel coordinates independent of the outdoor rotation.

```json
{
  "type": "KMUCBreach",
  "enabled": 1,
  "roundsPerRotation": 1,
  "minimumPlayers": 2,
  "roundSeconds": 900,
  "arenas": []
}
```

**We recommend a two-minute door delay.** After Deer Isle creates
`Deerisle/SecurityDoorConfig.json` under the server's `-profiles` directory,
stop the server, back up that file and change the existing
`"door_open_cooldown": 300` to `"door_open_cooldown": 120`. Preserve the
other fields and restart. This Deer Isle setting applies to the server.
DSG leaves the delay under your control. Allow enough round time for the
swipe, opening delay and assault.

Both squads deploy at once with one life each. US get the odd player and
use the US Operators pool. Each receives a purple card. OPFOR use the
human OpFor pool. Keep Expansion loaded for factions. KMUC disables
waves and the door's infected spawn. The first US swipe starts the native
alarm and opening timer. The door stays open for the fight and resets
between rounds, even when the round ends during the alarm.

US must eliminate OPFOR or control the tunnel within 4 m of the objective
at XYZ `7075 573.52 11620` for 15 continuous seconds after opening. A
conscious OPFOR player in the zone or the last conscious US player
leaving resets progress. OPFOR win on timeout or US elimination. There
is no overtime. A disconnected player loses their place in the round.

### Town Assault

This mode never spawns bots, even if an `ai` block is present. Keep Expansion AI
loaded for factions. The team settings in `ai-assault.json` apply only to
Compound Defense. SEALs (West) use the `Seal` role from the defenders pool.
OPFOR (East) draw from `Habibi`, `Habibi 2`, `Habibi 3` and `Habibi 4` in
the attackers pool. Keep these five roles in `assault.json`.

OPFOR deploy near the flag first. SEALs get the extra player on an odd
split and deploy after preparation. Dead or disconnected SEALs, late arrivals
and returning defenders reinforce OPFOR. Select Respawn on death. The server
waits for a living body, the attack start and the `respawnSeconds` cooldown
(0–600) before deploying reinforcements.

Each eligible arena needs a surveyed ground-level `flag` coordinate and
at least two routes. `sealLane` is a zero-based route index reserved for
SEAL insertion. OPFOR reinforcements use the remaining routes. Keep
at least 16 clear defender slots 3 m or more from the pole.

Use `flag.raiseSeconds` and `flag.lowerSeconds` (1–600) for the continuous
interactions at the pole. Each lower resets `flag.holdSeconds` (1–7200).
The last SEAL's death wins the round for OPFOR even with the flag up.
With `flag.overtime` enabled, a raise completed before timeout extends
play until the hold completes or OPFOR lower the flag. Otherwise the
hold must finish by the deadline.

### Compound Defense waves

- Set `ai.enable` to `false` or `0` to disable bots for this entry. DayZ writes booleans as
  `1` or `0`. Keep Expansion AI loaded for human team assignments.
  For two-player PvP also set `minimumDefenders` to `1` in the mission's
  `ai-assault.json` and leave `additionalPlayerAttackerPercentage` at `50`.
- `attackDelaySeconds` (0–600) gives defenders time to move before human
  attackers and the first enabled AI wave deploy. Zero deploys both teams
  together. This delay applies even when AI is off.
- `minWave` and `maxWave` (1–64, minimum ≤ maximum) count **new bots across
  all routes**. Each round starts at the minimum. Each wave adds four to
  the previous target until it reaches the maximum. Equal values fix the size.
- `intervalSeconds` (1–600) sets the gap between waves. Surviving bots
  stay in combat. `maxActive` (1–128) caps living bots across all waves.
  With no losses the first five default waves add 4, 8, 12, 8 and 0 bots.
  Excess is skipped. If three bots then die, the next wave adds up to three.
  Bots use the next free position on their route and skip spawns when the
  route has no clear positions left.
  Test higher limits on your hardware before hosting.

Use whole numbers. Invalid ranges or unreadable JSON suspend the mission
and leave the file in place for correction. When upgrading, move your old
`assault.json` value for `respawnSeconds` to `ai.intervalSeconds` if desired.
The old per-route `groupSize` is replaced by the total wave limits above.

## Mission configuration

All paths below are relative to `mpmissions/DSG.deerisle/`.
Edit the deployed mission files and restart the server to apply changes.

| File | Purpose |
| --- | --- |
| `init.c` | Use the supplied entry point with Expansion AI and the map-provided navigation. |
| `default-profile.json` | First-start mission rotation template. Edit the profile for an existing server. |
| `assault.json` | Shared countdown, result timing, seed, legacy round length and weighted loadouts. |
| `arenas.json` | Ordered rotation, staging, team spawns, cleanup and AI routes. Each route has a shared attacker spawn pool. |
| `cfgeffectarea.json`, `cfgundergroundtriggers.json` | Keep the supplied empty area and trigger lists. |
| `ai-assault.json` | Human team split and AI accuracy. |
| `expansion/settings/AIPatrolSettings.json` | Keep `Enabled` at `0` to suppress ambient Expansion patrols. DSG controls the attacking groups. |

### Round rules and kits

The default `assault.json` includes both kit pools.
Keep all fields. Timings are whole seconds.

| Field | Default | Effect and valid values |
| --- | --- | --- |
| `countdownSeconds` | 20 | Wait before defenders deploy, 1–600. |
| `roundSeconds` | 900 | Legacy profiles only. Survival time after attackers deploy, 1–7200. |
| `resultSeconds` | 15 | Result display before reset, 1–600. |
| `seed` | 0 | Zero chooses a seed at startup. Use 1–2147483646 for repeatable draws with the same event order. |

In Compound Defense, defenders draw US Operators kits. Human and AI attackers draw OpFor kits.
Both teams have Rifleman, Medic, Heavy and Marksman. OpFor adds Habibi
(AKM), Habibi 2 (Mosin), Habibi 3 (SKS) and Habibi 4 (CZ61). Defenders add
DMR (SR-25), Engineer (MPX and traps), Doorkicker (AA-12) and SEAL (HK416,
Benelli M4 loaded with slugs and a suppressed FNX-45). Other defenders
receive a loaded Glock 19. Humans roll independently at 12.5% per role.
The [source presets](https://github.com/jsirianni/dayz_config/tree/0d1fb5644c5ad328019ad1b07faee1e8eaaa53cf/loadouts_kits)
provide the base gear. Default kits include at least one bandage and omit
blood bags. They carry 50% more magazines (including the fitted one), smoke
grenades and each type of 40 mm round, rounded up once per item type.
Batteries, bandages and magazines start full, including
fitted magazines in both weapons. Both Heavy kits carry an M79 and loose rounds.
US Heavy carries an M60 with six 100-round magazines. OpFor Heavy carries
a PKP with five 250-round magazines. OpFor Marksman carries an FR-F2 with
eight 10-round magazines and the hunting-slot optic. The two spare rail optics from
the source preset are omitted because they do not fit the rifle.

When upgrading, install the matching `init.c` and `assault.json` with the PBO.
Reapply custom weights and timings to the new template. Both `attackers`
and `defenders` need 1–100 kits. Kit fields are listed below.

| Field | Meaning |
| --- | --- |
| `role`, `weight` | Role name and relative draw weight (1–10000) within this team. |
| `clothes` | Nonempty list of items worn directly, including a shoulder weapon if present. Internal-magazine shoulder weapons load from the first compatible loose ammo class in `cargo`. Repeat a dual-slot item to wear it in both slots. |
| `weapon`, `magazine`, `spares` | Primary in hands, fitted magazine class and number of additional magazines (attackers 1–11, defenders 0–11). |
| `sidearm` | Optional firearm object with `weapon`, `magazine`, `spares` (0–11) and optional `holster` naming a worn or mounted item. Set `suppressor` to fit a pistol suppressor. Without a holster the game finds inventory space. Omit for Brawlers. |
| `attachments` | Parts fitted directly to the primary. |
| `mounts` | Ordered pairs of `parent` and `item` class names. Use a worn item, weapon part or earlier mount as the parent. Fit goggles before their battery. |
| `cargo` | Additional supplies. Repeat class names for multiple copies. |

Use empty lists for unused attachments, mounts or cargo. Test edits in game
to confirm items fit. An equipment failure suspends the round.

### Time of day and weather

Town Assault starts at midnight on June 9. Each round has a 50% chance
of rain, a 25% chance of clear skies and a 25% chance of cloud cover.
The server keeps the whole round in the midnight hour, including the
OPFOR preparation period and any overtime.

Compound Defense starts at noon on June 9. Clear skies, cloud cover,
rain and fog are equally likely. The server resets the clock to noon
before 09:00 or from 17:00 onward.

The server checks world time every two seconds. It draws weather once
per round, logs the selected values and holds them until the next draw.
Rain intensity varies from 35–65% and fog density on foggy rounds from
18–35%. Weather uses a separate random stream from team and kit selection.

### Compound Defense teams, difficulty and routes

By default one live human starts the countdown. Each round the server shuffles ready
humans and fills up to `minimumDefenders` defensive slots (1–32, default 4).
Of the remaining humans, `additionalPlayerAttackerPercentage` percent
(0–100, default 50) attack, rounded up. The rest defend. Six humans give
five defenders and one attacker. Set the percentage to 0 for everyone
to start on defence. Bots always attack and never count toward this split.

After the lobby countdown, defenders deploy near the center with their kits.
The HUD counts down the configured opening delay. Human attackers wait
in staging until the attack starts. The survival timer starts then.
Losing the last defender still ends the round
during preparation.

Late arrivals and eliminated defenders join the attackers while the round
continues. Once the attack begins, human attackers deploy with gear
as soon as their character is available. If every spawn is blocked,
the HUD shows a waiting message and the server retries every 200 ms.
The server ignores the legacy
respawnMode setting. Each deployment assigns a
separate Expansion group to anyone in a shared group and sets West for
defenders or East for attackers. Teams are drawn again next round.

Waves split evenly across the 1–4 routes, rotating any extra slots.
Each bot rolls independently across all nine OpFor kits on every spawn.
The only Brawler is the Knight (one in nine). Knight carries a sword and wears a Great
Helm, chestplate, chainmail shirt and leggings, medieval boots and gloves.
Brawlers sprint along the same routes in separate groups with looting off.
The mod makes Expansion East and Brawlers mutually friendly. Both oppose West.

For AI-only melee kits set `brawler` to true in `attackers`, give `weapon` a
melee class, omit `magazine`, set `spares` to 0 and leave `attachments` and
`mounts` empty. Keep at least one firearm kit for human attackers. Remove
the Brawler entries to return to firearm-only waves.

In `ai-assault.json`, set `accuracyMin` and `accuracyMax` between 0 and 1
with the minimum no higher than the maximum. Defaults are 0.1875 and 0.4375.
Bots with firearms have unlimited reloads against all targets. Keep at least one spare
magazine in each attacker firearm kit so Expansion can reload.

Each route has a `gate` label, a zero-based `spawn` index into the
`attackers` array in `arenas.json` and at least two ordered `points`.
Each supplied route includes a `spawnPool` of 16 surveyed outdoor positions
shared by AI, human attackers and converted defenders. Each arena alternates
two close routes (60 m) and two far routes (100 m). Distances are measured
horizontally from the arena center. Individual positions vary by up to 4 m
to allow room for the group on clear ground. Coordinates are
absolute `[east, north]` pairs in metres, both greater than 0 and less than
16384. Install the matching mission including `arenas.json` and `init.c`
with the gameplay PBO. Back up local changes first.

Each supplied arena has 40 surveyed outdoor `defenders` positions for up to
32 players. At the end of the countdown, the server scans this list once from
a random slot, reserving one clear position per defender at least 2 m apart.
If there are too few, everyone stays protected in staging. The HUD shows
`WAITING FOR CLEAR DEFENDER SPAWNS` and the server retries every two seconds.
Preparation and combat timers start only after a successful reservation.
Custom arenas must provide enough clear positions for the configured team
size. Older eight-position lists no longer generate extra positions by offset.

Human attackers cycle through routes from a random starting slot, even
when AI is disabled. Each AI wave starts at a random slot on each assigned
route. The server checks occupancy, water, slope, body clearance and overhead
geometry before using a slot. A blocked pool never expands into nearby
terrain. Each route can supply at most 16 bots per wave, fewer if occupied.

When editing a route, move its pool too. The pool takes precedence over
`aiStart` and the indexed attacker coordinate. Older custom routes without
a pool search a bounded four-by-four grid at `aiStart` or, if omitted, the
indexed attacker coordinate. These candidates get the same runtime checks.
Keep at least 2 m between positions and check exits on the current map.
Allow room for the staging grid (21 m east by 9 m north). `center` and
`cleanupRadius` apply only to loose-item cleanup. They never restrict movement.

Keep at least two distinct named arenas in the map catalog. Each playlist
entry can use a subset, including a single arena. When possible the next
entry skips an immediate repeat of the previous arena. A cancelled countdown
does not advance the rotation. Restarting resets all cursors. To shorten
a test, set the entry's `roundSeconds` and the shared `resultSeconds`
in `assault.json`, then restore the defaults.

## Verify startup and updates

Check the server profile's script logs for both `[DSG] Lobby ready` and
`[DSG.AI] Ready`. After deployment look for `[DSG.AI] Spawned 4 wave=1 active=4` with
default settings. If these are missing, check the mission version, DeerIsle installation and mod load order before admitting players.

| Log message | Check first |
| --- | --- |
| `[DSG] Invalid assault.json` | Restore the matching kit and rule defaults, then reapply edits within the ranges above. |
| `[DSG] Invalid arenas.json` | Check names, coordinates, route indices and waypoint lists. |
| `[DSG.AI] Invalid ai-assault.json` | Check team settings and accuracy bounds against the active mission. |
| `[DSG] Invalid server profile` | Check the profile JSON against the shipped template. |
| `[DSG] Invalid mission type or settings` | Check the reported zero-based entry, timers, team minimum and wave limits. |
| `[DSG] Cannot place the objective` | Check the flag coordinate and nearby obstructions. |
| `[DSG] Cannot issue` | Check the named item's slot, attachment parent and available space. Confirm SNAFU Weapons and Forward Operator Gear match the mission. |

After a Workshop update, compare the new mission template with your deployed
mission. Updating the mod leaves the separate copy in `mpmissions/` unchanged.
Start from the new template, reapply compatible custom settings, refresh
changed public keys and confirm startup again. Each restart begins in the lobby.
