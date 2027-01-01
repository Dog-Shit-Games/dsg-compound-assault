# DSG Compound Assault

A round-based DayZ mission on unmodified DeerIsle. Fresh servers rotate
two rounds of **Compound Defense** followed by **Town Assault**. Solo
players continue playing Compound Defense. Hosts can [configure the
rotation](SERVER.md#server-profile) or run a single mode. **KMUC Breach** is opt-in.
Existing profiles keep their defense-only settings until upgraded.

## KMUC Breach

[Enable KMUC](SERVER.md#kmuc-breach) for a human-only round at the Mount
Katahdin blast door. Both teams deploy together. US Operators start outside
with purple keycards. Put a card in your hands and use the reader. OPFOR
start inside and can reposition while the alarm runs.

US win by eliminating OPFOR or holding the tunnel about 25 m beyond the
door uncontested for 15 seconds. The HUD shows distance after the door
opens. OPFOR win by eliminating US or running out the clock. Everyone
gets one life. Respawns, reconnects and late arrivals wait for the next round.

## Town Assault

Every assault takes place at night. Each round has a 50% chance of rain.

Three SEALs attack two OPFOR defenders in a five-player game. Teams are
drawn evenly with any extra player on the SEAL side. OPFOR get two minutes
to organize around the flag while SEALs wait in staging. There are no AI
patrols or waves.

Approach the pole and hold the raise action for 10 seconds. SEALs win
if the flag then stays up for two uninterrupted minutes. OPFOR can hold
the lower action for 10 seconds to reset the timer. At the 15-minute
combat limit, a raised flag keeps the round in overtime until capture
or a successful lower. OPFOR win if time expires with the flag down
or the last SEAL dies.

Each SEAL has one life. Select Respawn after dying to return as OPFOR
with a Habibi kit. OPFOR reinforcements have a 30-second cooldown.
The HUD shows flag distance and status, surviving SEALs and personal
player kills. The rotation is Red Church → Schoolyard → Rail Station →
Power Station.

## Compound Defense

One ready player starts
the countdown. Up to four friends defend together by default. Defenders
get 30 seconds to move into position before human attackers and the first
four Expansion AI deploy from two close routes (60 m) and two far routes (100 m).
Fresh waves arrive every
30 seconds, growing by four up to 16 per wave with at most 32 live AI.
Hosts can [tune waves or turn them off](SERVER.md#server-profile).
Survive the next 15 minutes to win. If you die while another
defender remains, select Respawn to return as an equipped attacker as soon as combat is underway.
Only AI reinforcements wait for waves. The last
defender's death ends the round.

The HUD shows your **AI kills** and **Player kills** for the round. Only
enemy deaths that the server can attribute to you or your held weapon count.
Totals survive respawns, team changes and reconnects, stay visible through
the result and reset for the next round.

Defenders use US Operators kits. Attackers, including AI, use OpFor kits.
Both sides have Rifleman, Medic, Heavy and Marksman. Defenders also have
DMR, Engineer, Doorkicker and SEAL. Human attackers also have four Habibi
variants. Each human role has a one-in-eight chance on its team.
AI draw equally from the eight OpFor firearm kits and a ninth kit,
the fully armored Knight who rushes the objective with a sword.
Firearm kits require SNAFU Weapons and Forward Operator Gear.

The defense rotation advances independently. The server skips the next
arena if it just hosted the other mode and another arena is available.

| Order | Defense arenas |
| --- | --- |
| 1–4 | Military → Fairgrounds → Dairy Farm → Apartments |
| 5–8 | Industrial → Red Church → Rail Station → Hospital |
| 9–12 | Prison → Sawmill → Hotel → Radio Hill |
| 13–16 | Airfield → Schoolyard → Power Station → Castle Gates |

The HUD names the current arena. The mission uses existing buildings and
map navigation. There is no out-of-bounds rule.

If status updates stop, the HUD keeps the last snapshot. It warns in
yellow after four seconds and red after fifteen. Treat the displayed
timers as stale until the warning clears. A failed player loadout or flag
placement ends the round with a five-second reset countdown. The server
logs the arena, round and reason before continuing the rotation.

AI can deploy without a spare machete, flashlight or flare if cargo is
tight. If a bot cannot spawn or equip its required gear, the server logs
and skips that bot. Surviving squads, respawns and later waves continue.

- [Enable or disable missions and arenas](SERVER-ADMIN.md)
- [Host on Deer Isle and check compatibility](SERVER.md)
- [Build and test](DEVELOPMENT.md)
- [Run locally](LOCAL.md)
- [Why armed Expansion AI fight at range](AI-POSITIONING.md)
- [Arena coordinates and routes](mission/arenas.json)
- [Project board](https://github.com/orgs/Dog-Shit-Games/projects/2) and [branch scope](https://github.com/Dog-Shit-Games/dsg-compound-assault/issues/30)

This branch replaces the custom terrain brief for the MVP. Publishing the
Workshop release is a separate step.
