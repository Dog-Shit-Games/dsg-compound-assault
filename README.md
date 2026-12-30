# DSG Compound Assault

## Start here

Hosting [DSG Compound Assault on Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3866568234)?
See the [server administrator guide](SERVER.md) for required Expansion AI
dependencies, load order, mission files and configuration.

Sirocco is a generated DayZ world. The implementation and local build tools
are already in this checkout. The original brief below describes the goals.

1. Read [AGENTS.md](AGENTS.md) for the GitHub CLI, issue workflow and
   operator-assisted authentication. Check the [project board](https://github.com/orgs/Dog-Shit-Games/projects/2/views/2)
   and the assigned issue before choosing work.
2. Follow [Build Sirocco](DEVELOPMENT.md) for the working baseline, source
   files, clean build and tests. Start map edits in [terrain/sirocco.json](terrain/sirocco.json).
3. Choose [a timed inspection or solo free roam](DEVELOPMENT.md#preview-the-map)
   for visual review. Use the [server guide](LOCAL.md) for a multiplayer test.
   Solo inspection bypasses the lobby and round timer.

Editing Sirocco on a server with VPPAdminTools? Follow the
[Object Builder handoff](VPP.md) to save a building set and submit it for
inclusion in the default map.

## Original implementation brief

DayZ Standalone mod — implementation brief for Codex

Objective: Build and deliver a complete, playable asymmetric multiplayer game mode with an original custom map, using Codex automation end to end and minimizing manual map editing, asset work, compilation and testing.

## 1. Repository and delivery

Create a private repository in Dog-Shit-Games named dsg-compound-assault, or use it if it already exists. Do not overwrite existing work. Initialize the main branch, README, AGENTS.md, build scripts, CI configuration and appropriate ignore rules.

Read the applicable conventions and asset-development workflow in Dog-Shit-Games/dsg-design before developing custom assets. Reuse centralized tooling where appropriate; do not duplicate it unnecessarily.

Create a tracking issue for this brief and break the work into reviewable milestones or issues. Implement through small, independently testable changes and pull requests. Record architectural decisions, known limitations and reproducible build commands.

Deliver source assets, map generator, gameplay scripts, configuration, packaging scripts, deployable PBOs or documented build artifacts, sample server mission and instructions to launch a private multiplayer test server. The initial release target is a playable prototype, not public Workshop publication.

## 2. Custom map

Create an original fictional North African security compound environment with a dry, early-2010s architectural aesthetic. The compound is the primary playable area; the surrounding terrain should be predominantly open, with sparse brush and a small number of structures. Use entirely fictional geography and building layouts rather than recreating a real attack site or historical incident.

Use DayZ vanilla assets where suitable to minimize custom modeling and dependencies. Create original buildings, textures or props only when required for the desired aesthetic. Use assets with verified permissions and record their provenance.

Keep the terrain compact, visually cohesive and performant. Establish map size and player capacity through a prototype; expose configurable gameplay settings rather than baking them into the terrain.

Prioritize a reliable world with working collision, ground surfaces, lighting, doors and usable interiors where relevant. Address obvious clipping, floating objects, traversal defects and misplaced assets.

## 3. Game mode requirements

Two teams: attackers and defenders. Assign players at the start of each round using a server-configurable team ratio. Keep all authoritative match state on the server.

Attackers receive randomized, weighted in-game gear presets ranging from very poor to reasonably equipped. Presets must be valid, configurable and reproducible for tests.

Defenders receive higher-quality contractor-themed in-game equipment. Use fictional faction presentation, vanilla gear where practical and separately configurable defender presets.

Attackers may respawn on a configurable synchronized wave interval or individual cooldown. Show the remaining time to the next eligible spawn.

Defenders have one life per round. On confirmed elimination, permanently change their role to attacker for the remainder of that round, clear defender-specific equipment/benefits on their next spawn and enqueue them under the same attacker respawn rules.

Round lifecycle: lobby, countdown, active match, result, cleanup and next round. Initial proposed victory conditions: attackers win if all defenders are eliminated; defenders win if the configured round timer expires with at least one defender remaining. Resolve simultaneous outcomes deterministically.

Provide a minimal HUD showing current team, round time, respawn countdown, remaining defenders and round outcome. Ensure it accurately reflects server state after reconnects.

Define and test late-join, disconnect/reconnect, unconsciousness, voluntary respawn, server failure and inter-round handling. Reconnecting must not reset a player's life or change teams illicitly. Clean up dropped gear, corpses and other round-specific entities during reset.

Disable or configure unrelated survival and persistence features as needed for a clean round-based mode. Keep the basic DayZ combat and movement experience intact; do not require changes to the base game executable.

## 4. Automation architecture

Treat the map as source code rather than a collection of manually edited editor files. Establish a deterministic pipeline that Codex can execute and improve repeatedly.

Generate heightfields, terrain masks, texture inputs and fictional object placement data from version-controlled declarative inputs and seeded procedural generation. Store the generation seed, asset references and configuration in the repository.

Validate generated inputs before invoking DayZ tooling. Export a valid world, generate necessary supporting data and compile/package the terrain and gameplay mod into PBOs. Investigate supported command-line or import/export tooling; isolate unavoidable GUI steps in a documented, reproducible adapter.

Automate build, packaging, test deployments, server startup/shutdown, log collection and repeatable offline map inspection. Record tool versions and report exact failures; never claim that a map is playable solely because a build succeeded.

Keep gameplay independent of terrain implementation, with a map-specific configuration layer. Use structured configuration and an explicit round state machine. Prefer simple, maintainable implementations and avoid unnecessary dependencies.

Separate portable static validation and unit tests from Windows/DayZ-specific integration tests. Use CI checks suitable for each environment and document any required local or self-hosted Windows runner. Do not store credentials, Steam secrets or private signing keys in source control.

## 5. Milestones and acceptance criteria

### M0 — Terrain automation proof of concept (blocking gate)

Generate a minimal custom terrain, compile a PBO, launch it using the installed DayZ tooling, confirm the world loads successfully and capture evidence. Prove rebuildability from a clean checkout. Document which steps are truly unattended versus requiring GUI interaction. Do not invest heavily in custom art before proving this pipeline.

### M1 — Playable mode on a development terrain

Implement the round state machine, team assignment, weighted gear presets, both attacker respawn modes, one-life defenders, conversion to attacker, victory conditions and reset. Demonstrate a successful round without dependence on the final map.

### M2 — Original map and asset integration

Generate the fictional compound map with the surrounding arid environment, integrate required assets, validate placement and inspect in-engine screenshots. Confirm that a DayZ dedicated server can load the map and clients can connect.

### M3 — Multiplayer integration and polish

Finish HUD and configuration, verify join/rejoin and round transitions, test successive rounds and measure representative client/server performance. Address functional defects and visual issues. Document any remaining human balance-testing requirements.

### M4 — Handoff

Provide working build and deployment commands, configuration examples, test evidence, a playable private test build, a concise setup guide and a backlog of remaining improvements. Confirm all acceptance criteria or explicitly report blockers with reproducible evidence.

## 6. Testing and quality requirements

Test transitions of the round and player lifecycle, weighted loadout validation, both respawn modes, one-life defender enforcement, role conversion, timeout, simultaneous terminal events, reconnects and reset idempotency.

Run automated integration smoke tests against the packaged mod wherever possible. Verify no critical script errors or missing required assets, that consecutive rounds work, and that access-controlled game state cannot be overridden by unauthorized client requests.

Capture baseline server/client metrics and test results for the final map. Prefer measurable performance and correctness improvements rather than unverified claims.

Run all tests headlessly whenever possible. For graphical tests, use the secondary monitor in windowed mode. Never interrupt, steal focus from, or capture input on my primary monitor. If this cannot be guaranteed, defer the test and report it.

Use independent code review before merging significant changes. Resolve substantive correctness, reliability, performance and security findings; avoid endless review loops or nitpicking. Require passing available CI checks and document deferred tests.

## 7. Execution expectations

Codex should own implementation, troubleshooting, toolchain automation, documentation and testing. Make reasonable reversible engineering decisions, use the installed game tools where authorized, and proceed independently unless blocked by missing permissions, an unsafe operation or a product decision that materially changes scope.

The human owner's primary responsibilities should be product feedback, final visual review and real multiplayer playtesting. Do not make a human manually place every map object or routinely rebuild the terrain. The expected result is a working end-to-end development pipeline as well as a playable mod.

## 8. Technical references

- [Bohemia Interactive — DayZ terrain sample](https://community.bistudio.com/wiki/DayZ:Terrain_sample): starting point for terrain project structure and packing.

- [Bohemia Interactive — Modding Basics](https://community.bistudio.com/wiki/DayZ:Modding_Basics): scripted missions, diagnostic client/server setup and testing.

- [Bohemia Interactive — Spawning Gear Configuration](https://community.bistudio.com/wiki/DayZ:Spawning_Gear_Configuration): weighted gear preset support.

- [Bohemia Interactive — Gameplay Settings](https://community.bistudio.com/wiki/DayZ:Gameplay_Settings): mission configuration and object-spawner integration.

- [Bohemia Interactive — Object Spawner](https://community.bistudio.com/wiki/DayZ:Object_Spawner): data-driven placement, suitable for early prototypes; evaluate performance before relying on runtime spawning for large object counts.

- [DSG Design](https://github.com/Dog-Shit-Games/dsg-design) — shared asset tooling and workflows.

[Original Google Doc](https://docs.google.com/document/d/1vHLnHNEGs3nou75jIRR6lVuyxq6eLou8F5DByq29x9c)
