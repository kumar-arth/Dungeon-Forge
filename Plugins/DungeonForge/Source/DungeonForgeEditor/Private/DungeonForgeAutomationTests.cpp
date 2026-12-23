#include "Misc/AutomationTest.h"
#include "DungeonLayoutSolver.h"

#if WITH_DEV_AUTOMATION_TESTS

// -----------------------------------------------------------------------------
// Test 1: Pure Normal Maze Mode (No Boss Rooms) - 100% BFS Connectivity
// -----------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDungeonForgeNormalMazeConnectivityTest,
	"DungeonForge.Solver.NormalMazeConnectivity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDungeonForgeNormalMazeConnectivityTest::RunTest(const FString& Parameters)
{
	for (int32 i = 0; i < 25; ++i)
	{
		FDungeonLayoutParams Params;
		Params.GridSize = 21 + (i % 4) * 4;
		Params.Seed = 1000 + i * 7919;
		Params.TurnBias = 0.80f;
		Params.LoopProbability = 0.12f;
		Params.bEnableBossRooms = false;

		FDungeonLayoutData Layout;
		TestTrue(TEXT("Solver succeeds on normal maze"), FDungeonLayoutSolver::Solve(Params, Layout));
		TestFalse(TEXT("Boss mode should remain disabled"), Layout.bBossModeUsed);
		TestEqual(TEXT("Zero boss rooms spawned"), Layout.Rooms.Num(), 0);
		TestTrue(TEXT("Start to Exit must be 100% reachable via BFS"), Layout.Stats.bStartToExitReachable);
		TestTrue(TEXT("Shortest path must be non-trivial"), Layout.ShortestPathCells.Num() >= Layout.GridSize);
	}
	return true;
}

// -----------------------------------------------------------------------------
// Test 2: Deterministic Seed Repeatability
// -----------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDungeonForgeDeterminismTest,
	"DungeonForge.Solver.DeterministicSeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDungeonForgeDeterminismTest::RunTest(const FString& Parameters)
{
	FDungeonLayoutParams Params;
	Params.GridSize = 27;
	Params.Seed = 424242;
	Params.bEnableBossRooms = false;

	FDungeonLayoutData LayoutA;
	FDungeonLayoutData LayoutB;
	FDungeonLayoutSolver::Solve(Params, LayoutA);
	FDungeonLayoutSolver::Solve(Params, LayoutB);

	TestEqual(TEXT("Grid size matches"), LayoutA.GridSize, LayoutB.GridSize);
	TestEqual(TEXT("Walkable count matches"), LayoutA.Stats.WalkableCells, LayoutB.Stats.WalkableCells);
	TestEqual(TEXT("Cell count matches"), LayoutA.Cells.Num(), LayoutB.Cells.Num());

	for (int32 idx = 0; idx < LayoutA.Cells.Num(); ++idx)
	{
		if (LayoutA.Cells[idx] != LayoutB.Cells[idx])
		{
			AddError(FString::Printf(TEXT("Cell mismatch at index %d for identical seed"), idx));
			return false;
		}
	}
	return true;
}

