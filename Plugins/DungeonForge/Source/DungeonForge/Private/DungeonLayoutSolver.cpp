#include "DungeonLayoutSolver.h"
#include "Containers/Queue.h"
#include "HAL/PlatformTime.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Dom/JsonObject.h"

namespace
{
	FORCEINLINE int32 MakeOddAtLeast(int32 Value, int32 MinOdd)
	{
		const int32 Clamped = FMath::Max(Value, MinOdd);
		return (Clamped % 2 == 0) ? (Clamped + 1) : Clamped;
	}
}

bool FDungeonLayoutSolver::Solve(const FDungeonLayoutParams& Params, FDungeonLayoutData& OutLayout)
{
	const double StartSec = FPlatformTime::Seconds();

	OutLayout = FDungeonLayoutData();
	OutLayout.Seed = Params.Seed;
	OutLayout.TileSize = FMath::Max(100.0f, Params.TileSize);

	FRandomStream Rng(Params.Seed);

	const int32 N = MakeOddAtLeast(Params.GridSize, 5);
	OutLayout.GridSize = N;
	OutLayout.Cells.Init(EDungeonForgeCellType::Solid, N * N);

	auto StampBlockedVolumes = [&](const FIntPoint* ProtectStart, const FIntPoint* ProtectExit)
	{
		for (const FIntPoint& Blocked : Params.VolumeBlockedCells)
		{
			if (Blocked.X >= 1 && Blocked.X <= N - 2 && Blocked.Y >= 1 && Blocked.Y <= N - 2 &&
				(!ProtectStart || Blocked != *ProtectStart) &&
				(!ProtectExit || Blocked != *ProtectExit))
			{
				OutLayout.SetCell(Blocked.X, Blocked.Y, EDungeonForgeCellType::BlockedVolume);
				OutLayout.Stats.BlockedVolumeCellsCount++;
			}
		}
	};

	auto SolvePureMaze = [&]()
	{
		OutLayout.bBossModeUsed = false;
		OutLayout.StartCell = FIntPoint(1, 1);
		OutLayout.ExitCell = FIntPoint(N - 2, N - 2);

		StampBlockedVolumes(&OutLayout.StartCell, &OutLayout.ExitCell);
		OutLayout.SectorBounds.Add(FIntRect(1, 1, N - 2, N - 2));

		CarveMazeRegionDFS(
			OutLayout, Rng,
			1, N - 2, 1, N - 2,
			OutLayout.StartCell,
			Params.TurnBias,
			Params.MaxStraightRun);

		// If a 3D Override Volume split the grid into unreachable pockets, carve & stitch remaining pockets
		for (int32 X = 1; X <= N - 2; X += 2)
		{
			for (int32 Y = 1; Y <= N - 2; Y += 2)
			{
				if (OutLayout.GetCell(X, Y) == EDungeonForgeCellType::Solid)
				{
					CarveMazeRegionDFS(
						OutLayout, Rng,
						1, N - 2, 1, N - 2,
						FIntPoint(X, Y),
						Params.TurnBias,
						Params.MaxStraightRun);
				}
			}
		}

		if (!OutLayout.IsWalkable(OutLayout.ExitCell.X, OutLayout.ExitCell.Y))
		{
			OutLayout.SetCell(OutLayout.ExitCell.X, OutLayout.ExitCell.Y, EDungeonForgeCellType::Exit);
		}

		StitchDisconnectedComponentsBFS(OutLayout, Rng, 1, N - 2, 1, N - 2);
		InjectLoopsSafe(OutLayout, Rng, 1, N - 2, 1, N - 2, Params.LoopProbability);

		OutLayout.SetCell(OutLayout.StartCell.X, OutLayout.StartCell.Y, EDungeonForgeCellType::Start);
		OutLayout.SetCell(OutLayout.ExitCell.X, OutLayout.ExitCell.Y, EDungeonForgeCellType::Exit);

		const double CarveEndSec = FPlatformTime::Seconds();
		OutLayout.Stats.CarveTimeMs = (CarveEndSec - StartSec) * 1000.0;
	};

	const bool bUseBossMode = Params.bEnableBossRooms && Params.RequestedArenaSizes.Num() > 0;
	if (!bUseBossMode)
	{
		// -----------------------------------------------------------------
		// MODE A (DEFAULT): Clean Pure DFS Maze (No Boss Rooms)
		// -----------------------------------------------------------------
		SolvePureMaze();
	}
	else
	{
		// -----------------------------------------------------------------
		// MODE B (OPT-IN): Mandatory Serpentine Boss-Room Chain
		// Partitions [1..N-2] x [1..N-2] into sealed odd-sized sectors
		// separated by 1-tile even barrier walls. Each Boss Room sits
		// flush against its sector's exit barrier wall so its ExitDoor is
		// the ONLY bridge into the next sector:
		//   Start -> S0 -> Boss0 -> S1 -> Boss1 -> ... -> SK -> Exit
		// Removing ANY single boss room disconnects Start from Exit.
		// -----------------------------------------------------------------
		const int32 RequestedBosses = Params.RequestedArenaSizes.Num();
		TArray<int32> ArenaSizes;
		ArenaSizes.Reserve(RequestedBosses);
		int32 MaxArenaSize = 3;
		for (int32 Size : Params.RequestedArenaSizes)
		{
			const int32 OddSize = FMath::Clamp(MakeOddAtLeast(Size, 3), 3, 11);
			ArenaSizes.Add(OddSize);
			MaxArenaSize = FMath::Max(MaxArenaSize, OddSize);
		}

		// Stamp BlockedVolume early so maze carving routes around obstacles inside each sector
		StampBlockedVolumes(nullptr, nullptr);

		const int32 MinSectorDim = MaxArenaSize + 2; // room + 1 wall + 1 corridor wrap-around
		const int32 PlayableSpan = N - 2;            // [1..N-2], always odd

		// Choose (Cols, Rows) that maximizes fit while leaving a dedicated final Exit sector when possible.
		const int32 MaxPossibleCols = FMath::Max(0, (PlayableSpan + 1) / (MinSectorDim + 1));
		const int32 MaxPossibleRows = FMath::Max(0, (PlayableSpan + 1) / (MinSectorDim + 1));

		int32 BestCols = 0;
		int32 BestRows = 0;
		const bool bPreferHorizontalFirst = (Rng.RandRange(0, 1) == 0);
		const int32 DesiredTotalSectors = RequestedBosses + 1;

		for (int32 C = 1; C <= MaxPossibleCols; ++C)
		{
			for (int32 R = 1; R <= MaxPossibleRows; ++R)
			{
				const int32 Total = C * R;
				if (Total < 2)
				{
					continue;
				}
				const int32 BestTotal = BestCols * BestRows;
				const bool bCoversDesired = (Total >= DesiredTotalSectors);
				const bool bBestCoversDesired = (BestTotal >= DesiredTotalSectors);

				if (!bBestCoversDesired)
				{
					if (Total > BestTotal)
					{
						BestCols = C;
						BestRows = R;
					}
					else if (Total == BestTotal && bPreferHorizontalFirst && C > BestCols)
					{
						BestCols = C;
						BestRows = R;
					}
					else if (Total == BestTotal && !bPreferHorizontalFirst && R > BestRows)
					{
						BestCols = C;
						BestRows = R;
					}
				}
				else if (bCoversDesired)
				{
					// Prefer smallest sector grid that holds DesiredTotalSectors (larger, richer mazes per sector)
					const int32 AspectDiff = FMath::Abs(C - R);
					const int32 BestAspectDiff = FMath::Abs(BestCols - BestRows);
					if (Total < BestTotal ||
						(Total == BestTotal && AspectDiff < BestAspectDiff) ||
						(Total == BestTotal && AspectDiff == BestAspectDiff && bPreferHorizontalFirst && C > BestCols) ||
						(Total == BestTotal && AspectDiff == BestAspectDiff && !bPreferHorizontalFirst && R > BestRows))
					{
						BestCols = C;
						BestRows = R;
					}
				}
			}
		}

		// Require at least 2 sectors so Start and Exit are cleanly separated by >= 1 mandatory boss room
		if (BestCols * BestRows < 2)
		{
			OutLayout.Stats.BlockedVolumeCellsCount = 0;
			OutLayout.Cells.Init(EDungeonForgeCellType::Solid, N * N);
			SolvePureMaze();
		}
		else
		{
			auto SplitAxisOdd = [&](int32 Count, TArray<FIntPoint>& OutRanges)
			{
				OutRanges.Empty(Count);
				TArray<int32> Widths;
				Widths.Init(MinSectorDim, Count);
				int32 Rem = PlayableSpan - (Count * MinSectorDim + (Count - 1));
				int32 Idx = 0;
				while (Rem >= 2)
				{
					Widths[Idx % Count] += 2;
					Rem -= 2;
					Idx++;
				}
				int32 Cursor = 1;
				for (int32 i = 0; i < Count; ++i)
				{
					OutRanges.Add(FIntPoint(Cursor, Cursor + Widths[i] - 1));
					Cursor += Widths[i] + 1; // +1 leaves a 1-tile even barrier wall between sectors
				}
			};

			TArray<FIntPoint> ColRanges;
			TArray<FIntPoint> RowRanges;
			SplitAxisOdd(BestCols, ColRanges);
			SplitAxisOdd(BestRows, RowRanges);

			// Build serpentine sector order starting at (0, 0) (contains StartCell = (1, 1))
			TArray<FIntPoint> SectorCoords;
			TArray<FIntRect> Sectors;
			if (bPreferHorizontalFirst)
			{
				for (int32 r = 0; r < BestRows; ++r)
				{
					if (r % 2 == 0)
					{
						for (int32 c = 0; c < BestCols; ++c) SectorCoords.Add(FIntPoint(c, r));
					}
					else
					{
						for (int32 c = BestCols - 1; c >= 0; --c) SectorCoords.Add(FIntPoint(c, r));
					}
				}
			}
			else
			{
				for (int32 c = 0; c < BestCols; ++c)
				{
					if (c % 2 == 0)
					{
						for (int32 r = 0; r < BestRows; ++r) SectorCoords.Add(FIntPoint(c, r));
					}
					else
					{
						for (int32 r = BestRows - 1; r >= 0; --r) SectorCoords.Add(FIntPoint(c, r));
					}
				}
			}

			for (const FIntPoint& SC : SectorCoords)
			{
				const FIntPoint XR = ColRanges[SC.X];
				const FIntPoint YR = RowRanges[SC.Y];
				Sectors.Add(FIntRect(XR.X, YR.X, XR.Y, YR.Y));
			}

			// Exact number of boss rooms to chain: leave the last sector as the dedicated final Exit maze
			const int32 NumBosses = FMath::Min(RequestedBosses, Sectors.Num() - 1);

			OutLayout.bBossModeUsed = true;
			OutLayout.StartCell = FIntPoint(1, 1);
			OutLayout.SectorBounds = Sectors;

			// Helper: direction enum from Sector[i] to Sector[i+1]
			enum class EDir : uint8 { East, West, North, South };
			auto DirBetween = [&](int32 i) -> EDir
			{
				const FIntPoint A = SectorCoords[i];
				const FIntPoint B = SectorCoords[i + 1];
				if (B.X > A.X) return EDir::East;
				if (B.X < A.X) return EDir::West;
				if (B.Y > A.Y) return EDir::North;
				return EDir::South;
			};

			struct FPlacedChainRoom
			{
				int32 RoomIdx = 0;
				int32 RX = 0;
				int32 RY = 0;
				int32 Size = 5;
				FIntPoint EnterDoor;
				FIntPoint EnterOuter;
				FIntPoint ExitDoor;
				FIntPoint ExitOuter;
				EDir ExitDir = EDir::East;
			};

			TArray<FPlacedChainRoom> PlacedRooms;
			TSet<FIntPoint> ProtectedBossWalls;
			TSet<FIntPoint> ProtectedBossWallsAndInteriors;

			auto ProtectRoom = [&](const FPlacedChainRoom& R)
			{
				for (int32 X = R.RX; X < R.RX + R.Size; ++X)
				{
					for (int32 Y = R.RY; Y < R.RY + R.Size; ++Y)
					{
						OutLayout.SetCell(X, Y, EDungeonForgeCellType::BossRoom);
						ProtectedBossWallsAndInteriors.Add(FIntPoint(X, Y));
					}
				}
				for (int32 X = R.RX; X < R.RX + R.Size; ++X)
				{
					const FIntPoint SW(X, R.RY - 1);
					const FIntPoint NW(X, R.RY + R.Size);
					ProtectedBossWalls.Add(SW);
					ProtectedBossWalls.Add(NW);
					ProtectedBossWallsAndInteriors.Add(SW);
					ProtectedBossWallsAndInteriors.Add(NW);
				}
				for (int32 Y = R.RY; Y < R.RY + R.Size; ++Y)
				{
					const FIntPoint WW(R.RX - 1, Y);
					const FIntPoint EW(R.RX + R.Size, Y);
					ProtectedBossWalls.Add(WW);
					ProtectedBossWalls.Add(EW);
					ProtectedBossWallsAndInteriors.Add(WW);
					ProtectedBossWallsAndInteriors.Add(EW);
				}
			};

			// Pick an odd value inside [MinOdd, MaxOdd] randomly (clamped safely if range is tight)
			auto PickOddInRange = [&](int32 MinVal, int32 MaxVal) -> int32
			{
				int32 Lo = (MinVal % 2 == 0) ? (MinVal + 1) : MinVal;
				int32 Hi = (MaxVal % 2 == 0) ? (MaxVal - 1) : MaxVal;
				if (Lo > Hi)
				{
					Lo = FMath::Max(1, Lo - 2);
					return (Lo % 2 == 0) ? (Lo + 1) : Lo;
				}
				const int32 Steps = (Hi - Lo) / 2;
				return Lo + Rng.RandRange(0, Steps) * 2;
			};

			// 1. Place each Boss Room flush against its sector's exit barrier wall
			for (int32 i = 0; i < NumBosses; ++i)
			{
				const FIntRect& Sec = Sectors[i];
				const int32 Size = ArenaSizes[i];
				const EDir OutDir = DirBetween(i);
				const bool bHasInDir = (i > 0);
				const EDir InDir = bHasInDir ? DirBetween(i - 1) : EDir::East; // incoming side is OPPOSITE of InDir

				// Respect outer-grid margin (Origin >= 3, Origin + Size <= N - 3) and keep incoming side clear (+2)
				int32 MinRX = FMath::Max(Sec.Min.X, 3);
				int32 MaxRX = FMath::Min(Sec.Max.X - Size + 1, N - 3 - Size);
				int32 MinRY = FMath::Max(Sec.Min.Y, 3);
				int32 MaxRY = FMath::Min(Sec.Max.Y - Size + 1, N - 3 - Size);

				if (bHasInDir)
				{
					if (InDir == EDir::East)  MinRX = FMath::Max(MinRX, Sec.Min.X + 2); // entered from West
					if (InDir == EDir::West)  MaxRX = FMath::Min(MaxRX, Sec.Max.X - Size - 1); // entered from East
					if (InDir == EDir::North) MinRY = FMath::Max(MinRY, Sec.Min.Y + 2); // entered from South
					if (InDir == EDir::South) MaxRY = FMath::Min(MaxRY, Sec.Max.Y - Size - 1); // entered from North
				}

				int32 RX = 0;
				int32 RY = 0;
				switch (OutDir)
				{
				case EDir::East:
					RX = Sec.Max.X - Size + 1;
					RY = PickOddInRange(MinRY, MaxRY);
					break;
				case EDir::West:
					RX = Sec.Min.X;
					RY = PickOddInRange(MinRY, MaxRY);
					break;
				case EDir::North:
					RY = Sec.Max.Y - Size + 1;
					RX = PickOddInRange(MinRX, MaxRX);
					break;
				case EDir::South:
					RY = Sec.Min.Y;
					RX = PickOddInRange(MinRX, MaxRX);
					break;
				}

				const int32 CX = RX + Size / 2;
				const int32 CY = RY + Size / 2;

				FPlacedChainRoom Room;
				Room.RoomIdx = i;
				Room.RX = RX;
				Room.RY = RY;
				Room.Size = Size;
				Room.ExitDir = OutDir;

				switch (OutDir)
				{
				case EDir::East:
					Room.ExitDoor  = FIntPoint(RX + Size, CY);
					Room.ExitOuter = FIntPoint(RX + Size + 1, CY);
					break;
				case EDir::West:
					Room.ExitDoor  = FIntPoint(RX - 1, CY);
					Room.ExitOuter = FIntPoint(RX - 2, CY);
					break;
				case EDir::North:
					Room.ExitDoor  = FIntPoint(CX, RY + Size);
					Room.ExitOuter = FIntPoint(CX, RY + Size + 1);
					break;
				case EDir::South:
					Room.ExitDoor  = FIntPoint(CX, RY - 1);
					Room.ExitOuter = FIntPoint(CX, RY - 2);
					break;
				}

				// Choose EnterDoor strictly from one of the 3 non-exit faces that lies inside Sector[i]
				struct FEnterCand { FIntPoint Door; FIntPoint Outer; };
				TArray<FEnterCand> EnterCands;
				auto TryAddEnterCand = [&](EDir Face, const FIntPoint& Door, const FIntPoint& Outer)
				{
					if (Face != OutDir &&
						Outer.X >= Sec.Min.X && Outer.X <= Sec.Max.X &&
						Outer.Y >= Sec.Min.Y && Outer.Y <= Sec.Max.Y &&
						OutLayout.GetCell(Outer.X, Outer.Y) != EDungeonForgeCellType::BlockedVolume)
					{
						EnterCands.Add({ Door, Outer });
					}
				};
				TryAddEnterCand(EDir::West,  FIntPoint(RX - 1, CY),        FIntPoint(RX - 2, CY));
				TryAddEnterCand(EDir::East,  FIntPoint(RX + Size, CY),     FIntPoint(RX + Size + 1, CY));
				TryAddEnterCand(EDir::South, FIntPoint(CX, RY - 1),        FIntPoint(CX, RY - 2));
				TryAddEnterCand(EDir::North, FIntPoint(CX, RY + Size),     FIntPoint(CX, RY + Size + 1));

				// Fallback without BlockedVolume filter if sector is heavily blocked
				if (EnterCands.Num() == 0)
				{
					auto TryAddAny = [&](EDir Face, const FIntPoint& Door, const FIntPoint& Outer)
					{
						if (Face != OutDir &&
							Outer.X >= Sec.Min.X && Outer.X <= Sec.Max.X &&
							Outer.Y >= Sec.Min.Y && Outer.Y <= Sec.Max.Y)
						{
							EnterCands.Add({ Door, Outer });
						}
					};
					TryAddAny(EDir::West,  FIntPoint(RX - 1, CY),        FIntPoint(RX - 2, CY));
					TryAddAny(EDir::East,  FIntPoint(RX + Size, CY),     FIntPoint(RX + Size + 1, CY));
					TryAddAny(EDir::South, FIntPoint(CX, RY - 1),        FIntPoint(CX, RY - 2));
					TryAddAny(EDir::North, FIntPoint(CX, RY + Size),     FIntPoint(CX, RY + Size + 1));
				}

				const FEnterCand PickedEnter = EnterCands[Rng.RandRange(0, EnterCands.Num() - 1)];
				Room.EnterDoor  = PickedEnter.Door;
				Room.EnterOuter = PickedEnter.Outer;

				ProtectRoom(Room);
				PlacedRooms.Add(Room);
			}

			// 2. Carve an independent winding DFS maze + intra-sector loops strictly inside EACH sector
			//    (barrier walls between sectors are NEVER crossed!)
			for (int32 i = 0; i < Sectors.Num(); ++i)
			{
				const FIntRect& Sec = Sectors[i];
				FIntPoint SectorSeed = OutLayout.StartCell;
				if (i == 0)
				{
					SectorSeed = OutLayout.StartCell;
				}
				else if (i <= NumBosses)
				{
					SectorSeed = PlacedRooms[i - 1].ExitOuter;
				}
				else
				{
					// Trailing post-boss sector: connect cleanly from Sectors[i-1] with 1 doorway across the shared barrier
					const FIntRect& PrevSec = Sectors[i - 1];
					const EDir BridgeDir = DirBetween(i - 1);
					FIntPoint DoorCell = FIntPoint(Sec.Min.X, Sec.Min.Y);
					if (BridgeDir == EDir::East)
					{
						const int32 Y = PickOddInRange(Sec.Min.Y, Sec.Max.Y);
						DoorCell = FIntPoint(PrevSec.Max.X + 1, Y);
						SectorSeed = FIntPoint(Sec.Min.X, Y);
					}
					else if (BridgeDir == EDir::West)
					{
						const int32 Y = PickOddInRange(Sec.Min.Y, Sec.Max.Y);
						DoorCell = FIntPoint(PrevSec.Min.X - 1, Y);
						SectorSeed = FIntPoint(Sec.Max.X, Y);
					}
					else if (BridgeDir == EDir::North)
					{
						const int32 X = PickOddInRange(Sec.Min.X, Sec.Max.X);
						DoorCell = FIntPoint(X, PrevSec.Max.Y + 1);
						SectorSeed = FIntPoint(X, Sec.Min.Y);
					}
					else
					{
						const int32 X = PickOddInRange(Sec.Min.X, Sec.Max.X);
						DoorCell = FIntPoint(X, PrevSec.Min.Y - 1);
						SectorSeed = FIntPoint(X, Sec.Max.Y);
					}
					OutLayout.SetCell(DoorCell.X, DoorCell.Y, EDungeonForgeCellType::Corridor);
				}

				if (OutLayout.GetCell(SectorSeed.X, SectorSeed.Y) == EDungeonForgeCellType::BlockedVolume)
				{
					OutLayout.SetCell(SectorSeed.X, SectorSeed.Y, EDungeonForgeCellType::Solid);
				}

				CarveMazeRegionDFS(
					OutLayout, Rng,
					Sec.Min.X, Sec.Max.X, Sec.Min.Y, Sec.Max.Y,
					SectorSeed, Params.TurnBias, Params.MaxStraightRun);

				// Carve any pockets left inside this sector (e.g. around a boss room or BlockedVolume)
				for (int32 X = Sec.Min.X; X <= Sec.Max.X; X += 2)
				{
					for (int32 Y = Sec.Min.Y; Y <= Sec.Max.Y; Y += 2)
					{
						if (OutLayout.GetCell(X, Y) == EDungeonForgeCellType::Solid)
						{
							CarveMazeRegionDFS(
								OutLayout, Rng,
								Sec.Min.X, Sec.Max.X, Sec.Min.Y, Sec.Max.Y,
								FIntPoint(X, Y), Params.TurnBias, Params.MaxStraightRun);
						}
					}
				}

				// If this sector has a boss room, make sure its EnterOuter connects cleanly to SectorSeed
				if (i < NumBosses)
				{
					const FPlacedChainRoom& R = PlacedRooms[i];
					if (!OutLayout.IsWalkable(R.EnterOuter.X, R.EnterOuter.Y))
					{
						OutLayout.SetCell(R.EnterOuter.X, R.EnterOuter.Y, EDungeonForgeCellType::Corridor);
					}
					ConnectPointToNearestWalkableBFS(
						OutLayout, R.EnterOuter,
						Sec.Min.X, Sec.Max.X, Sec.Min.Y, Sec.Max.Y,
						&ProtectedBossWallsAndInteriors);
				}

				// Stitch any disconnected pockets STRICTLY inside Sec (never crosses sector barriers or boss walls!)
				StitchDisconnectedComponentsBFS(
					OutLayout, Rng,
					Sec.Min.X, Sec.Max.X, Sec.Min.Y, Sec.Max.Y,
					&ProtectedBossWallsAndInteriors,
					&SectorSeed);

				// Inject loops STRICTLY inside Sec (never creates cross-sector bypasses!)
				InjectLoopsSafe(
					OutLayout, Rng,
					Sec.Min.X, Sec.Max.X, Sec.Min.Y, Sec.Max.Y,
					Params.LoopProbability);
			}

			// 3. Place ExitCell inside the LAST sector (at its corner farthest from the incoming boss ExitDoor)
			{
				const FIntRect& ExitSec = Sectors.Last();
				const FIntPoint PrevExit = PlacedRooms.Last().ExitOuter;
				const FIntPoint Corners[4] = {
					FIntPoint(ExitSec.Min.X, ExitSec.Min.Y),
					FIntPoint(ExitSec.Max.X, ExitSec.Min.Y),
					FIntPoint(ExitSec.Min.X, ExitSec.Max.Y),
					FIntPoint(ExitSec.Max.X, ExitSec.Max.Y)
				};
				int32 BestDist = -1;
				FIntPoint BestExit = Corners[3];
				for (const FIntPoint& C : Corners)
				{
					if (OutLayout.GetCell(C.X, C.Y) == EDungeonForgeCellType::BlockedVolume)
					{
						continue;
					}
					const int32 Dist = FMath::Abs(C.X - PrevExit.X) + FMath::Abs(C.Y - PrevExit.Y);
					if (Dist > BestDist)
					{
						BestDist = Dist;
						BestExit = C;
					}
				}
				OutLayout.ExitCell = BestExit;
				if (!OutLayout.IsWalkable(OutLayout.ExitCell.X, OutLayout.ExitCell.Y))
				{
					OutLayout.SetCell(OutLayout.ExitCell.X, OutLayout.ExitCell.Y, EDungeonForgeCellType::Corridor);
					ConnectPointToNearestWalkableBFS(
						OutLayout, OutLayout.ExitCell,
						ExitSec.Min.X, ExitSec.Max.X, ExitSec.Min.Y, ExitSec.Max.Y,
						&ProtectedBossWallsAndInteriors);
				}
			}

			// 4. Open ONLY the exact 2 doors (1 BossDoorEnter, 1 BossDoorExit) for every Boss Room
			for (int32 i = 0; i < PlacedRooms.Num(); ++i)
			{
				const FPlacedChainRoom& R = PlacedRooms[i];
				OutLayout.SetCell(R.EnterDoor.X, R.EnterDoor.Y, EDungeonForgeCellType::BossDoorEnter);
				OutLayout.SetCell(R.ExitDoor.X,  R.ExitDoor.Y,  EDungeonForgeCellType::BossDoorExit);
				if (!OutLayout.IsWalkable(R.ExitOuter.X, R.ExitOuter.Y))
				{
					OutLayout.SetCell(R.ExitOuter.X, R.ExitOuter.Y, EDungeonForgeCellType::Corridor);
				}

				FDungeonRoomBounds RoomInfo;
				RoomInfo.RoomIndex = i;
				RoomInfo.RoomName = Params.RequestedArenaNames.IsValidIndex(i) && !Params.RequestedArenaNames[i].IsNone()
					? Params.RequestedArenaNames[i]
					: FName(*FString::Printf(TEXT("BossRoom_%d"), i + 1));
				RoomInfo.OriginX = R.RX;
				RoomInfo.OriginY = R.RY;
				RoomInfo.Width = R.Size;
				RoomInfo.Height = R.Size;
				RoomInfo.CenterCell = FIntPoint(R.RX + R.Size / 2, R.RY + R.Size / 2);
				RoomInfo.EntranceDoorCell = R.EnterDoor;
				RoomInfo.ExitDoorCell = R.ExitDoor;
				OutLayout.Rooms.Add(RoomInfo);
			}

			OutLayout.SetCell(OutLayout.StartCell.X, OutLayout.StartCell.Y, EDungeonForgeCellType::Start);
			OutLayout.SetCell(OutLayout.ExitCell.X, OutLayout.ExitCell.Y, EDungeonForgeCellType::Exit);

			const double CarveEndSec = FPlatformTime::Seconds();
			OutLayout.Stats.CarveTimeMs = (CarveEndSec - StartSec) * 1000.0;
		}
	}

	const double StitchStartSec = FPlatformTime::Seconds();
	ComputeBfsDistancesAndVerify(OutLayout);
	ComputeTopologyMetricsAndChokepoints(OutLayout);
	const double EndSec = FPlatformTime::Seconds();

	OutLayout.Stats.StitchAndVerifyTimeMs = (EndSec - StitchStartSec) * 1000.0;
	OutLayout.Stats.TotalTimeMs = (EndSec - StartSec) * 1000.0;

	return true;
}

