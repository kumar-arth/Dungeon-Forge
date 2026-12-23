#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "DungeonForgeTypes.h"

class ADungeonForgeActor;
class UDungeonThemeDataAsset;
class UStaticMesh;
class USkeletalMesh;

/**
 * Clean read-only Slate 2D Previewer & Graph Analytics Minimap.
 * Supports three visualization modes: Structural Layout, BFS Pacing Heatmap,
 * and Tarjan Chokepoints & Loops — plus hover cell inspection.
 */
class SDungeonPreviewCanvas : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SDungeonPreviewCanvas) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetPreviewData(
		const FDungeonLayoutData& InLayout,
		EDungeonPreviewViewMode InViewMode,
		bool bInShowShortestPath,
		bool bInShowGraphEdges);

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(400.0f, 400.0f); }

private:
	FDungeonLayoutData Layout;
	EDungeonPreviewViewMode ViewMode = EDungeonPreviewViewMode::Layout;
	bool bShowShortestPath = true;
	bool bShowGraphEdges = false;
	mutable FIntPoint HoveredCell = FIntPoint(-1, -1);

	bool ScreenPosToGridCell(const FGeometry& MyGeometry, const FVector2D& ScreenSpacePos, FIntPoint& OutCell) const;
	FLinearColor GetStructuralColor(EDungeonForgeCellType Type) const;
	FLinearColor GetHeatmapColor(int32 X, int32 Y) const;
};

/**
 * Main Dockable Studio Tab ("Tools -> DungeonForge Studio" or Toolbar).
 */
class SDungeonForgeTab : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SDungeonForgeTab) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TWeakObjectPtr<ADungeonForgeActor> ActiveActor;
	FDungeonLayoutData LivePreviewLayout;

	TSharedPtr<SDungeonPreviewCanvas> PreviewCanvas;

	int32 PreviewGridSize = 25;
	float PreviewTileSize = 400.0f;
	float PreviewWallHeight = 400.0f;
	int32 PreviewSeed = 133742;
	float PreviewTurnBias = 0.80f;
	int32 PreviewMaxStraightRun = 2;
	float PreviewLoopProb = 0.12f;
	bool bPreviewSpawnCeiling = true;
	bool bPreviewBossMode = false;
	int32 PreviewBossCount = 1;

	// Pre-build Custom Theme, Mesh Overrides & Optional Boss Meshes
	TSoftObjectPtr<UDungeonThemeDataAsset> PreviewThemeAsset;
	TSoftObjectPtr<UStaticMesh> PreviewFloorMesh;
	TSoftObjectPtr<UStaticMesh> PreviewCeilingMesh;
	TSoftObjectPtr<UStaticMesh> PreviewWallMesh;
	TSoftObjectPtr<UStaticMesh> PreviewCornerPillarMesh;
	TSoftObjectPtr<UStaticMesh> PreviewDoorwayMesh;
	bool bPreviewUseBasicShapesFallback = true;
	TSoftObjectPtr<UStaticMesh> PreviewBossStaticMesh;
	TSoftObjectPtr<USkeletalMesh> PreviewBossSkeletalMesh;

	EDungeonPreviewViewMode ViewMode = EDungeonPreviewViewMode::Layout;
	bool bShowShortestPath = true;
	bool bShowGraphOverlay = false;

	ADungeonForgeActor* FindOrRefreshActiveActor();
	void SyncFromActor();
	void ApplySettingsToActor(ADungeonForgeActor* Act);
	void Refresh2DPreviewOnly();

	// Button Handlers
	FReply OnSpawnActorClicked();
	FReply OnSyncFromActorClicked();
	FReply OnSpawnOverrideVolumeClicked();
	FReply OnRoll2DSeedClicked();
	FReply OnBuild3DClicked();
	FReply OnClear3DClicked();
	FReply OnBakeActorsClicked();
	FReply OnDetachActorsClicked();
	FReply OnExportJsonClicked();

	FText GetTargetActorStatusText() const;
	FText GetTelemetrySummaryText() const;
	FText GetModeBadgeText() const;
	FText GetLegendText() const;
};