// -----------------------------------------------------------------------------
// Test 3: Opt-In Boss Dungeon Mode (1, 2, 3, and 4 Boss Rooms)
// -----------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDungeonForgeBossDungeonTest,
	"DungeonForge.Solver.OptInBossRooms",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDungeonForgeBossDungeonTest::RunTest(const FString& Parameters)
{
	// 1. Standard counts (1..4) inside a 25x25 grid must never auto-expand GridSize
	for (int32 NumBosses = 1; NumBosses <= 4; ++NumBosses)
	{
		FDungeonLayoutParams Params;
		Params.GridSize = 25;
		Params.Seed = 9001 + NumBosses * 37;
		Params.bEnableBossRooms = true;
		for (int32 b = 0; b < NumBosses; ++b)
		{
			Params.RequestedArenaSizes.Add(5);
			Params.RequestedArenaNames.Add(*FString::Printf(TEXT("Boss_%d"), b + 1));
		}

		FDungeonLayoutData Layout;
		TestTrue(TEXT("Solver succeeds in Boss Dungeon mode"), FDungeonLayoutSolver::Solve(Params, Layout));
		TestEqual(TEXT("GridSize stays fixed at 25"), Layout.GridSize, 25);
		TestTrue(TEXT("Boss mode flag set"), Layout.bBossModeUsed);
		TestEqual(TEXT("Exact requested boss room count built"), Layout.Rooms.Num(), NumBosses);
		TestTrue(TEXT("Start to Final Exit reachable across all boss sectors"), Layout.Stats.bStartToExitReachable);

		for (const FDungeonRoomBounds& R : Layout.Rooms)
		{
			TestTrue(TEXT("Room inside valid grid X"), R.OriginX >= 3 && (R.OriginX + R.Width) <= Layout.GridSize - 3);
			TestTrue(TEXT("Room inside valid grid Y"), R.OriginY >= 3 && (R.OriginY + R.Height) <= Layout.GridSize - 3);
			TestTrue(TEXT("Boss Arena reachable from Start"), Layout.GetDistanceFromStart(R.CenterCell.X, R.CenterCell.Y) > 0);
			TestTrue(TEXT("Boss Entrance Door reachable"), Layout.GetDistanceFromStart(R.EntranceDoorCell.X, R.EntranceDoorCell.Y) > 0);
			TestTrue(TEXT("Boss Exit Door reachable"), Layout.GetDistanceFromStart(R.ExitDoorCell.X, R.ExitDoorCell.Y) > 0);

			// Strictly 1 entry and 1 exit around the entire boss room perimeter
			int32 PerimeterOpenings = 0;
			for (int32 X = R.OriginX; X < R.OriginX + R.Width; ++X)
			{
				if (Layout.IsWalkable(X, R.OriginY - 1)) PerimeterOpenings++;
				if (Layout.IsWalkable(X, R.OriginY + R.Height)) PerimeterOpenings++;
			}
			for (int32 Y = R.OriginY; Y < R.OriginY + R.Height; ++Y)
			{
				if (Layout.IsWalkable(R.OriginX - 1, Y)) PerimeterOpenings++;
				if (Layout.IsWalkable(R.OriginX + R.Width, Y)) PerimeterOpenings++;
			}
			TestEqual(TEXT("Boss room has strictly 2 openings (1 entry + 1 exit)"), PerimeterOpenings, 2);

			// Removing this single boss room MUST disconnect Start from Exit (mandatory pass-through!)
			TSet<FIntPoint> Visited;
			TArray<FIntPoint> Queue;
			Visited.Add(Layout.StartCell);
			Queue.Add(Layout.StartCell);
			const FIntPoint Dirs[4] = { {0,1}, {0,-1}, {1,0}, {-1,0} };
			bool bReachedExitWithoutBoss = false;
			for (int32 qIdx = 0; qIdx < Queue.Num() && !bReachedExitWithoutBoss; ++qIdx)
			{
				const FIntPoint Curr = Queue[qIdx];
				if (Curr == Layout.ExitCell)
				{
					bReachedExitWithoutBoss = true;
					break;
				}
				for (int32 d = 0; d < 4; ++d)
				{
					const FIntPoint Next = Curr + Dirs[d];
					if (!Layout.IsValidCell(Next.X, Next.Y) || !Layout.IsWalkable(Next.X, Next.Y) || Visited.Contains(Next))
					{
						continue;
					}
					if (Next.X >= R.OriginX && Next.X < R.OriginX + R.Width &&
						Next.Y >= R.OriginY && Next.Y < R.OriginY + R.Height)
					{
						continue;
					}
					Visited.Add(Next);
					Queue.Add(Next);
				}
			}
			TestFalse(TEXT("Player cannot reach Exit without passing through this boss room"), bReachedExitWithoutBoss);
		}
	}

	// Verify Boss Rooms are NOT stuck in fixed grid positions across different seeds
	{
		FDungeonLayoutParams ParamsA;
		ParamsA.GridSize = 25;
		ParamsA.Seed = 11111;
		ParamsA.bEnableBossRooms = true;
		ParamsA.RequestedArenaSizes = { 5, 5 };

		FDungeonLayoutParams ParamsB = ParamsA;
		ParamsB.Seed = 99999;

		FDungeonLayoutData LayoutA, LayoutB;
		FDungeonLayoutSolver::Solve(ParamsA, LayoutA);
		FDungeonLayoutSolver::Solve(ParamsB, LayoutB);
		TestEqual(TEXT("Seed A placed 2 rooms"), LayoutA.Rooms.Num(), 2);
		TestEqual(TEXT("Seed B placed 2 rooms"), LayoutB.Rooms.Num(), 2);
		const bool bPositionsDiffer =
			LayoutA.Rooms[0].OriginX != LayoutB.Rooms[0].OriginX ||
			LayoutA.Rooms[0].OriginY != LayoutB.Rooms[0].OriginY ||
			LayoutA.Rooms[1].OriginX != LayoutB.Rooms[1].OriginX ||
			LayoutA.Rooms[1].OriginY != LayoutB.Rooms[1].OriginY;
		TestTrue(TEXT("Boss room positions vary organically with seed"), bPositionsDiffer);
	}

	// 2. Tiny 5x5 grid with 30 requested bosses stays 5x5 and caps to 0 boss rooms (pure maze)
	{
		FDungeonLayoutParams Params;
		Params.GridSize = 5;
		Params.Seed = 777;
		Params.bEnableBossRooms = true;
		for (int32 b = 0; b < 30; ++b) Params.RequestedArenaSizes.Add(5);

		FDungeonLayoutData Layout;
		TestTrue(TEXT("5x5 grid succeeds"), FDungeonLayoutSolver::Solve(Params, Layout));
		TestEqual(TEXT("5x5 grid never grows"), Layout.GridSize, 5);
		TestFalse(TEXT("5x5 grid falls back to pure maze"), Layout.bBossModeUsed);
		TestEqual(TEXT("5x5 grid fits 0 boss arenas"), Layout.Rooms.Num(), 0);
		TestTrue(TEXT("5x5 Start to Exit reachable"), Layout.Stats.bStartToExitReachable);
	}

	// 3. Medium 25x25 grid with 30 requested bosses stays 25x25 and caps cleanly at max fit
	{
		FDungeonLayoutParams Params;
		Params.GridSize = 25;
		Params.Seed = 888;
		Params.bEnableBossRooms = true;
		for (int32 b = 0; b < 30; ++b) Params.RequestedArenaSizes.Add(5);

		FDungeonLayoutData Layout;
		TestTrue(TEXT("25x25 capped boss solve succeeds"), FDungeonLayoutSolver::Solve(Params, Layout));
		TestEqual(TEXT("25x25 grid never grows for 30 bosses"), Layout.GridSize, 25);
		TestTrue(TEXT("25x25 places partial boss count (<30)"), Layout.Rooms.Num() > 0 && Layout.Rooms.Num() < 30);
		TestTrue(TEXT("25x25 Start to Exit reachable"), Layout.Stats.bStartToExitReachable);
	}

	// 4. Large 65x65 grid fits all 30 boss arenas without growing GridSize
	{
		FDungeonLayoutParams Params;
		Params.GridSize = 65;
		Params.Seed = 999;
		Params.bEnableBossRooms = true;
		for (int32 b = 0; b < 30; ++b) Params.RequestedArenaSizes.Add(5);

		FDungeonLayoutData Layout;
		TestTrue(TEXT("65x65 30-boss solve succeeds"), FDungeonLayoutSolver::Solve(Params, Layout));
		TestEqual(TEXT("65x65 grid stays 65"), Layout.GridSize, 65);
		TestEqual(TEXT("65x65 fits all 30 boss rooms"), Layout.Rooms.Num(), 30);
		TestTrue(TEXT("65x65 Start to Exit reachable"), Layout.Stats.bStartToExitReachable);
	}

	return true;
}

