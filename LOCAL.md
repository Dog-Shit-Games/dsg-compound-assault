# Local Deer Isle testing

Use Windows, Python 3.12+, Steam, DayZ and all eight subscriptions in
[the load order](SERVER.md#load-order). Set `DSG_DAYZ` to the DayZ
installation and `DSG_WORKSHOP` to the `steamapps/workshop/content/221100`
folder if outside the default Steam library. Close other DayZ processes.

```powershell
python build.py
./local.ps1 Check
./local.ps1 Test
```

Test builds the unsigned ZIP, checks its manifest and stages an isolated,
silent DayZDiag server on loopback. It injects synthetic identities into
the staged mission only. It checks every kit, including full batteries,
bandages and magazines, then exercises the actual AI groups, solo
combat, timeout, conversion, cleanup and 18 deployments through wraparound.
It also checks the generated server profile, outer OpFor spawns, human play
with AI off and overlapping waves up to the live cap. The probe shortens
timers after the first opening and caps the navigation test at four bots.
Allow up to 14 minutes for the test. Only Military checks AI lane entry.
Review the reported `build/ai/` run directory for logs. A stock-map compile
failure blocks this test even before DSG loads. See [compatibility](SERVER.md#compatibility).

After building, run `python -m tools.assault waves` for the Military
wave regression. It checks all attacker kits, simulates two players,
forces one failed bot and replays the old lights-first AKM packing order.
It checks a replacement attacker and advancing server status across three
waves with the default reinforcement interval. Use two connected clients
to verify the actual respawn screen and HUD separately.

For manual play `./local.ps1 Play` uses the last build and launches a
windowed, silent client on the secondary display. Exit the client to close
the private server. After the first successful server start, edit
`local/play-profile/DSG-Compound-Assault.json` and restart Play to change
[missions and waves](SERVER.md#server-profile). Each Play session uses fresh logs
and storage. Test always uses a clean profile.

For a separate local dedicated installation use
`./local.ps1 Start -ServerRoot <path>`, `./local.ps1 Logs` and
`./local.ps1 Stop`. Start uses `local/profile/DSG-Compound-Assault.json`
and preserves an existing mission. Reconcile it
with the latest build before testing. Never use the unsigned loopback
configuration for public hosting.

## Town Assault

After building, run `python -m tools.assault town` on the test machine.
The silent probe uses five synthetic players for eighteen shortened rounds.
It checks solo fallback, legacy settings, the four flag locations, teams,
reinforcement timing, action conditions and server completion callbacks.
It also checks wet and dry nights, recovery from a daylight clock jump
and the return to daytime for Compound Defense. Round 15 deliberately fails
flag creation. The probe checks for a reset and verifies that all five
players have damage enabled after deployment in round 18.
The probe skips the actual input hold and network delivery.

For live acceptance, join with five clients and verify that three SEALs
wait through preparation while two OPFOR move freely. Check the HUD,
pole visibility and approaches from both sides in dry and rainy conditions.
Check how the SEAL night vision advantage affects OPFOR visibility and balance. Confirm
interrupting an action cancels it, lowering clears all progress, and
a completed hold wins in overtime. Reconnect a SEAL and verify OPFOR
deployment, then eliminate the last SEAL. Check cleanup and AI returning
on the next Compound Defense round.

## Personal kill counts

With two clients, set minimumDefenders to 1 and the extra attacker
percentage to 100. Check both start at zero. Have the defender kill a
bot and then the human attacker. Only the defender should see AI kills 1
and Player kills 1. After respawning, have the attacker kill the defender.
Confirm the attacker sees 0 and 1 through the result and both clients
see zero after reset.

For conversion, start three ready clients with minimumDefenders set to 2
and additionalPlayerAttackerPercentage set to 100. Repeat the two kills,
then let the attacker kill the scoring defender while the other defender
survives. Check the scorer still sees 1 and 1 after respawning as an
attacker and again after reconnecting during that round.

The headless probe checks scoring and server-side formatting using synthetic
identities. The portable package test checks the RPC and widget bindings
statically. Only connected clients exercise delivery and rendering.

## KMUC Breach

Run `python build.py` and `python -m tools.assault kmuc`. This uses a fresh
test profile and 32 synthetic players. It shortens the native card delay
to 15 seconds in the test process and invokes the server action directly.
Check both rounds, all 51 floor positions, card distribution, zero waves,
an interrupted opening, contested capture and the closed door on reset.

With connected clients, [enable the mode](SERVER.md#kmuc-breach) and use
the recommended 120 seconds. Check both sides can stand and move, US can
stow their weapons and use the reader, OPFOR cannot swipe, and both hear
the siren. Time the opening, walk through the door, then contest the tunnel
and complete the hold. Repeat after a disconnect and a death. Check late
joiners and replacement bodies wait, and the next round starts closed.
