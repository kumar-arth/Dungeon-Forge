# DungeonForge — Procedural Maze & Modular Dungeon Architecture Tool (UE 5.9)

![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.9-0E1128?logo=unrealengine&logoColor=white)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![Version](https://img.shields.io/badge/Version-1.2.2-00A8E8)
![Tests](https://img.shields.io/badge/UE%20Automation-8%20Tests%20Passing-2EA44F)

**DungeonForge** is a standalone, game-agnostic Unreal Engine 5.9 Editor & Runtime plugin (`Plugins/DungeonForge/`) built for **Level Designers and Technical Artists**. It provides a fast, deterministic procedural maze & modular dungeon generator with a live 2D Slate preview studio, BFS pacing heatmap & Tarjan chokepoint analytics, mandatory sequential boss-room chains, wall-mounted corridor & arena lighting with custom light meshes/Blueprints, individual actor editing & baking, non-destructive 3D `ADungeonOverrideVolume` carve-outs, automatic custom mesh fitting (`UDungeonThemeDataAsset`), and a native **UE5 PCG sampler node** (`UPCGDungeonForgeSamplerSettings`).

---

## Demo

![DungeonForge Live 2D Preview, BFS Heatmap, Chokepoints, and 2D-to-3D Build](https://raw.githubusercontent.com/kumar-arth/Dungeon-Forge/main/docs/DungeonForge_README_Preview.gif)

https://github.com/user-attachments/assets/2504ff69-443e-44ef-9494-c0cfa437e71f



**[Watch the full 54-second 1080p demo video (`docs/DungeonForge_Demo.mp4`)](https://github.com/kumar-arth/Dungeon-Forge/blob/main/docs/DungeonForge_Demo.mp4)** — covers live Slate 2D parameter tuning, modular boss rooms (1–4 arenas), BFS pacing heatmap & Tarjan chokepoints, sub-millisecond seed rolling, side-by-side 2D → 3D generation, procedural lighting, and Play-In-Editor verification.

> **Captured Benchmark (33×33 Grid · 4 Boss Arenas):** `2D Solve: 0.13 ms` · `3D Build: 113.45 ms` · `2,973 ISM Instances (3 batches)` · `BFS Path Verified: YES`

---

## Requirements

- **Unreal Engine:** 5.9.0 (Win64)
- **Toolchain (for building from source):** Visual Studio with C++ / Unreal Engine workload
- **Plugin Dependency:** built-in `PCG` plugin (enabled automatically via `DungeonForge.uplugin`)

---

## Installation

### Option 1 — Add to Your UE 5.9 Project (Recommended)
1. Get the repository:
   ```powershell
   git clone https://github.com/kumar-arth/Dungeon-Forge.git
   ```
   *(Or click **Code → Download ZIP** on GitHub and extract it.)*
2. Copy the `Plugins/DungeonForge` folder into your project's `Plugins` folder:
   ```text
   <YourProject>/Plugins/DungeonForge/
   ```
   *(Create the `Plugins` folder if it doesn't exist.)*
3. If your project is **C++**: right-click `<YourProject>.uproject` → **Generate Visual Studio project files**, then open `<YourProject>.uproject` and click **Yes** when prompted to rebuild missing modules (or build the `Development Editor` target in Visual Studio).
   *(If your project is **Blueprint-only**, either add a single empty C++ class in Unreal first, or use the pre-built plugin output from Option 2 below.)*
4. In Unreal Editor, confirm **DungeonForge** is enabled under **Edit → Plugins**.

### Option 2 — Install Pre-Built (Engine-Wide or Blueprint Projects)
Build the plugin standalone once using Unreal Automation Tool:
```powershell
& "<UE_5.9_PATH>\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin `
  -Plugin="<REPO_PATH>\Plugins\DungeonForge\DungeonForge.uplugin" `
  -Package="<OUTPUT_DIR>\DungeonForge" `
  -TargetPlatforms=Win64 -Rocket
```
Then copy `<OUTPUT_DIR>\DungeonForge` into either:
- **A single project:** `<YourProject>\Plugins\DungeonForge`
- **All UE 5.9 projects:** `<UE_5.9_PATH>\Engine\Plugins\Marketplace\DungeonForge`

### Option 3 — Open the Included Host Project
1. Clone or download `https://github.com/kumar-arth/Dungeon-Forge.git`.
2. Right-click `DungeonForge.uproject` → **Generate Visual Studio project files**.
3. Open `DungeonForge.uproject` and click **Yes** when Unreal prompts to rebuild modules.

---

## Quick Start

1. Enable **DungeonForge** in **Edit → Plugins** (and restart if prompted).
2. Drop an **`ADungeonForgeActor`** into your level.
3. Click **`Generate 3D`** in the Details header (or open **`Tools → DungeonForge Studio`** to preview and roll seeds in 2D first).
4. *(Optional)* Create a **`UDungeonThemeDataAsset`** in the Content Browser to swap modular `Floor`, `Ceiling`, `Wall`, `CornerPillar`, `Doorway`, decorative wall variants, dead-end props, markers, and lighting across levels.
5. *(Optional)* To hand-edit individual walls, pillars, doors, floors, ceilings, props, or light fixtures in the viewport:
   - Click **`Bake`** (converts existing ISMCs into individual `AStaticMeshActor`s under `DungeonForge_Level/*`), **or**
   - Enable **`DungeonForge → Editing → Spawn As Individual Actors`** (runtime `BeginPlay()` keeps fast ISMC batching while `Keep ISMCs At Runtime` is checked).
   - Click **`Detach`** once you want your manual edits permanently preserved across future regenerations.

---

## Key Features

### 1. Live 2D Studio Preview & Rapid Seed Iteration (`SDungeonPreviewCanvas`)
- Dockable Slate tab (`Tools → DungeonForge Studio`, `Window → DungeonForge Studio`, Level Toolbar) with hover coordinate & step-distance tooltips.
- One-click **`Roll 2D Seed (<1ms)`**, **`Build 3D in Level`**, **`+ Override Volume`**, **`Bake StaticMeshes`**, and **`Export JSON...`**.

### 2. Mandatory Boss-Room Chains & Single Outer-Wall Maze Entry
- **Standard Normal Maze by default (`bEnableBossRooms = false`).**
- **Single outer-wall entry:** opens strictly 1 outer-perimeter wall edge at `StartCell` (with optional `DoorwayMesh`), keeping the rest of the perimeter sealed.
- **Opt-In Boss Rooms (`bEnableBossRooms = true`):** partitions the fixed `GridSize` into sealed serpentine sectors separated by 1-tile barrier walls so every boss room has **strictly 1 entry and 1 exit** and players **must pass through every boss room** to reach the exit (`Start → S0 → Boss 0 → S1 → Boss 1 → … → Exit`).

### 3. Wall-Mounted Corridor & Boss Arena Lighting
- **Corridor Lights (`WallMounted` default, or `CeilingCenter`):**
  - Two-pass alternating wall placement flush against actual inner wall faces (auto-computed from `WallISMC` bounds) with minimum spacing and optional dark-zone fill.
  - Plug in either a **custom Blueprint torch actor** (`CorridorLightActorOverride` / `ThemeAsset->CorridorLightActorClass`) or a **custom StaticMesh sconce/lamp** (`CorridorLightMeshOverride` / `ThemeAsset->CorridorLightMesh`, rendered via `LightFixtureISMC` with light at `LightEmissionOffset`), or use lightweight default `APointLight`s.
  - Organized under **`DungeonForge_Lights`** with live updates (changing Color, Intensity, Radius, Source Radius, Shadows, or Draw Distance never rebuilds maze geometry).
  - Theme lighting values apply automatically when a `ThemeAsset` is assigned unless **`Override Theme Lighting`** is checked.
- **Boss Room Lights (`BossRooms[i] → Lighting`):**
  - Perimeter wall-mounted torches along all 4 solid boss walls (skipping doorways) + **Central Grand Vault Illuminator** + **4 Quadrant Arena Fill Lights**.
  - Per-boss custom `BossLightActorOverride`, `BossLightMeshOverride`, `ArenaLightActorClass`, and `ArenaLightMeshOverride` slots, with instant live slider updates. Organized under **`DungeonForge_BossLights`**.

### 4. Individual Actor Editing & Non-Destructive Overrides
- **`bSpawnAsIndividualActors`** spawns clickable `AStaticMeshActor`s sorted into `DungeonForge_Level/Floors`, `Ceilings`, `Walls`, `Pillars`, `Doors`, `Props`, and `LightFixtures`, copying all material slots, shadow flags, and collision profiles.
- **`DetachBakedActors()`** / **`Detach`** button releases tracking so future regenerations never overwrite manual level edits.
- **`ADungeonOverrideVolume` (`AVolume`):**
  - `PreserveManualGeometry`: skips procedural spawning inside the volume.
  - `BlockMazeCarving`: treats intersecting tiles as impassable blockers and routes around them.

### 5. Automatic Custom Mesh Fitting & Material Handling
- **`bAutoFitToTile`** automatically scales and centers modular `Floor`, `Ceiling`, `Wall`, and `Pillar` assets — including corner-pivoted meshes and wall assets authored along either `+X` or `+Y` (auto-rotated `+90°` Yaw with matched torch wall-thickness offsets).
- Switching away from engine fallback shapes clears stale override materials (`EmptyOverrideMaterials()`), preserving authored multi-slot materials on custom kits.
- All core and dynamic ISMCs are `Movable` and attached to `RootScene` so dragging `ADungeonForgeActor` keeps geometry and spawned lights locked together.

### 6. Graph Analytics & Native UE5 PCG Bridge
- **BFS Pacing Heatmap** & **Iterative Tarjan Chokepoint Analyzer** in both the 2D Studio Canvas and the 3D Viewport Visualizer (`FDungeonForgeVisualizer`).
- **Custom C++ UE5 PCG Node (`DungeonForge: Sample Maze Layout`):** outputs `UPCGBasePointData` tagged with `CellType`, `NormalizedStartDist`, `IsDeadEnd`, and `IsChokepoint`.

---

## Core Architecture

- **`DungeonForge` (Runtime):** `FDungeonLayoutSolver`, `UDungeonThemeDataAsset`, `ADungeonForgeActor`, `ADungeonOverrideVolume`, `UPCGDungeonForgeSamplerSettings`.
- **`DungeonForgeEditor` (Editor):** `SDungeonForgeTab` / `SDungeonPreviewCanvas`, `FDungeonForgeDetailsCustomization` (with `FScopedTransaction` Undo/Redo + `Bake` / `Detach`), `FDungeonForgeVisualizer`, `DungeonForgeAutomationTests`.

---

## Automated Verification (`DungeonForgeAutomationTests.cpp`)

Run all **8 headless automation tests** via CLI:
```powershell
& "<UE_5.9_PATH>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" `
  "<PROJECT_PATH>\DungeonForge.uproject" `
  -ExecCmds="Automation RunTests DungeonForge; Quit" `
  -TestExit="Automation Test Queue Empty" -NullRHI -NoSound -NoSplash -Unattended
```

1. `DungeonForge.Solver.NormalMazeConnectivity` — 25 seeds verified for 100% BFS Start-to-Exit reachability.
2. `DungeonForge.Solver.DeterministicSeed` — Bit-identical grid & telemetry across repeated solves.
3. `DungeonForge.Solver.OptInBossRooms` — Verifies mandatory serpentine boss chains (`1..30` rooms), strictly 2 openings per boss room, zero bypass paths (BFS cut-test), organic seed variation, and fixed `GridSize`.
4. `DungeonForge.Solver.LoopBraidingNo2x2Blobs` — Guarantees braided loops never create `2x2` open squares.
5. `DungeonForge.Solver.OverrideVolumeBlockers` — Verifies blocked volume cells remain uncarved with full connectivity.
6. `DungeonForge.Solver.HeatmapAndChokepoints` — Verifies BFS step distances and iterative Tarjan chokepoint detection.
7. `DungeonForge.Solver.BossModeOverrideVolumeBlockers` — Verifies Boss Mode sectors `1+` stitch disconnected pockets around Override Volume blockers while keeping strictly 2 openings per boss room.
8. `DungeonForge.Actor.PCGJsonAndClearWorkflow` — Verifies `ADungeonForgeActor` generation, attached child actors, `GetPCGCellSamples()` parity, expanded JSON fields, and `ClearDungeon()` reset.
