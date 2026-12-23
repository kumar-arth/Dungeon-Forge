# Changelog

## 1.2.0 — Unreal Engine 5.9
- **Mandatory Boss-Room Chains:** Replaced free-placed boss rooms with sealed serpentine sector partitioning so players must pass through every boss room (`Start → S0 → Boss 0 → … → Exit`), with zero bypass paths.
- **Strictly 1 Entry + 1 Exit per Boss Room:** Protected boss room 1-tile wall rings during DFS carving, BFS stitching, and doorway connection passes. Added strict perimeter opening and BFS cut-test assertions to `DungeonForge.Solver.OptInBossRooms`.
- **Single Outer-Wall Maze Entry:** Opened strictly one outer-perimeter wall edge at `StartCell` (with optional `DoorwayMesh`).
- **Wall-Mounted Corridor Lighting & Custom Light Meshes:** Added `EDungeonLightMountMode` (`WallMounted` two-pass alternating placement with dark-zone fill, or `CeilingCenter`), custom StaticMesh fixture support (`LightFixtureISMC` + `LightEmissionOffset`), Theme lighting precedence (`bOverrideThemeLighting`), instant live updates (`ApplyLightingSettings()`), and `DungeonForge_Lights` Outliner organization.
- **Boss Room Lighting & Custom Assets:** Added perimeter wall-mounted torches, central vault illuminator, and 4 quadrant fill lights per boss room, with per-room custom Blueprint and StaticMesh overrides and instant live slider updates (`DungeonForge_BossLights`).
- **Individual Actor Editing & Detach Workflow:** Added `bSpawnAsIndividualActors` (with `bKeepISMCsAtRuntime`), upgraded `BakeToStaticMeshActors()` to sort into `DungeonForge_Level/*` subfolders with all materials, shadows, and collision copied, and added `DetachBakedActors()` + a **`Detach`** toolbar button.
- **Removed `CriticalPathSpline`:** Removed the default `USplineComponent` generation along the shortest path from `ADungeonForgeActor`.
- **Publish Prep:** Updated `.uplugin` metadata for UE 5.9.0 (`Win64`), stripped internal project references from comments/tooltips, and updated `README.md`.

## 1.1.0
- Initial standalone DungeonForge plugin release (DFS solver, 2D Slate preview studio, BFS heatmap, Tarjan chokepoints, `ADungeonOverrideVolume`, `UDungeonThemeDataAsset`, PCG sampler node, and 6 automation tests).