void FDungeonLayoutSolver::CarveMazeRegionDFS(
	FDungeonLayoutData& Layout,
	FRandomStream& Rng,
	int32 MinX, int32 MaxX,
	int32 MinY, int32 MaxY,
	FIntPoint SeedCell,
	float TurnBias,
	int32 MaxStraightRun)
{
	int32 SX = FMath::Clamp(SeedCell.X, MinX, MaxX);
	int32 SY = FMath::Clamp(SeedCell.Y, MinY, MaxY);
	if (SX % 2 == 0) SX = (SX + 1 <= MaxX) ? (SX + 1) : FMath::Max(MinX, SX - 1);
	if (SY % 2 == 0) SY = (SY + 1 <= MaxY) ? (SY + 1) : FMath::Max(MinY, SY - 1);

	if (Layout.GetCell(SX, SY) == EDungeonForgeCellType::BlockedVolume)
	{
		return;
	}

	TArray<FIntPoint> Stack;
	if (Layout.GetCell(SX, SY) == EDungeonForgeCellType::Solid)
	{
		Layout.SetCell(SX, SY, EDungeonForgeCellType::Corridor);
	}
	Stack.Push(FIntPoint(SX, SY));

	const FIntPoint Dirs[4] = {
		FIntPoint(0, 2),
		FIntPoint(0, -2),
		FIntPoint(2, 0),
		FIntPoint(-2, 0)
	};

	int32 LastDir = -1;
	int32 StraightSteps = 0;

	while (Stack.Num() > 0)
	{
		const FIntPoint Curr = Stack.Top();
		TArray<int32> ValidDirs;

		for (int32 d = 0; d < 4; ++d)
		{
			const int32 MidX = Curr.X + Dirs[d].X / 2;
			const int32 MidY = Curr.Y + Dirs[d].Y / 2;
			const int32 NX = Curr.X + Dirs[d].X;
			const int32 NY = Curr.Y + Dirs[d].Y;
			if (NX >= MinX && NX <= MaxX && NY >= MinY && NY <= MaxY)
			{
				if (Layout.GetCell(NX, NY) == EDungeonForgeCellType::Solid &&
					Layout.GetCell(MidX, MidY) != EDungeonForgeCellType::BlockedVolume)
				{
					if (MaxStraightRun > 0 && d == LastDir && StraightSteps >= MaxStraightRun)
					{
						continue;
					}
					ValidDirs.Add(d);
				}
			}
		}

		if (ValidDirs.Num() == 0)
		{
			for (int32 d = 0; d < 4; ++d)
			{
				const int32 MidX = Curr.X + Dirs[d].X / 2;
				const int32 MidY = Curr.Y + Dirs[d].Y / 2;
				const int32 NX = Curr.X + Dirs[d].X;
				const int32 NY = Curr.Y + Dirs[d].Y;
				if (NX >= MinX && NX <= MaxX && NY >= MinY && NY <= MaxY &&
					Layout.GetCell(NX, NY) == EDungeonForgeCellType::Solid &&
					Layout.GetCell(MidX, MidY) != EDungeonForgeCellType::BlockedVolume)
				{
					ValidDirs.Add(d);
				}
			}
		}

		if (ValidDirs.Num() > 0)
		{
			int32 Chosen = -1;
			TArray<int32> TurnDirs;
			for (int32 d : ValidDirs)
			{
				if (d != LastDir) TurnDirs.Add(d);
			}

			if (TurnDirs.Num() > 0 && (LastDir == -1 || Rng.FRand() < TurnBias))
			{
				Chosen = TurnDirs[Rng.RandRange(0, TurnDirs.Num() - 1)];
			}
			else
			{
				Chosen = ValidDirs[Rng.RandRange(0, ValidDirs.Num() - 1)];
			}

			StraightSteps = (Chosen == LastDir) ? (StraightSteps + 1) : 0;

			const int32 MidX = Curr.X + Dirs[Chosen].X / 2;
			const int32 MidY = Curr.Y + Dirs[Chosen].Y / 2;
			const FIntPoint Next(Curr.X + Dirs[Chosen].X, Curr.Y + Dirs[Chosen].Y);

			if (Layout.GetCell(MidX, MidY) == EDungeonForgeCellType::Solid)
			{
				Layout.SetCell(MidX, MidY, EDungeonForgeCellType::Corridor);
			}
			Layout.SetCell(Next.X, Next.Y, EDungeonForgeCellType::Corridor);
			Layout.GraphEdges.Add({ Curr, Next, EDungeonEdgeKind::DFSTree });

			LastDir = Chosen;
			Stack.Push(Next);
		}
		else
		{
			Stack.Pop();
			LastDir = -1;
			StraightSteps = 0;
		}
	}
}

