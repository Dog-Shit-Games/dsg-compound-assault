# Contribute Sirocco edits with VPP Object Builder

**Current status — export and review.** Contributors can send a saved building
set today. The Sirocco build does **not** read VPP files yet. Keep the original
set until the team has compared the rebuilt map with the live edit.

## Save and share a building set

1. Record the Sirocco commit or build you are editing. In VPPAdminTools
   Object Builder, group related additions into a named set, such as
   `EastGateCover`. Prefer vanilla DayZ objects. Keep the same set name when
   revising that area.
2. Save the set. Take a screenshot showing the placement relative to a
   landmark. Include a side view for raised, tilted or stacked objects.
3. Ask the server operator for the saved JSON under the server's configured
   profiles directory. For the example above, the path is

   ```text
   <profiles>/VPPAdminTools/ConfigurablePlugins/BuildingSetManager/EastGateCover.json
   ```

4. Check that the set name and the entries in `Objects` match the edit.
   Share the unchanged JSON and the notes below on the map issue or PR.
   Send only the relevant sets. The rest of the server profile can contain
   credentials and player data.

If you only see a legacy `.vpp` file, keep a backup and tell the maintainer
which VPP version the server uses. Renaming the file cannot convert it.
The [VPP building set reader][store] describes the binary conversion and
version 2 JSON format. The [server plugin][manager] defines the save folder.

### Handoff template

```text
Sirocco commit or build / VPP version:
Set name and area:
New set or replacement for:
Added objects and intended gameplay effect:
Moved or removed originals (class, original coordinates, new location if moved):
Required mods or non-vanilla assets:
Screenshots and any unusual height, rotation or scale:
```

For example, if you moved a wall to widen the east gate, identify the original
wall as well as the new position. A set containing the new wall alone could
leave both walls in the next build. An object missing from a set does not
establish that the contributor intended to delete it from the base map.

## How the default map works today

[The generator](tools/terrain.py) turns [Sirocco's source](terrain/sirocco.json)
into placements. [The build](build.py) packages them in the mission's
`arena.json`. [The server](mod/scripts/5_Mission/Config.c) places those
objects at startup. This is where hand-placed objects can become part of
every default mission without requiring VPP on players' machines or servers.
The objects are separate from the compiled terrain. Changes to ground height,
roads and surface textures still go through the [terrain pipeline](DEVELOPMENT.md).

The current loader stores class, X, Z and yaw. It seats objects on the ground.
A tabletop prop would lose its height if converted directly. VPP version 2
records `TypeName`, `Position`, `Orientation`, `Active` and `Scale` per object,
plus a set-level `Active` flag. Preserve the original values for review.

## Proposed import workflow for maintainers

These are design decisions to validate against the first contributor export.
There is no import command yet.

1. Keep reviewed sets in version control under a proposed `terrain/overlays/`
   directory. Replace the previous revision of a set in place. Record its
   source build and asset requirements. Check permissions for third-party
   assets and flag dependencies before including them in the default build.
2. Read sets in a stable order. Check the format version, active flags,
   object classes, finite coordinates, map bounds and duplicates. Report
   unsupported transforms with the set and object name. Never silently
   flatten an object or discard its scale.
3. Preserve absolute world coordinates and full orientation for imported
   objects. Keep ground placement for generated objects. Handle moves and
   removals through explicit changes to the base layout or reviewed overrides.
   Resolve ambiguous matches before packaging.
4. Merge accepted edits into the generated `arena.json` during the build.
   Avoid hand-editing generated files. When deploying the updated mission,
   disable the corresponding live VPP set to prevent double spawning.

### Verify each revision

- Follow the [clean build and test instructions](DEVELOPMENT.md#build-from-a-clean-checkout).
  Compare placement counts and transforms against the handoff. Rebuilding
  the same inputs should give the same result.
- Load the packaged mission without VPP. Compare screenshots, check collision
  and doors, walk the gates and inspect both teams' spawns. Confirm moved or
  deleted originals are gone and each addition appears once after a restart.
- Run the [Expansion AI checks](LOCAL.md#play-against-expansion-ai) against
  the rebuilt ZIP. The [AI launcher](tools/assault.py) includes `arena.json`
  in its navigation cache key. Confirm attackers can still enter through
  every gate and reach the compound.

Update this guide in the same PR as any change to the export format, import
command, supported transforms or verification steps. When the first set lands,
link the reviewed example here and replace the proposed steps with tested
commands. Record results and unresolved placement issues on the map issue.

[store]: https://github.com/VanillaPlusPlus/VPP-Admin-Tools/blob/3b09458a8f9c36cd067875b2330950b43dd3a4f5/4_World/VPPAdminTools/Plugins/PluginBase/BuildingSetManager/Classes/VPPBuildingSetStore.c
[manager]: https://github.com/VanillaPlusPlus/VPP-Admin-Tools/blob/3b09458a8f9c36cd067875b2330950b43dd3a4f5/4_World/VPPAdminTools/Plugins/PluginBase/BuildingSetManager/BuildingSetManager.c
