# Changelog

## 1.2.2 — Unreal Engine 5.9
- **PCG thread safety & actor selector:** Pinned `FPCGDungeonForgeSamplerElement` to the main thread (`CanExecuteOnlyOnMainThread()`) and added `TargetActorTag` to target a specific `ADungeonForgeActor` when multiple exist in a level.
- **Spawned actor attachment & cleanup:** Attached spawned lights, boss lights, gates, markers, boss previews, and baked actors to `RootScene` (with `Owner`), cleaned them up on `Destroyed()`, and detached/cleared ownership in `DetachBakedActors()`.
- **Full `ClearDungeon()` reset:** Cleared `CachedLayout`, `CachedBossConfigOrder`, and any legacy orphaned dynamic ISMCs.
- **Accurate Override Volumes:** Used per-cell `EncompassesPoint` sampling for `BlockMazeCarving` (fixing rotated volumes), tested wall edges and elevated volume footprints for `PreserveManualGeometry`, and ignored volumes completely above/below `[ActorZ, ActorZ + WallHeight]`.
- **Wall thickness, boss torches & theme lighting:** Projected wall mesh thickness through `RotationOffset.Yaw` in `GetEffectiveWallHalfThickness()`, added `PerimeterTorchIntervalTiles` (default `2`) to prevent oversized light counts in large boss rooms, greyed out Theme-overridden corridor light sliders via `EditCondition`, and refreshed lights live when `ThemeAsset` changes.
- **Studio tab polish:** Added **`Sync from Actor`**, **`Detach`**, `TileSize`, `WallHeight`, and `MaxStraightRun` controls, and updated **`Build 3D in Level`** to preserve newer Details-panel edits on existing actors.
- **Expanded JSON export:** Added `shortestPathCells`, `criticalChokepoints`, `sectorBounds`, and boss `entranceDoorCell`/`exitDoorCell`.
- **Testing & CI:** Added `DungeonForge.Actor.PCGJsonAndClearWorkflow` (8/8 tests passing), verified `Game` target and standalone `RunUAT BuildPlugin` builds, and added `.github/workflows/ci.yml` for manifest/README/icon/version checks.

## 1.2.1 — Unreal Engine 5.9
- **Fixed ceiling plane double-rotation:** Moved the default `180°` pitch rotation into the BasicShapes Plane fallback inside `ResolveSlot()` and removed the fragile `Contains("Plane")` check in `Build3DGeometry()`, preventing flipped ceilings when using `UDungeonThemeDataAsset` or custom meshes containing `"Plane"` in their name.
- **Fixed `+ Override Volume` empty brush:** Initialized spawned `ADungeonOverrideVolume` actors with a `UCubeBuilder` brush via `UActorFactory::CreateBrushForVolumeActor()` so volumes have usable bounds immediately.
- **Fixed actor/component tracking across save/reload:** Removed `Transient` from tracked actor/ISMC arrays and `CachedBossConfigOrder` so `Generate`, `Clear`, `Bake`, and light updates do not orphan duplicates after reopening a level.
- **Fixed Boss Mode sector stitching:** Updated `StitchDisconnectedComponentsBFS()` to accept a per-sector `SeedCell` anchor so sectors `1+` stitch disconnected pockets caused by `ADungeonOverrideVolume` blockers.
- **Fixed decorative wall slot indexing & implemented `SelectionWeight`:** Compacted `ActiveDecSlots` alongside `DecISMCs`/`DecMeshes` and added weighted random selection for decorative walls and dead-end props.
- **Improved Editor lighting & Studio tab UX:** Added `PostEditChangeChainProperty()` support for nested `BossRooms` lighting fields, prevented stale baked light fixtures when rebuilding lights with `bSpawnAsIndividualActors`, clamped Override Volume bounds to odd-rounded `EffectiveGrid`, added `Static` mobility to dynamic variant ISMCs, updated boss skeletal preview to use `SetSkeletalMeshAsset()` + pre-register root attachment, included light fixtures in ISMC telemetry, added `Modify()` / `FScopedTransaction` + canvas `Invalidate()` calls in `SDungeonForgeTab`, and stopped `ApplySettingsToActor()` from overwriting sibling `BossRooms[i]` meshes.
- **Added regression test:** `DungeonForge.Solver.BossModeOverrideVolumeBlockers` (7/7 solver tests passing).
- **Packaging polish:** Added plugin `Icon128.png`, populated `.uplugin` URLs, packaged `README.md`/`CHANGELOG.md` via `FilterPlugin.ini`, and cleaned up host `DefaultGame.ini` project name.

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
