#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "DungeonForgeTypes.generated.h"

/**
 * Cell classification inside the generated 2D dungeon grid.
 */
UENUM(BlueprintType)
enum class EDungeonForgeCellType : uint8
{
	Solid          UMETA(DisplayName = "Solid Wall"),
	Corridor       UMETA(DisplayName = "Maze Corridor"),
	Start          UMETA(DisplayName = "Maze Entrance / Start"),
	Exit           UMETA(DisplayName = "Maze Exit"),
	BossRoom       UMETA(DisplayName = "Boss Arena Interior"),
	BossDoorEnter  UMETA(DisplayName = "Boss Arena Entrance"),
	BossDoorExit   UMETA(DisplayName = "Boss Arena Exit"),
	LoopBridge     UMETA(DisplayName = "Braided Loop Passage"),
	BlockedVolume  UMETA(DisplayName = "3D Override Volume Blocker")
};

/**
 * Classification for graph debug edges produced during maze carving & braiding.
 */
UENUM(BlueprintType)
enum class EDungeonEdgeKind : uint8
{
	DFSTree,
	BFSStitch,
	LoopBridge
};

/**
 * 2D Studio Canvas visualization mode.
 */
UENUM(BlueprintType)
enum class EDungeonPreviewViewMode : uint8
{
	Layout         UMETA(DisplayName = "Structural Layout"),
	PacingHeatmap  UMETA(DisplayName = "BFS Pacing Heatmap"),
	Chokepoints    UMETA(DisplayName = "Chokepoints & Loops")
};

/**
 * Controls how corridor lights / torches are mounted inside the generated maze.
 */
UENUM(BlueprintType)
enum class EDungeonLightMountMode : uint8
{
	/** Mounts torches/sconces flush on adjacent solid walls facing into the corridor (two-pass smart placement). */
	WallMounted    UMETA(DisplayName = "Wall Mounted (Torches / Sconces)"),
	/** Places overhead lights at corridor cell centers on a regular grid interval. */
	CeilingCenter  UMETA(DisplayName = "Ceiling Center (Grid Interval)")
};

/**
 * Controls how a 3D ADungeonOverrideVolume affects DungeonForge generation.
 */
UENUM(BlueprintType)
enum class EDungeonOverrideVolumeMode : uint8
{
	/** Preserves manual 3D meshes inside the box (skips procedural Floor/Wall/Ceiling spawning here). */
	PreserveManualGeometry UMETA(DisplayName = "Preserve Manual Geometry (Skip Spawning)"),
	/** Forces solver to treat intersecting tiles as solid blockers and route around them. */
	BlockMazeCarving       UMETA(DisplayName = "Block Maze Carving (Route Around)")
};

/**
 * Represents a modular StaticMesh slot with auto-fitting and offset overrides
 * so designers can drop in arbitrary third-party mesh packs without manual math.
 */
USTRUCT(BlueprintType)
struct DUNGEONFORGE_API FDungeonMeshSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mesh")
	TSoftObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mesh")
	TSoftObjectPtr<UMaterialInterface> MaterialOverride;

	/** When true, automatically computes XY (and Z for walls) scale from the mesh bounding box to match TileSize & WallHeight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transform")
	bool bAutoFitToTile = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transform")
	FVector CustomScale = FVector(1.0f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transform")
	FVector LocationOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transform")
	FRotator RotationOffset = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn", meta = (ClampMin = "0.01", ClampMax = "100.0"))
	float SelectionWeight = 1.0f;

	bool IsValid() const { return !Mesh.IsNull(); }
};

/**
 * Optional Boss Encounter Room configuration.
 * Only used when bEnableBossRooms is enabled AND BossRooms has entries.
 */
