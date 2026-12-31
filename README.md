# DSG Compound Assault

A round-based DayZ mission on unmodified DeerIsle. One ready player starts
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

Each result advances one arena. After Castle Gates the rotation returns to Military.

| Rounds | Rotation |
| --- | --- |
| 1–4 | Military → Fairgrounds → Dairy Farm → Apartments |
| 5–8 | Industrial → Red Church → Rail Station → Hospital |
| 9–12 | Prison → Sawmill → Hotel → Radio Hill |
| 13–16 | Airfield → Schoolyard → Power Station → Castle Gates |

The HUD names the current arena. The mission uses existing buildings and
map navigation. There is no out-of-bounds rule.

- [Host on Deer Isle and check compatibility](SERVER.md)
- [Build and test](DEVELOPMENT.md)
- [Run locally](LOCAL.md)
- [Why armed Expansion AI fight at range](AI-POSITIONING.md)
- [Arena coordinates and routes](mission/arenas.json)
- [Project board](https://github.com/orgs/Dog-Shit-Games/projects/2) and [branch scope](https://github.com/Dog-Shit-Games/dsg-compound-assault/issues/30)

This branch replaces the custom terrain brief for the MVP. Publishing the
Workshop release is a separate step.