// -----------------------------------------------------------------------------
// Test 4: Loop Braiding Must Never Create 2x2 Open Corridor Blobs
// -----------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDungeonForgeNo2x2BlobTest,
	"DungeonForge.Solver.LoopBraidingNo2x2Blobs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDungeonForgeNo2x2BlobTest::RunTest(const FString& Parameters)
{
	FDungeonLayoutParams Params;
	Params.GridSize = 29;
	Params.Seed = 777123;
	Params.LoopProbability = 0.45f;
	Params.bEnableBossRooms = false;

	FDungeonLayoutData Layout;
	TestTrue(TEXT("Solver succeeds"), FDungeonLayoutSolver::Solve(Params, Layout));
	TestTrue(TEXT("Aggressive loop braiding injected loops"), Layout.Stats.LoopEdgeCount > 0);

	for (int32 X = 0; X < Layout.GridSize - 1; ++X)
	{
		for (int32 Y = 0; Y < Layout.GridSize - 1; ++Y)
		{
			const bool bAllOpen =
				Layout.IsWalkable(X, Y) &&
				Layout.IsWalkable(X + 1, Y) &&
				Layout.IsWalkable(X, Y + 1) &&
				Layout.IsWalkable(X + 1, Y + 1);
			if (bAllOpen)
			{
				AddError(FString::Printf(TEXT("2x2 open corridor blob detected at (%d, %d)"), X, Y));
				return false;
			}
		}
	}
	return true;
}