USTRUCT(BlueprintType)
struct DUNGEONFORGE_API FDungeonBossRoomConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom")
	FName RoomName = TEXT("BossArena");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom", meta = (ClampMin = "3", ClampMax = "11"))
	int32 ArenaSizeInTiles = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Entity")
	TSubclassOf<AActor> BossActorClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Entity")
	TSoftObjectPtr<UStaticMesh> BossStaticMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Entity")
	TSoftObjectPtr<USkeletalMesh> BossSkeletalMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Entity")
	FVector BossSpawnOffset = FVector(0.0f, 0.0f, 100.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Entity")
	FVector BossScale = FVector(1.0f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Entity")
	FRotator BossFacingOffset = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Gates")
	TSubclassOf<AActor> EntranceGateClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Gates")
	TSubclassOf<AActor> ExitGateClass;

	/** Spawn Central Grand Vault light (and optional 4 Quadrant fill lights). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting")
	bool bSpawnArenaLight = true;

	/** Spawn 4 diagonal quadrant fill lights around the arena center. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (EditCondition = "bSpawnArenaLight"))
	bool bSpawnQuadrantLights = true;

	/** Mount torches/sconces along all 4 solid perimeter walls of this boss room. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting")
	bool bSpawnPerimeterWallTorches = true;

	/** Tile spacing between perimeter wall torches (1 = every wall tile, 2 = every other wall tile). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (ClampMin = "1", ClampMax = "6", EditCondition = "bSpawnPerimeterWallTorches"))
	int32 PerimeterTorchIntervalTiles = 2;

	/** Optional custom Blueprint torch/sconce/brazier actor for this boss room's wall torches (falls back to corridor/Theme actor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (EditCondition = "bSpawnPerimeterWallTorches"))
	TSubclassOf<AActor> BossLightActorOverride;

	/** Optional custom StaticMesh sconce/brazier for this boss room's wall torches (falls back to corridor/Theme mesh). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (EditCondition = "bSpawnPerimeterWallTorches"))
	FDungeonMeshSlot BossLightMeshOverride;

	/** Local offset (cm) from a mounted boss wall fixture to its default point light (+X faces into arena). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (EditCondition = "bSpawnPerimeterWallTorches"))
	FVector BossLightEmissionOffset = FVector(18.0f, 0.0f, 18.0f);

	/** Optional custom Blueprint light source (e.g. chandelier/orb) for Central & Quadrant arena lights. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (EditCondition = "bSpawnArenaLight"))
	TSubclassOf<AActor> ArenaLightActorClass;

	/** Optional custom StaticMesh chandelier/crystal placed at the Central arena light when ArenaLightActorClass is unset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (EditCondition = "bSpawnArenaLight"))
	FDungeonMeshSlot ArenaLightMeshOverride;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (EditCondition = "bSpawnArenaLight"))
	FLinearColor ArenaLightColor = FLinearColor(1.0f, 0.72f, 0.42f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (ClampMin = "0.0", ClampMax = "50000.0", EditCondition = "bSpawnArenaLight"))
	float ArenaLightIntensity = 8000.0f;

	/** Arena light attenuation radius multiplier (scaled by RoomWidth * TileSize). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (ClampMin = "0.4", ClampMax = "4.0", EditCondition = "bSpawnArenaLight"))
	float ArenaLightRadiusMultiplier = 1.1f;

	/** Source radius (cm) for arena lights to soften highlights. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (ClampMin = "0.0", ClampMax = "250.0", EditCondition = "bSpawnArenaLight"))
	float ArenaLightSourceRadius = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (EditCondition = "bSpawnArenaLight"))
	bool bArenaLightsCastShadows = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (EditCondition = "bSpawnPerimeterWallTorches"))
	FLinearColor BossTorchColor = FLinearColor(1.0f, 0.72f, 0.38f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (ClampMin = "0.0", ClampMax = "25000.0", EditCondition = "bSpawnPerimeterWallTorches"))
	float BossTorchIntensity = 5000.0f;

	/** Attenuation radius multiplier (scaled by TileSize) for boss perimeter wall torches. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (ClampMin = "0.5", ClampMax = "10.0", EditCondition = "bSpawnPerimeterWallTorches"))
	float BossTorchRadiusMultiplier = 2.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (ClampMin = "0.0", ClampMax = "100.0", EditCondition = "bSpawnPerimeterWallTorches"))
	float BossTorchSourceRadius = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRoom|Lighting", meta = (EditCondition = "bSpawnPerimeterWallTorches"))
	bool bBossTorchesCastShadows = false;

	FDungeonBossRoomConfig()
	{
		BossLightMeshOverride.bAutoFitToTile = false;
		ArenaLightMeshOverride.bAutoFitToTile = false;
	}

	bool HasAnyBossRepresentation() const
	{
		return BossActorClass != nullptr || !BossStaticMesh.IsNull() || !BossSkeletalMesh.IsNull();
	}
};

/**
 * Spatial metadata for a carved Boss Room in grid coordinates.
 */
USTRUCT(BlueprintType)
struct DUNGEONFORGE_API FDungeonRoomBounds
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 RoomIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	FName RoomName = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 OriginX = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 OriginY = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 Width = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 Height = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	FIntPoint CenterCell = FIntPoint::ZeroValue;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	FIntPoint EntranceDoorCell = FIntPoint::ZeroValue;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	FIntPoint ExitDoorCell = FIntPoint::ZeroValue;
};

/**
 * Pure input parameters for deterministic layout generation (used by Actor, Editor Preview, and Unit Tests).
 */
USTRUCT(BlueprintType)
struct DUNGEONFORGE_API FDungeonLayoutParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "5", ClampMax = "99"))
	int32 GridSize = 25;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "100.0", ClampMax = "2000.0"))
	float TileSize = 400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "100.0", ClampMax = "2000.0"))
	float WallHeight = 400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout")
	int32 Seed = 133742;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TurnBias = 0.80f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "0", ClampMax = "8"))
	int32 MaxStraightRun = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float LoopProbability = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BossRooms")
	bool bEnableBossRooms = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BossRooms")
	TArray<int32> RequestedArenaSizes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BossRooms")
	TArray<FName> RequestedArenaNames;

	/** Grid cells blocked by 3D ADungeonOverrideVolume actors in BlockMazeCarving mode. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Overrides")
	TSet<FIntPoint> VolumeBlockedCells;
};

/**
 * Graph edge captured for 2D Slate preview & 3D viewport visualizer.
 */
