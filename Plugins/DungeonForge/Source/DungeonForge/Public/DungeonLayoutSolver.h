#pragma once

#include "CoreMinimal.h"
#include "DungeonForgeTypes.h"

/**
 * Pure, engine-independent procedural layout solver & graph analytics engine.
 * Supports:
 * - Standard DFS maze + BFS doorway/component stitching + 2x2-safe loop braiding.
 * - Optional serpentine multi-sector Boss Arena partitioning (1..N rooms).
 * - Routing around 3D ADungeonOverrideVolume blockers.
 * - BFS distance pacing heatmap & iterative Tarjan articulation chokepoint detection.
 */
class DUNGEONFORGE_API FDungeonLayoutSolver
{
public:
	static bool Solve(const FDungeonLayoutParams& Params, FDungeonLayoutData& OutLayout);

	/** Computes full-grid BFS distance heatmap from StartCell AND Start->Exit shortest path. */
	static bool ComputeBfsDistancesAndVerify(FDungeonLayoutData& InOutLayout);

	/** Computes dead-ends, walkable cells, and iterative Tarjan articulation chokepoints. */
	static void ComputeTopologyMetricsAndChokepoints(FDungeonLayoutData& InOutLayout);

	static FString SerializeToJson(const FDungeonLayoutData& Layout);
	static FString CellTypeToString(EDungeonForgeCellType Type);
	static EDungeonForgeCellType StringToCellType(const FString& Token);

private:
	static void CarveMazeRegionDFS(
		FDungeonLayoutData& Layout,
		FRandomStream& Rng,
		int32 MinX, int32 MaxX,
		int32 MinY, int32 MaxY,
		FIntPoint SeedCell,
		float TurnBias,
		int32 MaxStraightRun);

	static void ConnectPointToNearestWalkableBFS(
		FDungeonLayoutData& Layout,
		const FIntPoint& Origin,
		int32 MinX, int32 MaxX,
		int32 MinY, int32 MaxY,
		const TSet<FIntPoint>* ProtectedCells = nullptr);

	/** Ensures all carved components remain connected when ADungeonOverrideVolume splits corridors. */
	static void StitchDisconnectedComponentsBFS(
		FDungeonLayoutData& Layout,
		FRandomStream& Rng,
		int32 MinX, int32 MaxX,
		int32 MinY, int32 MaxY,
		const TSet<FIntPoint>* ProtectedCells = nullptr,
		const FIntPoint* SeedCell = nullptr);

	static void InjectLoopsSafe(
		FDungeonLayoutData& Layout,
		FRandomStream& Rng,
		int32 MinX, int32 MaxX,
		int32 MinY, int32 MaxY,
		float LoopProbability);
};
