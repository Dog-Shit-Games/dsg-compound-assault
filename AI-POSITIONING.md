# Why armed Expansion AI fight at range

**Keep the current threat distance while testing movement after contact.**
An attacker who spots a defender at 80 m can already be close enough for
Expansion to hold that distance with any of our four firearm kits. Lowering
the visibility limit risks delaying contact for attackers on the outer routes.

This investigation covers Compound Assault at `45f9a5e` and Expansion
1.9.88. The calculations below explain a plausible cause of the reported
long-range fights. We have not measured combat distances in a live round.

## What changes when a defender comes into view

[The mission](ai/assault.c) assigns each group a one-way route. During
combat, Expansion's [positioning state][position] and [firing state][fire]
both call `OverrideTargetPosition(target)`. A route into the compound
therefore does not guarantee continued forward movement during a firefight.

In the ordinary raised-weapon, clear-line-of-sight branch, Expansion
[calculates a distance from zeroing][zero]. With an optic it uses the
optic's `GetZeroingDistanceZoomMax()`. With iron sights it uses 30% of
the current muzzle's maximum zeroing distance. It caps the result at
1,000 m, then reduces it to the current target distance if closer.

For example, at 80 m the Rifleman's 200 m threshold becomes 80 m. The
calculation calls for no further advance. It also does not tell the
Rifleman to retreat to 200 m. Expansion can still [choose nearby cover
or a random position][cover]. The nearest eligible cover need not be
closer to the defender. Outside the threshold, the randomized offset
also makes forward progress uncertain.

## Current kits and a proposed experiment

| Armed attacker | Weapon and sight | Configured maximum | Estimated threshold | Range to test |
| --- | --- | ---: | ---: | ---: |
| Rifleman | MDAR SBR, EOTech EXPS3 | 200 m | 200 m | 20–35 m |
| Medic | Vector .45, EOTech EXPS3 | 200 m | 200 m | 10–20 m |
| Heavy | PKP, iron sights | 1,000 m | 300 m | 40–60 m |
| Marksman | FR-F2, Hunting Optic | 2,000 m | 1,000 m | 80–120 m |

To reproduce the estimates, match the [attacker attachments](mission/assault.json)
to `distanceZoomMax` in the installed SNAFU Weapons (Workshop 2443122116)
configs for `SNAFU_EOTech_EXPS3`, `SNAFU_HHuntingOptic` and `Snafu_PKP_NBlack_GUN`.
The Hunting Optic's discrete settings end at 1,200 m. Either value exceeds
the cap. Confirm the attached sight and actual getter result in DayZ before
tuning. The final column is a proposed movement preference only. Attackers
should still be able to shoot from farther away.

## Settings to hold constant

These values came from locally generated test profiles under
`build/ai/*/profile/ExpansionMod/Settings/AISettings.json`. Check the
host's active profile separately. The installed scripts in Expansion AI
(Workshop 2792982069, `addons/ai_scripts.pbo`) agree with the linked
release code on the positioning calculation.

| Control | Local baseline | Why keep it |
| --- | ---: | --- |
| `ThreatDistanceLimit` | 1,000 m | [Limits visibility][visibility] alongside environmental conditions. A smaller value can leave distant defenders unseen. |
| `MaxFlankingDistance` | 200 m | [Gates flanking][flank] by target distance. It does not set the desired firing distance. |
| `EnableFlankingOutsideCombat` | 0 | Changing pre-contact movement would complicate the comparison. |
| `SniperProneDistanceThreshold` | 0 | The distance-triggered prone behavior is already disabled. |

The mission sets armed movement limits to `(2, 3)` and Brawlers to
`(3, 3)`. Both already allow sprinting under threat. Keep
[armed accuracy](ai/ai-assault.json) at 0.1875–0.4375 for both runs.

## How to test a change

No preferred engagement distance setting was found in this release.
Changing optics could affect positioning, but would also change the kits.
The first experiment should instead test a movement change scoped to DSG
firearm bots. Outside the proposed range, favor reachable cover that closes
distance between bursts. Preserve normal behavior for lost contact,
injury, reloads, explosives, melee and unreachable targets. Leave Brawlers,
human players and unrelated Expansion AI alone.

1. Start with Military. Hold defender position, lane, weather, wave size
   and kit mix constant. Repeat with a clear approach and a cover-rich
   approach. Compare stock behavior and the experiment over equal numbers
   of waves. Record the map, mod versions and sample counts by role.
2. Log spawn, first acquisition, first shot and distance to the same
   defender at contact and 10, 20 and 30 seconds later. Record death,
   lost sight and target switches separately. Include bots that never
   acquire a defender in the acquisition rate.
3. Compare median distance closed by role, stationary time, the share of
   spawns reaching 30 m and compound entry. Check kills and survival time
   for balance. Reject a change that improves closing distance by excluding
   distant attackers from the fight.
4. Confirm the result with live defenders across multiple arenas. The
   [local navigation test](LOCAL.md) checks lane entry on Military and
   cannot establish how attackers behave under sustained fire.

[position]: https://github.com/salutesh/DayZ-Expansion-Scripts/blob/bd99afcf566ccef2cc3cf78682ae21ee04eac72a/DayZExpansion/AI/Scripts/4_World/DayZExpansion_AI/Classes/FSM/states/fighting/eaistate_fighting_positioning.c#L145
[fire]: https://github.com/salutesh/DayZ-Expansion-Scripts/blob/bd99afcf566ccef2cc3cf78682ae21ee04eac72a/DayZExpansion/AI/Scripts/4_World/DayZExpansion_AI/Classes/FSM/states/fighting/eaistate_fighting_fireweapon.c#L35
[zero]: https://github.com/salutesh/DayZ-Expansion-Scripts/blob/bd99afcf566ccef2cc3cf78682ae21ee04eac72a/DayZExpansion/AI/Scripts/4_World/DayZExpansion_AI/Entities/AI/eAIBase.c#L5322-L5479
[cover]: https://github.com/salutesh/DayZ-Expansion-Scripts/blob/bd99afcf566ccef2cc3cf78682ae21ee04eac72a/DayZExpansion/AI/Scripts/4_World/DayZExpansion_AI/Entities/AI/eAIBase.c#L5490-L5688
[flank]: https://github.com/salutesh/DayZ-Expansion-Scripts/blob/bd99afcf566ccef2cc3cf78682ae21ee04eac72a/DayZExpansion/AI/Scripts/4_World/DayZExpansion_AI/Entities/AI/eAIBase.c#L5715-L5721
[visibility]: https://github.com/salutesh/DayZ-Expansion-Scripts/blob/bd99afcf566ccef2cc3cf78682ae21ee04eac72a/DayZExpansion/AI/Scripts/4_World/DayZExpansion_AI/Entities/AI/eAIBase.c#L9444-L9535