USTRUCT()
struct DUNGEONFORGE_API FDungeonGraphEdge
{
	GENERATED_BODY()

	FIntPoint From = FIntPoint::ZeroValue;
	FIntPoint To = FIntPoint::ZeroValue;
	EDungeonEdgeKind Kind = EDungeonEdgeKind::DFSTree;
};

/**
 * Live telemetry reported in the Tool UI and Details panel.
 */
USTRUCT(BlueprintType)
struct DUNGEONFORGE_API FDungeonTelemetryStats
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	double CarveTimeMs = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	double StitchAndVerifyTimeMs = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	double MeshBuildTimeMs = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	double TotalTimeMs = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 TotalGridCells = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 WalkableCells = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 DeadEndCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 LoopEdgeCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 BossRoomCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 BlockedVolumeCellsCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 MaxBfsDepth = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 ArticulationChokepointCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 CriticalSpineChokepointCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 TotalISMInstances = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 DrawCallComponents = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	bool bStartToExitReachable = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 ShortestPathLength = 0;
};

/**
 * Sampled grid cell metadata exposed to Blueprints and the native UE5 PCG Bridge.
 */
USTRUCT(BlueprintType)
struct DUNGEONFORGE_API FDungeonPCGCellSample
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "PCG")
	FTransform WorldTransform = FTransform::Identity;

	UPROPERTY(BlueprintReadOnly, Category = "PCG")
	FIntPoint GridCoord = FIntPoint::ZeroValue;

	UPROPERTY(BlueprintReadOnly, Category = "PCG")
	EDungeonForgeCellType CellType = EDungeonForgeCellType::Corridor;

	UPROPERTY(BlueprintReadOnly, Category = "PCG")
	float NormalizedDistanceFromStart = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "PCG")
	bool bIsDeadEnd = false;

	UPROPERTY(BlueprintReadOnly, Category = "PCG")
	bool bIsChokepoint = false;
};

/**
 * Complete output of the pure procedural solver + Graph Analytics.
 */
USTRUCT(BlueprintType)
struct DUNGEONFORGE_API FDungeonLayoutData
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Layout")
	int32 GridSize = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Layout")
	float TileSize = 400.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Layout")
	int32 Seed = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Layout")
	bool bBossModeUsed = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Layout")
	TArray<EDungeonForgeCellType> Cells;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Analytics")
	TArray<int32> DistanceFromStart;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Analytics")
	int32 MaxDistanceFromStart = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Analytics")
	TSet<FIntPoint> ArticulationCells;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Analytics")
	TSet<FIntPoint> CriticalChokepoints;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Layout")
	TArray<FDungeonRoomBounds> Rooms;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Layout")
	TArray<FIntRect> SectorBounds;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Layout")
	FIntPoint StartCell = FIntPoint::ZeroValue;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Layout")
	FIntPoint ExitCell = FIntPoint::ZeroValue;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Layout")
	TArray<FIntPoint> ShortestPathCells;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Layout")
	FDungeonTelemetryStats Stats;

	TArray<FDungeonGraphEdge> GraphEdges;

	FORCEINLINE bool IsValidCell(int32 X, int32 Y) const
	{
		return X >= 0 && X < GridSize && Y >= 0 && Y < GridSize;
	}

	FORCEINLINE EDungeonForgeCellType GetCell(int32 X, int32 Y) const
	{
		if (!IsValidCell(X, Y) || Cells.Num() != GridSize * GridSize)
		{
			return EDungeonForgeCellType::Solid;
		}
		return Cells[Y * GridSize + X];
	}

	FORCEINLINE void SetCell(int32 X, int32 Y, EDungeonForgeCellType Type)
	{
		if (IsValidCell(X, Y) && Cells.Num() == GridSize * GridSize)
		{
			Cells[Y * GridSize + X] = Type;
		}
	}

	FORCEINLINE bool IsWalkable(int32 X, int32 Y) const
	{
		const EDungeonForgeCellType C = GetCell(X, Y);
		return C != EDungeonForgeCellType::Solid && C != EDungeonForgeCellType::BlockedVolume;
	}

	FORCEINLINE int32 GetDistanceFromStart(int32 X, int32 Y) const
	{
		if (!IsValidCell(X, Y) || DistanceFromStart.Num() != GridSize * GridSize)
		{
			return -1;
		}
		return DistanceFromStart[Y * GridSize + X];
	}
};
