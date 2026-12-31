# Manage missions and arenas

For server operators and AI agents running DSG Compound Assault on Deer Isle.
To change the rotation, edit **`<profiles>/DSG-Compound-Assault.json`** on the
target server. Preserve everything outside the requested change. A restart
loads the new playlist and resets its position.

## Find the active files

Read the running server's launch arguments or service definition. Resolve
`-profiles` for that instance and confirm the active mission is `DSG.deerisle`.
Below, `<mission>` means the deployed `mpmissions/DSG.deerisle/` directory.
Use the files from the installed version, especially on customized servers.

| File | Use |
| --- | --- |
| `<profiles>/DSG-Compound-Assault.json` | Edit the `missions` array here. It controls mode order, enabled state, arena selection, timers and waves. |
| `<mission>/default-profile.json` | First-start template. DSG copies it only when the active profile is missing. |
| `<mission>/arenas.json` | Read exact names, order, positions and routes here. Leave the catalog intact when changing rotation. |
| `<mission>/assault.json` | Shared timings and kits. |
| `<mission>/ai-assault.json` | Compound Defense team split and AI accuracy. |
| `<profiles>/Deerisle/SecurityDoorConfig.json` | Deer Isle owns the door timer. Change it only when requested. The suggested `door_open_cooldown` is 120 seconds. |

If a running server seems to lack a profile, verify the instance and path
before creating anything. On a fresh installation, first startup creates it.
A profile without `missions` runs legacy Compound Defense. To migrate, back it
up, start with the matching template, carry over `ai` and `attackDelaySeconds`
into Compound Defense and copy its old `roundSeconds` from `assault.json`.
Disable any newly introduced modes the operator did not request.

## Which arenas can run?

| Mission type | Eligible locations in the shipped version | Meaning of `"arenas": []` |
| --- | --- | --- |
| `CompoundDefense` | Military, Fairgrounds, Dairy Farm, Apartments, Industrial, Red Church, Rail Station, Hospital, Prison, Sawmill, Hotel, Radio Hill, Airfield, Schoolyard, Power Station, Castle Gates | All 16 in catalog order |
| `TownAssault` | Red Church, Rail Station, Schoolyard, Power Station | All four in catalog order |
| `KMUCBreach` | Fixed KMUC tunnel | Required. Keep the list empty. |

For a custom catalog, Town Assault requires a two-coordinate `flag`, at
least two routes and a valid zero-based `sealLane`. The template orders
Schoolyard before Rail Station. Clearing its list switches to catalog order.

## Change only what was requested

- **Disable a mission.** Set its `enabled` to `0`. Keep its other settings
  so it can be re-enabled. To disable only defense bots, use `ai.enable` instead.
- **Enable a mission.** Set `enabled` to `1`. If the entry is absent, add
  the corresponding object from the example below. Avoid adding a second
  copy of an existing entry. Keep at least one mission enabled.
- **Enable an arena.** Add its exact name once to the target mission's
  explicit list. If the list is empty, every eligible arena is already active.
  Adding a single name to an empty list restricts play to that arena.
- **Disable an arena.** For an explicit list, remove the name and preserve
  the remaining order. For an empty list, first expand it to all eligible
  names in catalog order. If removing the last name would leave no arenas,
  disable the mission if authorized or ask which arena should remain.
  An empty list would bring every eligible arena back.
- **Change frequency.** Set `roundsPerRotation` on each relevant entry.
  For alternating Town Assault and KMUC only, disable Compound Defense
  and set both PvP entries to `1`. With fewer than two players the lobby waits.

For example, to run Town Assault only at Red Church and Schoolyard, set
that entry's `arenas` value to this array.

```json
["Red Church", "Schoolyard"]
```

To disable Apartments in an unrestricted Compound Defense rotation, set
its `arenas` value to the other 15 shipped names in order.

```json
[
  "Military", "Fairgrounds", "Dairy Farm", "Industrial", "Red Church",
  "Rail Station", "Hospital", "Prison", "Sawmill", "Hotel", "Radio Hill",
  "Airfield", "Schoolyard", "Power Station", "Castle Gates"
]
```

## Complete example with all three missions enabled

This example adds optional KMUC Breach to the [shipped template](mission/default-profile.json).
Use individual entries when editing an existing profile. With enough players,
it runs two defense rounds, one town round and one bunker round. Each entry
advances its own arena list. The server skips modes below their player
minimum and avoids immediate arena repeats when another choice exists.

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
      "arenas": [
        "Red Church",
        "Schoolyard",
        "Rail Station",
        "Power Station"
      ],
      "respawnSeconds": 30,
      "flag": {
        "raiseSeconds": 10,
        "lowerSeconds": 10,
        "holdSeconds": 120,
        "overtime": 1
      }
    },
    {
      "type": "KMUCBreach",
      "enabled": 1,
      "roundsPerRotation": 1,
      "minimumPlayers": 2,
      "roundSeconds": 900,
      "arenas": []
    }
  ]
}
```

## Validate, apply and roll back

1. Save a timestamped backup of the active profile. Prepare the edited JSON
   in a temporary file. Parse it and compare it with the backup. Confirm
   only the requested keys and entries changed.
2. Check every entry, **including disabled ones**. The loader validates
   mission settings and resolves arena names before skipping disabled
   entries. Use exact capitalization and distinct eligible names per list.
   Require a nonempty `missions` array and at least one enabled entry.
3. Check `roundsPerRotation` (1–100), `roundSeconds` (1–7200),
   `attackDelaySeconds` (0–600) and `minimumPlayers` (1–32 for defense,
   2–32 for PvP). See [SERVER.md](SERVER.md#mission-rotation) for the
   mode-specific fields. `build.py --check-config` checks kit rules and the
   arena catalog only. It cannot validate the active playlist.
4. Apply the file and restart the correct instance within the authorized
   maintenance window. If the restart is deferred, report that the changes
   are pending. Check fresh script logs for `[DSG] Lobby ready` and
   `[DSG.AI] Ready`. Confirm the selected mode and arena in a line such as
   `[DSG] TownAssault at Red Church` and check the HUD as rounds advance.
   PvP rounds do not spawn AI waves.
5. If the edit prevents startup or gives the wrong rotation, restore the
   backup, restart and verify again. Report the edited path, backup path,
   effective rotation, restart status and any remaining verification.

See [Playlist.c](mod/scripts/5_Mission/Playlist.c) for the loader and
[SERVER.md](SERVER.md#verify-startup-and-updates) for startup diagnostics.