void FDungeonLayoutSolver::ConnectPointToNearestWalkableBFS(
	FDungeonLayoutData& Layout,
	const FIntPoint& Origin,
	int32 MinX, int32 MaxX,
	int32 MinY, int32 MaxY,
	const TSet<FIntPoint>* ProtectedCells)
{
	const FIntPoint Dirs[4] = { {0,1}, {0,-1}, {1,0}, {-1,0} };

	if (Layout.IsWalkable(Origin.X, Origin.Y))
	{
		for (int32 d = 0; d < 4; ++d)
		{
			const FIntPoint Neighbor = Origin + Dirs[d];
			if (Neighbor.X >= MinX && Neighbor.X <= MaxX && Neighbor.Y >= MinY && Neighbor.Y <= MaxY &&
				Layout.IsWalkable(Neighbor.X, Neighbor.Y) &&
				(!ProtectedCells || !ProtectedCells->Contains(Neighbor)))
			{
				return;
			}
		}
	}

	TQueue<FIntPoint> Queue;
	TMap<FIntPoint, FIntPoint> ParentMap;
	TSet<FIntPoint> Visited;

	Queue.Enqueue(Origin);
	Visited.Add(Origin);

	TOptional<FIntPoint> FoundTarget;
	while (!Queue.IsEmpty())
	{
		FIntPoint Curr;
		Queue.Dequeue(Curr);

		if (Curr != Origin && Layout.IsWalkable(Curr.X, Curr.Y) &&
			(!ProtectedCells || !ProtectedCells->Contains(Curr)))
		{
			FoundTarget = Curr;
			break;
		}

		for (int32 d = 0; d < 4; ++d)
		{
			const FIntPoint Next = Curr + Dirs[d];
			if (Next.X >= MinX && Next.X <= MaxX && Next.Y >= MinY && Next.Y <= MaxY &&
				Layout.GetCell(Next.X, Next.Y) != EDungeonForgeCellType::BlockedVolume &&
				(!ProtectedCells || !ProtectedCells->Contains(Next)) &&
				!Visited.Contains(Next))
			{
				Visited.Add(Next);
				ParentMap.Add(Next, Curr);
				Queue.Enqueue(Next);
			}
		}
	}

	if (FoundTarget.IsSet())
	{
		FIntPoint Curr = FoundTarget.GetValue();
		while (ParentMap.Contains(Curr))
		{
			const FIntPoint Prev = ParentMap[Curr];
			if (Layout.GetCell(Curr.X, Curr.Y) == EDungeonForgeCellType::Solid)
			{
				Layout.SetCell(Curr.X, Curr.Y, EDungeonForgeCellType::Corridor);
			}
			Layout.GraphEdges.Add({ Prev, Curr, EDungeonEdgeKind::BFSStitch });
			Curr = Prev;
		}
		if (Layout.GetCell(Origin.X, Origin.Y) == EDungeonForgeCellType::Solid)
		{
			Layout.SetCell(Origin.X, Origin.Y, EDungeonForgeCellType::Corridor);
		}
	}
}