// -----------------------------------------------------------------------------
// Test 5: 3D Override Volume Blockers Route Maze Safely Around Obstacles
// -----------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDungeonForgeOverrideVolumeBlockTest,
	"DungeonForge.Solver.OverrideVolumeBlockers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDungeonForgeOverrideVolumeBlockTest::RunTest(const FString& Parameters)
{
	FDungeonLayoutParams Params;
	Params.GridSize = 25;
	Params.bEnableBossRooms = false;
	Params.LoopProbability = 0.15f;

	TArray<FIntPoint> VolumeBox;
	for (int32 X = 10; X <= 14; ++X)
	{
		for (int32 Y = 10; Y <= 14; ++Y)
		{
			Params.VolumeBlockedCells.Add(FIntPoint(X, Y));
			VolumeBox.Add(FIntPoint(X, Y));
		}
	}

	for (int32 s = 0; s < 10; ++s)
	{
		Params.Seed = 60000 + s * 911;
		FDungeonLayoutData Layout;
		TestTrue(TEXT("Solver succeeds around 3D override blockers"), FDungeonLayoutSolver::Solve(Params, Layout));
		TestTrue(TEXT("Start to Exit remains reachable around blocked volume"), Layout.Stats.bStartToExitReachable);

		for (const FIntPoint& B : VolumeBox)
		{
			TestEqual(TEXT("Blocked volume cell preserved"),
				Layout.GetCell(B.X, B.Y), EDungeonForgeCellType::BlockedVolume);
			TestFalse(TEXT("Blocked volume cell is non-walkable"), Layout.IsWalkable(B.X, B.Y));
		}
	}
	return true;
}

// -----------------------------------------------------------------------------
// Test 6: BFS Pacing Heatmap & Tarjan Articulation Chokepoint Verification
// -----------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDungeonForgeHeatmapAndChokepointTest,
	"DungeonForge.Solver.HeatmapAndChokepoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDungeonForgeHeatmapAndChokepointTest::RunTest(const FString& Parameters)
{
	FDungeonLayoutParams Params;
	Params.GridSize = 21;
	Params.Seed = 314159;
	Params.LoopProbability = 0.0f;
	Params.bEnableBossRooms = false;

	FDungeonLayoutData Layout;
	TestTrue(TEXT("Solver succeeds"), FDungeonLayoutSolver::Solve(Params, Layout));
	TestEqual(TEXT("Start distance == 0"), Layout.GetDistanceFromStart(Layout.StartCell.X, Layout.StartCell.Y), 0);
	TestTrue(TEXT("Exit distance > 0"), Layout.GetDistanceFromStart(Layout.ExitCell.X, Layout.ExitCell.Y) > 0);
	TestTrue(TEXT("Max BFS depth recorded"), Layout.MaxDistanceFromStart >= Layout.Stats.ShortestPathLength - 1);
	TestTrue(TEXT("Tarjan detects critical chokepoints on zero-loop tree"), Layout.Stats.CriticalSpineChokepointCount > 5);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
