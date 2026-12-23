#include "DungeonForgeVisualizer.h"
#include "DungeonForgeActor.h"
#include "SceneManagement.h"

void FDungeonForgeVisualizer::DrawVisualization(
	const UActorComponent* Component,
	const FSceneView* View,
	FPrimitiveDrawInterface* PDI)
{
	const UDungeonVisualizerComponent* VisComp = Cast<UDungeonVisualizerComponent>(Component);
	const ADungeonForgeActor* Actor = VisComp ? Cast<ADungeonForgeActor>(VisComp->GetOwner()) : nullptr;
	if (!Actor || !Actor->bShow3DGraphOverlay || !PDI)
	{
		return;
	}

	const FDungeonLayoutData& Layout = Actor->CachedLayout;
	if (Layout.GridSize <= 0)
	{
		return;
	}

	const float T = Actor->TileSize;
	const float ZOverlay = Actor->WallHeight + 25.0f;
	const FTransform& ActorXform = Actor->GetActorTransform();
	auto ToWorld = [&](float LocalX, float LocalY, float LocalZ) -> FVector
	{
		return ActorXform.TransformPosition(FVector(LocalX, LocalY, LocalZ));
	};

	// 1. Outer Grid Perimeter
	const float Extent = Layout.GridSize * T;
	const FLinearColor GridColor(0.25f, 0.55f, 0.90f);
	const FVector P00 = ToWorld(0.0f,   0.0f,   ZOverlay);
	const FVector P10 = ToWorld(Extent, 0.0f,   ZOverlay);
	const FVector P11 = ToWorld(Extent, Extent, ZOverlay);
	const FVector P01 = ToWorld(0.0f,   Extent, ZOverlay);
	PDI->DrawLine(P00, P10, GridColor, SDPG_Foreground, 3.0f);
	PDI->DrawLine(P10, P11, GridColor, SDPG_Foreground, 3.0f);
	PDI->DrawLine(P11, P01, GridColor, SDPG_Foreground, 3.0f);
	PDI->DrawLine(P01, P00, GridColor, SDPG_Foreground, 3.0f);

	// 2. Boss Arena Bounds
	const FLinearColor BossColor(1.0f, 0.35f, 0.15f);
	for (const FDungeonRoomBounds& Room : Layout.Rooms)
	{
		const float MinX = Room.OriginX * T;
		const float MinY = Room.OriginY * T;
		const float MaxX = (Room.OriginX + Room.Width) * T;
		const float MaxY = (Room.OriginY + Room.Height) * T;

		const FVector A = ToWorld(MinX, MinY, ZOverlay + 10.0f);
		const FVector B = ToWorld(MaxX, MinY, ZOverlay + 10.0f);
		const FVector C = ToWorld(MaxX, MaxY, ZOverlay + 10.0f);
		const FVector D = ToWorld(MinX, MaxY, ZOverlay + 10.0f);

		PDI->DrawLine(A, B, BossColor, SDPG_Foreground, 4.0f);
		PDI->DrawLine(B, C, BossColor, SDPG_Foreground, 4.0f);
		PDI->DrawLine(C, D, BossColor, SDPG_Foreground, 4.0f);
		PDI->DrawLine(D, A, BossColor, SDPG_Foreground, 4.0f);
	}

	// 3. 3D Override Volume Blocked Tiles (Crosshatched Red)
	const FLinearColor BlockedColor(0.90f, 0.15f, 0.25f);
	for (int32 X = 0; X < Layout.GridSize; ++X)
	{
		for (int32 Y = 0; Y < Layout.GridSize; ++Y)
		{
			if (Layout.GetCell(X, Y) == EDungeonForgeCellType::BlockedVolume)
			{
				const float Pad = T * 0.15f;
				const FVector A = ToWorld(X * T + Pad, Y * T + Pad, ZOverlay + 12.0f);
				const FVector B = ToWorld((X + 1) * T - Pad, Y * T + Pad, ZOverlay + 12.0f);
				const FVector C = ToWorld((X + 1) * T - Pad, (Y + 1) * T - Pad, ZOverlay + 12.0f);
				const FVector D = ToWorld(X * T + Pad, (Y + 1) * T - Pad, ZOverlay + 12.0f);

				PDI->DrawLine(A, B, BlockedColor, SDPG_Foreground, 2.5f);
				PDI->DrawLine(B, C, BlockedColor, SDPG_Foreground, 2.5f);
				PDI->DrawLine(C, D, BlockedColor, SDPG_Foreground, 2.5f);
				PDI->DrawLine(D, A, BlockedColor, SDPG_Foreground, 2.5f);
				PDI->DrawLine(A, C, BlockedColor, SDPG_Foreground, 2.0f);
				PDI->DrawLine(B, D, BlockedColor, SDPG_Foreground, 2.0f);
			}
		}
	}

	// 4. Critical Spine Chokepoint Beacons (Tarjan Mandatory Bottlenecks in Amber)
	const FLinearColor ChokepointColor(1.0f, 0.72f, 0.10f);
	for (const FIntPoint& CP : Layout.CriticalChokepoints)
	{
		const FVector BaseW = Actor->GridToWorldCenter(CP.X, CP.Y, ZOverlay);
		const FVector TopW  = Actor->GridToWorldCenter(CP.X, CP.Y, ZOverlay + 160.0f);
		PDI->DrawLine(BaseW, TopW, ChokepointColor, SDPG_Foreground, 3.5f);
	}

	// 5. Loop Bridges (Magenta)
	const FLinearColor LoopColor(0.95f, 0.30f, 0.85f);
	for (const FDungeonGraphEdge& Edge : Layout.GraphEdges)
	{
		if (Edge.Kind == EDungeonEdgeKind::LoopBridge)
		{
			const FVector FromW = Actor->GridToWorldCenter(Edge.From.X, Edge.From.Y, ZOverlay);
			const FVector ToW   = Actor->GridToWorldCenter(Edge.To.X,   Edge.To.Y,   ZOverlay);
			PDI->DrawLine(FromW, ToW, LoopColor, SDPG_Foreground, 3.0f);
		}
	}

	// 6. BFS Shortest Verified Path (Start -> Exit in Bright Cyan)
	if (Actor->bShowShortestPathOverlay && Layout.ShortestPathCells.Num() >= 2)
	{
		const FLinearColor PathColor(0.15f, 0.95f, 1.0f);
		for (int32 i = 0; i < Layout.ShortestPathCells.Num() - 1; ++i)
		{
			const FIntPoint& A = Layout.ShortestPathCells[i];
			const FIntPoint& B = Layout.ShortestPathCells[i + 1];
			PDI->DrawLine(
				Actor->GridToWorldCenter(A.X, A.Y, ZOverlay + 18.0f),
				Actor->GridToWorldCenter(B.X, B.Y, ZOverlay + 18.0f),
				PathColor, SDPG_Foreground, 3.5f);
		}
	}
}