void FDungeonLayoutSolver::StitchDisconnectedComponentsBFS(
	FDungeonLayoutData& Layout,
	FRandomStream& Rng,
	int32 MinX, int32 MaxX,
	int32 MinY, int32 MaxY,
	const TSet<FIntPoint>* ProtectedCells,
	const FIntPoint* SeedCell)
{
	const FIntPoint Dirs[4] = { {0,1}, {0,-1}, {1,0}, {-1,0} };
	const int32 N = Layout.GridSize;

	auto IsUsableInRegion = [&](const FIntPoint& Pt) -> bool
	{
		return Pt.X >= MinX && Pt.X <= MaxX &&
			Pt.Y >= MinY && Pt.Y <= MaxY &&
			Layout.IsWalkable(Pt.X, Pt.Y) &&
			(!ProtectedCells || !ProtectedCells->Contains(Pt));
	};

	for (int32 SafetyIter = 0; SafetyIter < N * N; ++SafetyIter)
	{
		FIntPoint Anchor(-1, -1);
		if (SeedCell && IsUsableInRegion(*SeedCell))
		{
			Anchor = *SeedCell;
		}
		else if (IsUsableInRegion(Layout.StartCell))
		{
			Anchor = Layout.StartCell;
		}
		else
		{
			for (int32 X = MinX; X <= MaxX && Anchor.X < 0; ++X)
			{
				for (int32 Y = MinY; Y <= MaxY && Anchor.X < 0; ++Y)
				{
					const FIntPoint Pt(X, Y);
					if (IsUsableInRegion(Pt))
					{
						Anchor = Pt;
					}
				}
			}
		}

		if (Anchor.X < 0)
		{
			break;
		}

		TSet<FIntPoint> MainComp;
		TQueue<FIntPoint> FloodQ;
		MainComp.Add(Anchor);
		FloodQ.Enqueue(Anchor);

		while (!FloodQ.IsEmpty())
		{
			FIntPoint Curr;
			FloodQ.Dequeue(Curr);
			for (int32 d = 0; d < 4; ++d)
			{
				const FIntPoint Next = Curr + Dirs[d];
				if (IsUsableInRegion(Next) && !MainComp.Contains(Next))
				{
					MainComp.Add(Next);
					FloodQ.Enqueue(Next);
				}
			}
		}

		TOptional<FIntPoint> UnreachableSeed;
		for (int32 X = MinX; X <= MaxX && !UnreachableSeed.IsSet(); ++X)
		{
			for (int32 Y = MinY; Y <= MaxY && !UnreachableSeed.IsSet(); ++Y)
			{
				const FIntPoint Pt(X, Y);
				if (Layout.IsWalkable(X, Y) &&
					(!ProtectedCells || !ProtectedCells->Contains(Pt)) &&
					!MainComp.Contains(Pt))
				{
					UnreachableSeed = Pt;
				}
			}
		}

		if (!UnreachableSeed.IsSet())
		{
			break;
		}

		TQueue<FIntPoint> BridgeQ;
		TMap<FIntPoint, FIntPoint> ParentMap;
		TSet<FIntPoint> Visited;

		BridgeQ.Enqueue(UnreachableSeed.GetValue());
		Visited.Add(UnreachableSeed.GetValue());

		TOptional<FIntPoint> BridgeHit;
		while (!BridgeQ.IsEmpty())
		{
			FIntPoint Curr;
			BridgeQ.Dequeue(Curr);
			if (MainComp.Contains(Curr))
			{
				BridgeHit = Curr;
				break;
			}

			const int32 StartDir = Rng.RandRange(0, 3);
			for (int32 k = 0; k < 4; ++k)
			{
				const FIntPoint Next = Curr + Dirs[(StartDir + k) % 4];
				if (Next.X >= MinX && Next.X <= MaxX && Next.Y >= MinY && Next.Y <= MaxY &&
					Layout.GetCell(Next.X, Next.Y) != EDungeonForgeCellType::BlockedVolume &&
					(!ProtectedCells || !ProtectedCells->Contains(Next)) &&
					!Visited.Contains(Next))
				{
					Visited.Add(Next);
					ParentMap.Add(Next, Curr);
					BridgeQ.Enqueue(Next);
				}
			}
		}

		if (!BridgeHit.IsSet())
		{
			break;
		}

		FIntPoint Trace = BridgeHit.GetValue();
		while (ParentMap.Contains(Trace))
		{
			const FIntPoint Prev = ParentMap[Trace];
			if (Layout.GetCell(Trace.X, Trace.Y) == EDungeonForgeCellType::Solid)
			{
				Layout.SetCell(Trace.X, Trace.Y, EDungeonForgeCellType::Corridor);
			}
			Layout.GraphEdges.Add({ Prev, Trace, EDungeonEdgeKind::BFSStitch });
			Trace = Prev;
		}
	}
}

void FDungeonLayoutSolver::InjectLoopsSafe(
	FDungeonLayoutData& Layout,
	FRandomStream& Rng,
	int32 MinX, int32 MaxX,
	int32 MinY, int32 MaxY,
	float LoopProbability)
{
	if (LoopProbability <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	auto IsCorridor = [&](int32 X, int32 Y) -> bool
	{
		const EDungeonForgeCellType C = Layout.GetCell(X, Y);
		return C == EDungeonForgeCellType::Corridor ||
			C == EDungeonForgeCellType::Start ||
			C == EDungeonForgeCellType::Exit;
	};

	for (int32 X = MinX + 1; X < MaxX; ++X)
	{
		for (int32 Y = MinY + 1; Y < MaxY; ++Y)
		{
			if (Layout.GetCell(X, Y) != EDungeonForgeCellType::Solid)
			{
				continue;
			}

			const bool bVertBridge =
				IsCorridor(X, Y + 1) && IsCorridor(X, Y - 1) &&
				!Layout.IsWalkable(X - 1, Y) && !Layout.IsWalkable(X + 1, Y);

			const bool bHorizBridge =
				IsCorridor(X + 1, Y) && IsCorridor(X - 1, Y) &&
				!Layout.IsWalkable(X, Y + 1) && !Layout.IsWalkable(X, Y - 1);

			if (!(bVertBridge || bHorizBridge) || Rng.FRand() >= LoopProbability)
			{
				continue;
			}

			bool bCreates2x2 = false;
			for (int32 ox = -1; ox <= 0 && !bCreates2x2; ++ox)
			{
				for (int32 oy = -1; oy <= 0 && !bCreates2x2; ++oy)
				{
					int32 OpenCount = 0;
					for (int32 cx = 0; cx <= 1; ++cx)
					{
						for (int32 cy = 0; cy <= 1; ++cy)
						{
							const int32 TX = X + ox + cx;
							const int32 TY = Y + oy + cy;
							if ((TX == X && TY == Y) || Layout.IsWalkable(TX, TY))
							{
								OpenCount++;
							}
						}
					}
					if (OpenCount == 4)
					{
						bCreates2x2 = true;
					}
				}
			}

			if (!bCreates2x2)
			{
				Layout.SetCell(X, Y, EDungeonForgeCellType::LoopBridge);
				Layout.Stats.LoopEdgeCount++;

				if (bVertBridge)
				{
					Layout.GraphEdges.Add({ FIntPoint(X, Y - 1), FIntPoint(X, Y + 1), EDungeonEdgeKind::LoopBridge });
				}
				else
				{
					Layout.GraphEdges.Add({ FIntPoint(X - 1, Y), FIntPoint(X + 1, Y), EDungeonEdgeKind::LoopBridge });
				}
			}
		}
	}
}

bool FDungeonLayoutSolver::ComputeBfsDistancesAndVerify(FDungeonLayoutData& InOutLayout)
{
	const int32 N = InOutLayout.GridSize;
	InOutLayout.DistanceFromStart.Init(-1, N * N);
	InOutLayout.MaxDistanceFromStart = 0;
	InOutLayout.ShortestPathCells.Empty();
	InOutLayout.Stats.bStartToExitReachable = false;
	InOutLayout.Stats.ShortestPathLength = 0;
	InOutLayout.Stats.MaxBfsDepth = 0;

	if (!InOutLayout.IsWalkable(InOutLayout.StartCell.X, InOutLayout.StartCell.Y))
	{
		return false;
	}

	TQueue<FIntPoint> Queue;
	TMap<FIntPoint, FIntPoint> ParentMap;

	const int32 StartIdx = InOutLayout.StartCell.Y * N + InOutLayout.StartCell.X;
	InOutLayout.DistanceFromStart[StartIdx] = 0;
	Queue.Enqueue(InOutLayout.StartCell);

	const FIntPoint Dirs[4] = { {0,1}, {0,-1}, {1,0}, {-1,0} };
	bool bFoundExit = false;

	while (!Queue.IsEmpty())
	{
		FIntPoint Curr;
		Queue.Dequeue(Curr);
		const int32 CurrDist = InOutLayout.DistanceFromStart[Curr.Y * N + Curr.X];
		InOutLayout.MaxDistanceFromStart = FMath::Max(InOutLayout.MaxDistanceFromStart, CurrDist);

		if (Curr == InOutLayout.ExitCell)
		{
			bFoundExit = true;
		}

		for (int32 d = 0; d < 4; ++d)
		{
			const FIntPoint Next = Curr + Dirs[d];
			if (InOutLayout.IsValidCell(Next.X, Next.Y) && InOutLayout.IsWalkable(Next.X, Next.Y))
			{
				const int32 NextIdx = Next.Y * N + Next.X;
				if (InOutLayout.DistanceFromStart[NextIdx] == -1)
				{
					InOutLayout.DistanceFromStart[NextIdx] = CurrDist + 1;
					ParentMap.Add(Next, Curr);
					Queue.Enqueue(Next);
				}
			}
		}
	}

	InOutLayout.Stats.MaxBfsDepth = InOutLayout.MaxDistanceFromStart;

	if (bFoundExit)
	{
		TArray<FIntPoint> ReversedPath;
		FIntPoint Curr = InOutLayout.ExitCell;
		ReversedPath.Add(Curr);
		while (ParentMap.Contains(Curr))
		{
			Curr = ParentMap[Curr];
			ReversedPath.Add(Curr);
		}
		for (int32 i = ReversedPath.Num() - 1; i >= 0; --i)
		{
			InOutLayout.ShortestPathCells.Add(ReversedPath[i]);
		}
		InOutLayout.Stats.bStartToExitReachable = true;
		InOutLayout.Stats.ShortestPathLength = InOutLayout.ShortestPathCells.Num();
	}

	return bFoundExit;
}

void FDungeonLayoutSolver::ComputeTopologyMetricsAndChokepoints(FDungeonLayoutData& InOutLayout)
{
	const int32 N = InOutLayout.GridSize;
	InOutLayout.Stats.TotalGridCells = N * N;
	InOutLayout.Stats.WalkableCells = 0;
	InOutLayout.Stats.DeadEndCount = 0;
	InOutLayout.Stats.BossRoomCount = InOutLayout.Rooms.Num();
	InOutLayout.ArticulationCells.Empty();
	InOutLayout.CriticalChokepoints.Empty();

	const FIntPoint Dirs[4] = { {0,1}, {0,-1}, {1,0}, {-1,0} };

	for (int32 X = 0; X < N; ++X)
	{
		for (int32 Y = 0; Y < N; ++Y)
		{
			if (!InOutLayout.IsWalkable(X, Y))
			{
				continue;
			}
			InOutLayout.Stats.WalkableCells++;

			const EDungeonForgeCellType Type = InOutLayout.GetCell(X, Y);
			if (Type == EDungeonForgeCellType::Corridor)
			{
				int32 OpenNeighbors = 0;
				for (int32 d = 0; d < 4; ++d)
				{
					if (InOutLayout.IsWalkable(X + Dirs[d].X, Y + Dirs[d].Y))
					{
						OpenNeighbors++;
					}
				}
				if (OpenNeighbors <= 1)
				{
					InOutLayout.Stats.DeadEndCount++;
				}
			}
		}
	}

	// Iterative Tarjan's Articulation-Point Algorithm (O(V + E), zero stack overflow risk)
	const int32 Total = N * N;
	TArray<int32> Disc;
	TArray<int32> Low;
	TArray<int32> Parent;
	TArray<int32> NextDir;
	TArray<int32> ChildCount;
	TArray<bool>  bIsArticulation;

	Disc.Init(-1, Total);
	Low.Init(0, Total);
	Parent.Init(-1, Total);
	NextDir.Init(0, Total);
	ChildCount.Init(0, Total);
	bIsArticulation.Init(false, Total);

	int32 TimeCounter = 0;
	TArray<int32> Stack;

	for (int32 RootY = 0; RootY < N; ++RootY)
	{
		for (int32 RootX = 0; RootX < N; ++RootX)
		{
			if (!InOutLayout.IsWalkable(RootX, RootY)) continue;
			const int32 RootIdx = RootY * N + RootX;
			if (Disc[RootIdx] != -1) continue;

			Disc[RootIdx] = Low[RootIdx] = ++TimeCounter;
			Stack.Push(RootIdx);

			while (Stack.Num() > 0)
			{
				const int32 U = Stack.Top();
				const int32 UX = U % N;
				const int32 UY = U / N;

				if (NextDir[U] < 4)
				{
					const int32 d = NextDir[U]++;
					const int32 VX = UX + Dirs[d].X;
					const int32 VY = UY + Dirs[d].Y;
					if (!InOutLayout.IsValidCell(VX, VY) || !InOutLayout.IsWalkable(VX, VY))
					{
						continue;
					}

					const int32 V = VY * N + VX;
					if (Disc[V] == -1)
					{
						Parent[V] = U;
						ChildCount[U]++;
						Disc[V] = Low[V] = ++TimeCounter;
						Stack.Push(V);
					}
					else if (V != Parent[U])
					{
						Low[U] = FMath::Min(Low[U], Disc[V]);
					}
				}
				else
				{
					Stack.Pop();
					const int32 P = Parent[U];
					if (P != -1)
					{
						Low[P] = FMath::Min(Low[P], Low[U]);
						if (Parent[P] == -1)
						{
							if (ChildCount[P] > 1)
							{
								bIsArticulation[P] = true;
							}
						}
						else if (Low[U] >= Disc[P])
						{
							bIsArticulation[P] = true;
						}
					}
				}
			}
		}
	}

	TSet<FIntPoint> SpineSet;
	for (const FIntPoint& P : InOutLayout.ShortestPathCells)
	{
		SpineSet.Add(P);
	}

	for (int32 Idx = 0; Idx < Total; ++Idx)
	{
		if (bIsArticulation[Idx])
		{
			const FIntPoint Coord(Idx % N, Idx / N);
			if (InOutLayout.GetCell(Coord.X, Coord.Y) != EDungeonForgeCellType::BossRoom)
			{
				InOutLayout.ArticulationCells.Add(Coord);
				if (SpineSet.Contains(Coord))
				{
					InOutLayout.CriticalChokepoints.Add(Coord);
				}
			}
		}
	}

	InOutLayout.Stats.ArticulationChokepointCount = InOutLayout.ArticulationCells.Num();
	InOutLayout.Stats.CriticalSpineChokepointCount = InOutLayout.CriticalChokepoints.Num();
}

FString FDungeonLayoutSolver::CellTypeToString(EDungeonForgeCellType Type)
{
	switch (Type)
	{
	case EDungeonForgeCellType::Solid:         return TEXT("Solid");
	case EDungeonForgeCellType::Corridor:      return TEXT("Corridor");
	case EDungeonForgeCellType::Start:         return TEXT("Start");
	case EDungeonForgeCellType::Exit:          return TEXT("Exit");
	case EDungeonForgeCellType::BossRoom:      return TEXT("BossRoom");
	case EDungeonForgeCellType::BossDoorEnter: return TEXT("BossDoorEnter");
	case EDungeonForgeCellType::BossDoorExit:  return TEXT("BossDoorExit");
	case EDungeonForgeCellType::LoopBridge:    return TEXT("LoopBridge");
	case EDungeonForgeCellType::BlockedVolume: return TEXT("BlockedVolume");
	default:                                   return TEXT("Unknown");
	}
}

EDungeonForgeCellType FDungeonLayoutSolver::StringToCellType(const FString& Token)
{
	if (Token == TEXT("Corridor"))      return EDungeonForgeCellType::Corridor;
	if (Token == TEXT("Start"))         return EDungeonForgeCellType::Start;
	if (Token == TEXT("Exit"))          return EDungeonForgeCellType::Exit;
	if (Token == TEXT("BossRoom"))      return EDungeonForgeCellType::BossRoom;
	if (Token == TEXT("BossDoorEnter")) return EDungeonForgeCellType::BossDoorEnter;
	if (Token == TEXT("BossDoorExit"))  return EDungeonForgeCellType::BossDoorExit;
	if (Token == TEXT("LoopBridge"))    return EDungeonForgeCellType::LoopBridge;
	if (Token == TEXT("BlockedVolume")) return EDungeonForgeCellType::BlockedVolume;
	return EDungeonForgeCellType::Solid;
}

FString FDungeonLayoutSolver::SerializeToJson(const FDungeonLayoutData& Layout)
{
	TSharedRef<FJsonObject> RootObj = MakeShared<FJsonObject>();
	RootObj->SetNumberField(TEXT("seed"), Layout.Seed);
	RootObj->SetNumberField(TEXT("gridSize"), Layout.GridSize);
	RootObj->SetNumberField(TEXT("tileSizeCm"), Layout.TileSize);
	RootObj->SetBoolField(TEXT("bossModeUsed"), Layout.bBossModeUsed);

	TSharedRef<FJsonObject> StartObj = MakeShared<FJsonObject>();
	StartObj->SetNumberField(TEXT("x"), Layout.StartCell.X);
	StartObj->SetNumberField(TEXT("y"), Layout.StartCell.Y);
	RootObj->SetObjectField(TEXT("startCell"), StartObj);

	TSharedRef<FJsonObject> ExitObj = MakeShared<FJsonObject>();
	ExitObj->SetNumberField(TEXT("x"), Layout.ExitCell.X);
	ExitObj->SetNumberField(TEXT("y"), Layout.ExitCell.Y);
	RootObj->SetObjectField(TEXT("exitCell"), ExitObj);

	TSharedRef<FJsonObject> StatsObj = MakeShared<FJsonObject>();
	StatsObj->SetNumberField(TEXT("carveTimeMs"), Layout.Stats.CarveTimeMs);
	StatsObj->SetNumberField(TEXT("totalTimeMs"), Layout.Stats.TotalTimeMs);
	StatsObj->SetNumberField(TEXT("walkableCells"), Layout.Stats.WalkableCells);
	StatsObj->SetNumberField(TEXT("deadEndCount"), Layout.Stats.DeadEndCount);
	StatsObj->SetNumberField(TEXT("loopEdgeCount"), Layout.Stats.LoopEdgeCount);
	StatsObj->SetNumberField(TEXT("maxBfsDepth"), Layout.Stats.MaxBfsDepth);
	StatsObj->SetNumberField(TEXT("criticalChokepoints"), Layout.Stats.CriticalSpineChokepointCount);
	StatsObj->SetNumberField(TEXT("blockedVolumeCells"), Layout.Stats.BlockedVolumeCellsCount);
	StatsObj->SetBoolField(TEXT("startToExitReachable"), Layout.Stats.bStartToExitReachable);
	StatsObj->SetNumberField(TEXT("shortestPathLength"), Layout.Stats.ShortestPathLength);
	RootObj->SetObjectField(TEXT("stats"), StatsObj);

	TArray<TSharedPtr<FJsonValue>> RoomsArr;
	for (const FDungeonRoomBounds& Room : Layout.Rooms)
	{
		TSharedRef<FJsonObject> RObj = MakeShared<FJsonObject>();
		RObj->SetNumberField(TEXT("index"), Room.RoomIndex);
		RObj->SetStringField(TEXT("name"), Room.RoomName.ToString());
		RObj->SetNumberField(TEXT("originX"), Room.OriginX);
		RObj->SetNumberField(TEXT("originY"), Room.OriginY);
		RObj->SetNumberField(TEXT("width"), Room.Width);
		RObj->SetNumberField(TEXT("height"), Room.Height);
		TSharedRef<FJsonObject> EnterObj = MakeShared<FJsonObject>();
		EnterObj->SetNumberField(TEXT("x"), Room.EntranceDoorCell.X);
		EnterObj->SetNumberField(TEXT("y"), Room.EntranceDoorCell.Y);
		RObj->SetObjectField(TEXT("entranceDoorCell"), EnterObj);
		TSharedRef<FJsonObject> ExitDoorObj = MakeShared<FJsonObject>();
		ExitDoorObj->SetNumberField(TEXT("x"), Room.ExitDoorCell.X);
		ExitDoorObj->SetNumberField(TEXT("y"), Room.ExitDoorCell.Y);
		RObj->SetObjectField(TEXT("exitDoorCell"), ExitDoorObj);
		RoomsArr.Add(MakeShared<FJsonValueObject>(RObj));
	}
	RootObj->SetArrayField(TEXT("bossRooms"), RoomsArr);

	TArray<TSharedPtr<FJsonValue>> PathArr;
	for (const FIntPoint& P : Layout.ShortestPathCells)
	{
		TSharedRef<FJsonObject> PObj = MakeShared<FJsonObject>();
		PObj->SetNumberField(TEXT("x"), P.X);
		PObj->SetNumberField(TEXT("y"), P.Y);
		PathArr.Add(MakeShared<FJsonValueObject>(PObj));
	}
	RootObj->SetArrayField(TEXT("shortestPathCells"), PathArr);

	TArray<TSharedPtr<FJsonValue>> ChokeArr;
	for (const FIntPoint& CP : Layout.CriticalChokepoints)
	{
		TSharedRef<FJsonObject> CObj = MakeShared<FJsonObject>();
		CObj->SetNumberField(TEXT("x"), CP.X);
		CObj->SetNumberField(TEXT("y"), CP.Y);
		ChokeArr.Add(MakeShared<FJsonValueObject>(CObj));
	}
	RootObj->SetArrayField(TEXT("criticalChokepoints"), ChokeArr);

	TArray<TSharedPtr<FJsonValue>> SectorArr;
	for (const FIntRect& Sec : Layout.SectorBounds)
	{
		TSharedRef<FJsonObject> SObj = MakeShared<FJsonObject>();
		SObj->SetNumberField(TEXT("minX"), Sec.Min.X);
		SObj->SetNumberField(TEXT("minY"), Sec.Min.Y);
		SObj->SetNumberField(TEXT("maxX"), Sec.Max.X);
		SObj->SetNumberField(TEXT("maxY"), Sec.Max.Y);
		SectorArr.Add(MakeShared<FJsonValueObject>(SObj));
	}
	RootObj->SetArrayField(TEXT("sectorBounds"), SectorArr);

	TArray<TSharedPtr<FJsonValue>> AsciiRows;
	for (int32 Y = 0; Y < Layout.GridSize; ++Y)
	{
		FString RowStr;
		RowStr.Reserve(Layout.GridSize);
		for (int32 X = 0; X < Layout.GridSize; ++X)
		{
			switch (Layout.GetCell(X, Y))
			{
			case EDungeonForgeCellType::Solid:         RowStr.AppendChar(TEXT('#')); break;
			case EDungeonForgeCellType::BlockedVolume: RowStr.AppendChar(TEXT('X')); break;
			case EDungeonForgeCellType::Start:         RowStr.AppendChar(TEXT('S')); break;
			case EDungeonForgeCellType::Exit:          RowStr.AppendChar(TEXT('E')); break;
			case EDungeonForgeCellType::BossRoom:      RowStr.AppendChar(TEXT('B')); break;
			case EDungeonForgeCellType::BossDoorEnter: RowStr.AppendChar(TEXT('D')); break;
			case EDungeonForgeCellType::BossDoorExit:  RowStr.AppendChar(TEXT('O')); break;
			case EDungeonForgeCellType::LoopBridge:    RowStr.AppendChar(TEXT('+')); break;
			default:                                   RowStr.AppendChar(TEXT('.')); break;
			}
		}
		AsciiRows.Add(MakeShared<FJsonValueString>(RowStr));
	}
	RootObj->SetArrayField(TEXT("asciiGrid"), AsciiRows);

	FString OutputJson;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputJson);
	FJsonSerializer::Serialize(RootObj, Writer);
	return OutputJson;
}
