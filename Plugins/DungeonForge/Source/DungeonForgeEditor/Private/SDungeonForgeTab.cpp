#include "SDungeonForgeTab.h"
#include "DungeonForgeActor.h"
#include "DungeonOverrideVolume.h"
#include "DungeonLayoutSolver.h"
#include "DungeonThemeDataAsset.h"

#include "ActorFactories/ActorFactory.h"
#include "Builders/CubeBuilder.h"
#include "DesktopPlatformModule.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "IDesktopPlatform.h"
#include "Misc/FileHelper.h"
#include "PropertyCustomizationHelpers.h"
#include "Rendering/DrawElements.h"
#include "ScopedTransaction.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DungeonForgeTab"

static constexpr int32 MaxStudioBossRooms = 30;

// =============================================================================
// SDungeonPreviewCanvas
// =============================================================================

void SDungeonPreviewCanvas::Construct(const FArguments& InArgs)
{
}

void SDungeonPreviewCanvas::SetPreviewData(
	const FDungeonLayoutData& InLayout,
	EDungeonPreviewViewMode InViewMode,
	bool bInShowShortestPath,
	bool bInShowGraphEdges)
{
	Layout = InLayout;
	ViewMode = InViewMode;
	bShowShortestPath = bInShowShortestPath;
	bShowGraphEdges = bInShowGraphEdges;
}

bool SDungeonPreviewCanvas::ScreenPosToGridCell(
	const FGeometry& MyGeometry,
	const FVector2D& ScreenSpacePos,
	FIntPoint& OutCell) const
{
	const int32 N = Layout.GridSize;
	if (N <= 0) return false;

	const FVector2D LocalPos = MyGeometry.AbsoluteToLocal(ScreenSpacePos);
	const FVector2D Size = MyGeometry.GetLocalSize();
	const float Padding = 12.0f;
	const float CanvasDim = FMath::Max(16.0f, FMath::Min(Size.X, Size.Y) - Padding * 2.0f);
	const float CellSize = CanvasDim / static_cast<float>(N);
	const FVector2D Origin((Size.X - CanvasDim) * 0.5f, (Size.Y - CanvasDim) * 0.5f);

	const int32 GX = FMath::FloorToInt((LocalPos.X - Origin.X) / CellSize);
	const int32 RawY = FMath::FloorToInt((LocalPos.Y - Origin.Y) / CellSize);
	const int32 GY = (N - 1) - RawY;

	if (Layout.IsValidCell(GX, GY))
	{
		OutCell = FIntPoint(GX, GY);
		return true;
	}
	return false;
}

FLinearColor SDungeonPreviewCanvas::GetStructuralColor(EDungeonForgeCellType Type) const
{
	switch (Type)
	{
	case EDungeonForgeCellType::Solid:         return FLinearColor(0.06f, 0.07f, 0.09f, 1.0f);
	case EDungeonForgeCellType::BlockedVolume: return FLinearColor(0.32f, 0.06f, 0.10f, 1.0f);
	case EDungeonForgeCellType::Corridor:      return FLinearColor(0.24f, 0.28f, 0.34f, 1.0f);
	case EDungeonForgeCellType::Start:         return FLinearColor(0.15f, 0.88f, 0.32f, 1.0f);
	case EDungeonForgeCellType::Exit:          return FLinearColor(0.98f, 0.80f, 0.15f, 1.0f);
	case EDungeonForgeCellType::BossRoom:      return FLinearColor(0.55f, 0.16f, 0.18f, 1.0f);
	case EDungeonForgeCellType::BossDoorEnter: return FLinearColor(0.95f, 0.45f, 0.15f, 1.0f);
	case EDungeonForgeCellType::BossDoorExit:  return FLinearColor(0.95f, 0.65f, 0.20f, 1.0f);
	case EDungeonForgeCellType::LoopBridge:    return FLinearColor(0.50f, 0.30f, 0.65f, 1.0f);
	default:                                   return FLinearColor::Black;
	}
}

FLinearColor SDungeonPreviewCanvas::GetHeatmapColor(int32 X, int32 Y) const
{
	const EDungeonForgeCellType Type = Layout.GetCell(X, Y);
	if (Type == EDungeonForgeCellType::BlockedVolume)
	{
		return FLinearColor(0.22f, 0.04f, 0.06f, 1.0f);
	}
	if (!Layout.IsWalkable(X, Y))
	{
		return FLinearColor(0.05f, 0.055f, 0.07f, 1.0f);
	}
	if (Type == EDungeonForgeCellType::Start) return FLinearColor(0.15f, 0.90f, 0.35f, 1.0f);
	if (Type == EDungeonForgeCellType::Exit)  return FLinearColor(1.0f, 0.85f, 0.15f, 1.0f);

	const int32 Dist = Layout.GetDistanceFromStart(X, Y);
	if (Dist < 0)
	{
		return FLinearColor(0.90f, 0.10f, 0.45f, 1.0f);
	}

	const float T = FMath::Clamp(static_cast<float>(Dist) / FMath::Max(1, Layout.MaxDistanceFromStart), 0.0f, 1.0f);
	if (T < 0.33f)
	{
		return FMath::Lerp(FLinearColor(0.12f, 0.32f, 0.85f), FLinearColor(0.12f, 0.78f, 0.72f), T / 0.33f);
	}
	if (T < 0.66f)
	{
		return FMath::Lerp(FLinearColor(0.12f, 0.78f, 0.72f), FLinearColor(0.96f, 0.76f, 0.18f), (T - 0.33f) / 0.33f);
	}
	return FMath::Lerp(FLinearColor(0.96f, 0.76f, 0.18f), FLinearColor(0.92f, 0.16f, 0.18f), (T - 0.66f) / 0.34f);
}

int32 SDungeonPreviewCanvas::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const FSlateBrush* WhiteBrush = FAppStyle::GetBrush("WhiteBrush");
	const FVector2D Size = AllottedGeometry.GetLocalSize();

	FSlateDrawElement::MakeBox(
		OutDrawElements, LayerId,
		AllottedGeometry.ToPaintGeometry(),
		WhiteBrush, ESlateDrawEffect::None,
		FLinearColor(0.03f, 0.035f, 0.045f, 1.0f));

	const int32 N = Layout.GridSize;
	if (N <= 0 || Size.X < 10.0f || Size.Y < 10.0f)
	{
		return LayerId + 1;
	}

	const float Padding = 12.0f;
	const float CanvasDim = FMath::Max(16.0f, FMath::Min(Size.X, Size.Y) - Padding * 2.0f);
	const float CellSize = CanvasDim / static_cast<float>(N);
	const FVector2D Origin((Size.X - CanvasDim) * 0.5f, (Size.Y - CanvasDim) * 0.5f);

	for (int32 X = 0; X < N; ++X)
	{
		for (int32 Y = 0; Y < N; ++Y)
		{
			const FIntPoint Coord(X, Y);
			const EDungeonForgeCellType Type = Layout.GetCell(X, Y);
			FLinearColor Color = FLinearColor::Black;

			if (ViewMode == EDungeonPreviewViewMode::PacingHeatmap)
			{
				Color = GetHeatmapColor(X, Y);
			}
			else if (ViewMode == EDungeonPreviewViewMode::Chokepoints)
			{
				if (Type == EDungeonForgeCellType::Start || Type == EDungeonForgeCellType::Exit)
				{
					Color = GetStructuralColor(Type);
				}
				else if (Layout.CriticalChokepoints.Contains(Coord))
				{
					Color = FLinearColor(1.0f, 0.55f, 0.08f, 1.0f);
				}
				else if (Layout.ArticulationCells.Contains(Coord))
				{
					Color = FLinearColor(0.75f, 0.58f, 0.22f, 1.0f);
				}
				else if (Type == EDungeonForgeCellType::LoopBridge)
				{
					Color = FLinearColor(0.85f, 0.25f, 0.88f, 1.0f);
				}
				else
				{
					Color = GetStructuralColor(Type);
				}
			}
			else
			{
				Color = GetStructuralColor(Type);
			}

			if (HoveredCell == Coord)
			{
				Color = FMath::Lerp(Color, FLinearColor::White, 0.35f);
			}

			const float DrawX = Origin.X + X * CellSize;
			const float DrawY = Origin.Y + (N - 1 - Y) * CellSize;
			const float Gap = (CellSize > 5.0f) ? 0.5f : 0.0f;

			FSlateDrawElement::MakeBox(
				OutDrawElements, LayerId + 1,
				AllottedGeometry.ToPaintGeometry(
					FVector2D(CellSize - Gap, CellSize - Gap),
					FSlateLayoutTransform(FVector2D(DrawX, DrawY))),
				WhiteBrush, ESlateDrawEffect::None, Color);
		}
	}

	auto CellCenter2D = [&](const FIntPoint& C) -> FVector2D
	{
		return FVector2D(
			Origin.X + (C.X + 0.5f) * CellSize,
			Origin.Y + (N - 1 - C.Y + 0.5f) * CellSize);
	};

	if (bShowGraphEdges)
	{
		for (const FDungeonGraphEdge& Edge : Layout.GraphEdges)
		{
			TArray<FVector2D> Pts = { CellCenter2D(Edge.From), CellCenter2D(Edge.To) };
			FLinearColor LineCol = FLinearColor(0.65f, 0.65f, 0.70f, 0.35f);
			float Thickness = 1.2f;

			if (Edge.Kind == EDungeonEdgeKind::LoopBridge)
			{
				LineCol = FLinearColor(0.95f, 0.30f, 0.85f, 0.95f);
				Thickness = 2.2f;
			}
			else if (Edge.Kind == EDungeonEdgeKind::BFSStitch)
			{
				LineCol = FLinearColor(1.0f, 0.75f, 0.25f, 0.85f);
				Thickness = 2.0f;
			}

			FSlateDrawElement::MakeLines(
				OutDrawElements, LayerId + 2,
				AllottedGeometry.ToPaintGeometry(),
				Pts, ESlateDrawEffect::None, LineCol, true, Thickness);
		}
	}

	if (bShowShortestPath && Layout.ShortestPathCells.Num() >= 2)
	{
		TArray<FVector2D> PathPts;
		PathPts.Reserve(Layout.ShortestPathCells.Num());
		for (const FIntPoint& P : Layout.ShortestPathCells)
		{
			PathPts.Add(CellCenter2D(P));
		}

		FSlateDrawElement::MakeLines(
			OutDrawElements, LayerId + 3,
			AllottedGeometry.ToPaintGeometry(),
			PathPts, ESlateDrawEffect::None,
			FLinearColor(0.15f, 0.95f, 1.0f, 0.95f), true, 2.5f);
	}

	return LayerId + 4;
}

FReply SDungeonPreviewCanvas::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	FIntPoint HitCell;
	if (ScreenPosToGridCell(MyGeometry, MouseEvent.GetScreenSpacePosition(), HitCell))
	{
		HoveredCell = HitCell;
		const int32 Dist = Layout.GetDistanceFromStart(HitCell.X, HitCell.Y);
		const bool bCrit = Layout.CriticalChokepoints.Contains(HitCell);
		SetToolTipText(FText::FromString(FString::Printf(
			TEXT("Cell (%d, %d) | %s | BFS Dist: %d%s"),
			HitCell.X, HitCell.Y,
			*FDungeonLayoutSolver::CellTypeToString(Layout.GetCell(HitCell.X, HitCell.Y)),
			Dist,
			bCrit ? TEXT(" [CRITICAL CHOKEPOINT]") : TEXT(""))));
	}
	else
	{
		HoveredCell = FIntPoint(-1, -1);
	}
	return FReply::Handled();
}

void SDungeonPreviewCanvas::OnMouseLeave(const FPointerEvent& MouseEvent)
{
	HoveredCell = FIntPoint(-1, -1);
}

// =============================================================================
// SDungeonForgeTab
// =============================================================================

void SDungeonForgeTab::Construct(const FArguments& InArgs)
{
	FindOrRefreshActiveActor();
	SyncFromActor();
	Refresh2DPreviewOnly();

	auto MakeViewModeButton = [this](const FText& Label, EDungeonPreviewViewMode Mode) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.HAlign(HAlign_Center)
			.ButtonColorAndOpacity_Lambda([this, Mode]()
			{
				return (ViewMode == Mode)
					? FLinearColor(0.92f, 0.58f, 0.18f, 1.0f)
					: FLinearColor(0.16f, 0.18f, 0.22f, 1.0f);
			})
			.OnClicked_Lambda([this, Mode]()
			{
				ViewMode = Mode;
				if (PreviewCanvas.IsValid())
				{
					PreviewCanvas->SetPreviewData(LivePreviewLayout, ViewMode, bShowShortestPath, bShowGraphOverlay);
					PreviewCanvas->Invalidate(EInvalidateWidgetReason::Paint);
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
			];
	};

	auto MakeAssetPickerRow = [](
		const FText& Label,
		const UClass* AllowedClass,
		TFunction<FString()> GetPathFn,
		TFunction<void(const FAssetData&)> OnChangedFn) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(0.38f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(Label)
			]
			+ SHorizontalBox::Slot().FillWidth(0.62f)
			[
				SNew(SObjectPropertyEntryBox)
				.AllowedClass(AllowedClass)
				.AllowClear(true)
				.DisplayUseSelected(true)
				.DisplayBrowse(true)
				.DisplayThumbnail(false)
				.DisplayCompactSize(true)
				.ObjectPath_Lambda([GetPathFn]() { return GetPathFn(); })
				.OnObjectChanged_Lambda([OnChangedFn](const FAssetData& AssetData) { OnChangedFn(AssetData); })
			];
	};

	ChildSlot
	[
		SNew(SSplitter)
		.Orientation(Orient_Horizontal)

		// LEFT: Controls, Analytics & Telemetry
		+ SSplitter::Slot()
		.Value(0.45f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			.Padding(10.0f)
			[
				SNew(SVerticalBox)

				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("StudioTitle", "DungeonForge Studio"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
					.ColorAndOpacity(FLinearColor(0.35f, 0.85f, 1.0f))
				]

				// Target Actor + Override Volume Row
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(SBorder)
					.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
					.Padding(8.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 3)
						[
							SNew(STextBlock)
							.Text(this, &SDungeonForgeTab::GetTargetActorStatusText)
							.AutoWrapText(true)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
						[
							SNew(STextBlock)
							.Text(this, &SDungeonForgeTab::GetModeBadgeText)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FLinearColor(0.95f, 0.78f, 0.25f))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
							[
								SNew(SButton)
								.HAlign(HAlign_Center)
								.Text(LOCTEXT("SpawnActorBtn", "Find / Spawn"))
								.OnClicked(this, &SDungeonForgeTab::OnSpawnActorClicked)
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
							[
								SNew(SButton)
								.HAlign(HAlign_Center)
								.Text(LOCTEXT("SyncActorBtn", "Sync from Actor"))
								.ToolTipText(LOCTEXT("SyncActorTip", "Pull latest properties from the active ADungeonForgeActor Details panel"))
								.OnClicked(this, &SDungeonForgeTab::OnSyncFromActorClicked)
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f)
							[
								SNew(SButton)
								.HAlign(HAlign_Center)
								.Text(LOCTEXT("SpawnVolBtn", "+ Override Volume"))
								.ToolTipText(LOCTEXT("SpawnVolTip", "Spawn a 3D ADungeonOverrideVolume to preserve manual areas or block carving"))
								.OnClicked(this, &SDungeonForgeTab::OnSpawnOverrideVolumeClicked)
							]
						]
					]
				]

				// Parameters Card
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(SBorder)
					.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
					.Padding(8.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)
							[ SNew(STextBlock).Text(LOCTEXT("LblSeed", "Seed")) ]
							+ SHorizontalBox::Slot().FillWidth(0.55f)
							[
								SNew(SSpinBox<int32>)
								.MinValue(1).MaxValue(9999999)
								.Value_Lambda([this]() { return PreviewSeed; })
								.OnValueChanged_Lambda([this](int32 Val)
								{
									PreviewSeed = Val;
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										Act->Modify();
										Act->Seed = Val;
									}
									Refresh2DPreviewOnly();
								})
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)
							[ SNew(STextBlock).Text(LOCTEXT("LblGrid", "Grid Size (Tiles)")) ]
							+ SHorizontalBox::Slot().FillWidth(0.55f)
							[
								SNew(SSpinBox<int32>)
								.MinValue(5).MaxValue(99)
								.Value_Lambda([this]() { return PreviewGridSize; })
								.OnValueChanged_Lambda([this](int32 Val)
								{
									PreviewGridSize = Val;
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										Act->Modify();
										Act->GridSize = Val;
									}
									Refresh2DPreviewOnly();
								})
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)
							[ SNew(STextBlock).Text(LOCTEXT("LblTileSize", "Tile Size (cm)")) ]
							+ SHorizontalBox::Slot().FillWidth(0.55f)
							[
								SNew(SSpinBox<float>)
								.MinValue(100.0f).MaxValue(2000.0f).Delta(25.0f)
								.Value_Lambda([this]() { return PreviewTileSize; })
								.OnValueChanged_Lambda([this](float Val)
								{
									PreviewTileSize = Val;
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										Act->Modify();
										Act->TileSize = Val;
									}
									Refresh2DPreviewOnly();
								})
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)
							[ SNew(STextBlock).Text(LOCTEXT("LblWallHeight", "Wall Height (cm)")) ]
							+ SHorizontalBox::Slot().FillWidth(0.55f)
							[
								SNew(SSpinBox<float>)
								.MinValue(100.0f).MaxValue(2000.0f).Delta(25.0f)
								.Value_Lambda([this]() { return PreviewWallHeight; })
								.OnValueChanged_Lambda([this](float Val)
								{
									PreviewWallHeight = Val;
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										Act->Modify();
										Act->WallHeight = Val;
									}
									Refresh2DPreviewOnly();
								})
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)
							[ SNew(STextBlock).Text(LOCTEXT("LblMaxStraight", "Max Straight Run")) ]
							+ SHorizontalBox::Slot().FillWidth(0.55f)
							[
								SNew(SSpinBox<int32>)
								.MinValue(0).MaxValue(8)
								.Value_Lambda([this]() { return PreviewMaxStraightRun; })
								.OnValueChanged_Lambda([this](int32 Val)
								{
									PreviewMaxStraightRun = Val;
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										Act->Modify();
										Act->MaxStraightRun = Val;
									}
									Refresh2DPreviewOnly();
								})
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)
							[ SNew(STextBlock).Text(LOCTEXT("LblTurn", "Turn Bias")) ]
							+ SHorizontalBox::Slot().FillWidth(0.55f)
							[
								SNew(SSpinBox<float>)
								.MinValue(0.0f).MaxValue(1.0f).Delta(0.05f)
								.Value_Lambda([this]() { return PreviewTurnBias; })
								.OnValueChanged_Lambda([this](float Val)
								{
									PreviewTurnBias = Val;
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										Act->Modify();
										Act->TurnBias = Val;
									}
									Refresh2DPreviewOnly();
								})
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)
							[ SNew(STextBlock).Text(LOCTEXT("LblLoops", "Loop Ratio")) ]
							+ SHorizontalBox::Slot().FillWidth(0.55f)
							[
								SNew(SSpinBox<float>)
								.MinValue(0.0f).MaxValue(0.5f).Delta(0.02f)
								.Value_Lambda([this]() { return PreviewLoopProb; })
								.OnValueChanged_Lambda([this](float Val)
								{
									PreviewLoopProb = Val;
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										Act->Modify();
										Act->LoopProbability = Val;
									}
									Refresh2DPreviewOnly();
								})
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 2)
						[
							SNew(SCheckBox)
							.IsChecked_Lambda([this]()
							{
								return bPreviewSpawnCeiling ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
							})
							.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState)
							{
								bPreviewSpawnCeiling = (NewState == ECheckBoxState::Checked);
								if (ADungeonForgeActor* Act = ActiveActor.Get())
								{
									const FScopedTransaction Tx(LOCTEXT("TxCeiling", "Toggle DungeonForge Ceiling"));
									Act->Modify();
									Act->bSpawnCeiling = bPreviewSpawnCeiling;
								}
							})
							[
								SNew(STextBlock).Text(LOCTEXT("SpawnCeilingChk", "Spawn Ceiling / Roof"))
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							SNew(SCheckBox)
							.IsChecked_Lambda([this]()
							{
								return bPreviewBossMode ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
							})
							.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState)
							{
								bPreviewBossMode = (NewState == ECheckBoxState::Checked);
								if (ADungeonForgeActor* Act = ActiveActor.Get())
								{
									const FScopedTransaction Tx(LOCTEXT("TxBossMode", "Toggle DungeonForge Boss Mode"));
									ApplySettingsToActor(Act);
								}
								Refresh2DPreviewOnly();
							})
							[
								SNew(STextBlock).Text(LOCTEXT("BossModeChk", "Enable Optional Boss Rooms (Off = Pure Maze)"))
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(14, 4, 0, 0)
						[
							SNew(SVerticalBox)
							.Visibility_Lambda([this]() { return bPreviewBossMode ? EVisibility::Visible : EVisibility::Collapsed; })
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(0.38f).VAlign(VAlign_Center)
								[ SNew(STextBlock).Text(LOCTEXT("LblBossCount", "Boss Room Count")) ]
								+ SHorizontalBox::Slot().FillWidth(0.62f)
								[
									SNew(SSpinBox<int32>)
									.MinValue(1).MaxValue(MaxStudioBossRooms)
									.Value_Lambda([this]() { return PreviewBossCount; })
									.OnValueChanged_Lambda([this](int32 Val)
									{
										PreviewBossCount = FMath::Clamp(Val, 1, MaxStudioBossRooms);
										if (ADungeonForgeActor* Act = ActiveActor.Get())
										{
											ApplySettingsToActor(Act);
										}
										Refresh2DPreviewOnly();
									})
								]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
							[
								MakeAssetPickerRow(
									LOCTEXT("LblBossStatic", "Boss Static Mesh"),
									UStaticMesh::StaticClass(),
									[this]() { return PreviewBossStaticMesh.ToSoftObjectPath().ToString(); },
									[this](const FAssetData& Data)
									{
										PreviewBossStaticMesh = TSoftObjectPtr<UStaticMesh>(Data.GetSoftObjectPath());
										if (ADungeonForgeActor* Act = ActiveActor.Get())
										{
											if (Act->BossRooms.Num() > 0)
											{
												const FScopedTransaction Tx(LOCTEXT("TxBossStatic", "Set Boss Static Mesh"));
												Act->Modify();
												Act->BossRooms[0].BossStaticMesh = PreviewBossStaticMesh;
											}
										}
									})
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
							[
								MakeAssetPickerRow(
									LOCTEXT("LblBossSkel", "Boss Skeletal Mesh"),
									USkeletalMesh::StaticClass(),
									[this]() { return PreviewBossSkeletalMesh.ToSoftObjectPath().ToString(); },
									[this](const FAssetData& Data)
									{
										PreviewBossSkeletalMesh = TSoftObjectPtr<USkeletalMesh>(Data.GetSoftObjectPath());
										if (ADungeonForgeActor* Act = ActiveActor.Get())
										{
											if (Act->BossRooms.Num() > 0)
											{
												const FScopedTransaction Tx(LOCTEXT("TxBossSkel", "Set Boss Skeletal Mesh"));
												Act->Modify();
												Act->BossRooms[0].BossSkeletalMesh = PreviewBossSkeletalMesh;
											}
										}
									})
							]
						]
					]
				]

				// Pre-Build Theme & Custom User Meshes Card
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(SBorder)
					.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
					.Padding(8.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[
							SNew(STextBlock)
							.Text(LOCTEXT("CustomMeshesHdr", "THEME & CUSTOM MESHES (PRE-BUILD)"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FLinearColor(0.35f, 0.85f, 1.0f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							MakeAssetPickerRow(
								LOCTEXT("LblTheme", "Theme DataAsset"),
								UDungeonThemeDataAsset::StaticClass(),
								[this]() { return PreviewThemeAsset.ToSoftObjectPath().ToString(); },
								[this](const FAssetData& Data)
								{
									PreviewThemeAsset = TSoftObjectPtr<UDungeonThemeDataAsset>(Data.GetSoftObjectPath());
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										const FScopedTransaction Tx(LOCTEXT("TxTheme", "Set DungeonForge Theme"));
										Act->Modify();
										Act->ThemeAsset = PreviewThemeAsset.IsNull() ? nullptr : PreviewThemeAsset.LoadSynchronous();
									}
								})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							MakeAssetPickerRow(
								LOCTEXT("LblFloor", "Floor Mesh"),
								UStaticMesh::StaticClass(),
								[this]() { return PreviewFloorMesh.ToSoftObjectPath().ToString(); },
								[this](const FAssetData& Data)
								{
									PreviewFloorMesh = TSoftObjectPtr<UStaticMesh>(Data.GetSoftObjectPath());
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										const FScopedTransaction Tx(LOCTEXT("TxFloorMesh", "Set DungeonForge Floor Mesh"));
										Act->Modify();
										Act->FloorOverride.Mesh = PreviewFloorMesh;
									}
								})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							MakeAssetPickerRow(
								LOCTEXT("LblWall", "Wall Mesh"),
								UStaticMesh::StaticClass(),
								[this]() { return PreviewWallMesh.ToSoftObjectPath().ToString(); },
								[this](const FAssetData& Data)
								{
									PreviewWallMesh = TSoftObjectPtr<UStaticMesh>(Data.GetSoftObjectPath());
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										const FScopedTransaction Tx(LOCTEXT("TxWallMesh", "Set DungeonForge Wall Mesh"));
										Act->Modify();
										Act->WallOverride.Mesh = PreviewWallMesh;
									}
								})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							MakeAssetPickerRow(
								LOCTEXT("LblCeiling", "Ceiling Mesh"),
								UStaticMesh::StaticClass(),
								[this]() { return PreviewCeilingMesh.ToSoftObjectPath().ToString(); },
								[this](const FAssetData& Data)
								{
									PreviewCeilingMesh = TSoftObjectPtr<UStaticMesh>(Data.GetSoftObjectPath());
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										const FScopedTransaction Tx(LOCTEXT("TxCeilingMesh", "Set DungeonForge Ceiling Mesh"));
										Act->Modify();
										Act->CeilingOverride.Mesh = PreviewCeilingMesh;
									}
								})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							MakeAssetPickerRow(
								LOCTEXT("LblPillar", "Pillar Mesh"),
								UStaticMesh::StaticClass(),
								[this]() { return PreviewCornerPillarMesh.ToSoftObjectPath().ToString(); },
								[this](const FAssetData& Data)
								{
									PreviewCornerPillarMesh = TSoftObjectPtr<UStaticMesh>(Data.GetSoftObjectPath());
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										const FScopedTransaction Tx(LOCTEXT("TxPillarMesh", "Set DungeonForge Pillar Mesh"));
										Act->Modify();
										Act->CornerPillarOverride.Mesh = PreviewCornerPillarMesh;
									}
								})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							MakeAssetPickerRow(
								LOCTEXT("LblDoorway", "Doorway Mesh"),
								UStaticMesh::StaticClass(),
								[this]() { return PreviewDoorwayMesh.ToSoftObjectPath().ToString(); },
								[this](const FAssetData& Data)
								{
									PreviewDoorwayMesh = TSoftObjectPtr<UStaticMesh>(Data.GetSoftObjectPath());
									if (ADungeonForgeActor* Act = ActiveActor.Get())
									{
										const FScopedTransaction Tx(LOCTEXT("TxDoorMesh", "Set DungeonForge Doorway Mesh"));
										Act->Modify();
										Act->DoorwayOverride.Mesh = PreviewDoorwayMesh;
									}
								})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
						[
							SNew(SCheckBox)
							.IsChecked_Lambda([this]()
							{
								return bPreviewUseBasicShapesFallback ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
							})
							.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState)
							{
								bPreviewUseBasicShapesFallback = (NewState == ECheckBoxState::Checked);
								if (ADungeonForgeActor* Act = ActiveActor.Get())
								{
									const FScopedTransaction Tx(LOCTEXT("TxFallback", "Toggle BasicShapes Fallback"));
									Act->Modify();
									Act->bUseEngineBasicShapesFallback = bPreviewUseBasicShapesFallback;
								}
							})
							[
								SNew(STextBlock).Text(LOCTEXT("FallbackShapesChk", "Use Engine BasicShapes for Empty Slots"))
							]
						]
					]
				]

				// Level Analytics & Visualization Switcher
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(SBorder)
					.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
					.Padding(8.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[
							SNew(STextBlock)
							.Text(LOCTEXT("ViewHdr", "LEVEL ANALYTICS & VISUALIZATION"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FLinearColor(0.96f, 0.72f, 0.20f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(1) [ MakeViewModeButton(LOCTEXT("VM1", "Layout"), EDungeonPreviewViewMode::Layout) ]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(1) [ MakeViewModeButton(LOCTEXT("VM2", "BFS Heatmap"), EDungeonPreviewViewMode::PacingHeatmap) ]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(1) [ MakeViewModeButton(LOCTEXT("VM3", "Chokepoints"), EDungeonPreviewViewMode::Chokepoints) ]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
						[
							SNew(SCheckBox)
							.IsChecked_Lambda([this]() { return bShowShortestPath ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
							.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState)
							{
								bShowShortestPath = (NewState == ECheckBoxState::Checked);
								if (PreviewCanvas.IsValid())
								{
									PreviewCanvas->SetPreviewData(LivePreviewLayout, ViewMode, bShowShortestPath, bShowGraphOverlay);
									PreviewCanvas->Invalidate(EInvalidateWidgetReason::Paint);
								}
							})
							[ SNew(STextBlock).Text(LOCTEXT("PathChk", "Show BFS Start -> Exit Verification Path")) ]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
						[
							SNew(SCheckBox)
							.IsChecked_Lambda([this]() { return bShowGraphOverlay ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
							.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState)
							{
								bShowGraphOverlay = (NewState == ECheckBoxState::Checked);
								if (PreviewCanvas.IsValid())
								{
									PreviewCanvas->SetPreviewData(LivePreviewLayout, ViewMode, bShowShortestPath, bShowGraphOverlay);
									PreviewCanvas->Invalidate(EInvalidateWidgetReason::Paint);
								}
							})
							[ SNew(STextBlock).Text(LOCTEXT("GraphChk", "Show DFS Tree & Loop Bridges Overlay")) ]
						]
					]
				]

				// Actions
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
						[
							SNew(SButton)
							.HAlign(HAlign_Center)
							.Text(LOCTEXT("Roll2DBtn", "Roll 2D Seed (<1ms)"))
							.OnClicked(this, &SDungeonForgeTab::OnRoll2DSeedClicked)
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f)
						[
							SNew(SButton)
							.HAlign(HAlign_Center)
							.Text(LOCTEXT("Build3DBtn", "Build 3D in Level"))
							.OnClicked(this, &SDungeonForgeTab::OnBuild3DClicked)
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
						[ SNew(SButton).HAlign(HAlign_Center).Text(LOCTEXT("Clear3DBtn", "Clear 3D")).OnClicked(this, &SDungeonForgeTab::OnClear3DClicked) ]
						+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
						[ SNew(SButton).HAlign(HAlign_Center).Text(LOCTEXT("Bake3DBtn", "Bake")).OnClicked(this, &SDungeonForgeTab::OnBakeActorsClicked) ]
						+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
						[ SNew(SButton).HAlign(HAlign_Center).Text(LOCTEXT("Detach3DBtn", "Detach")).ToolTipText(LOCTEXT("Detach3DTip", "Detach baked actors and lights so future regenerations never overwrite manual edits")).OnClicked(this, &SDungeonForgeTab::OnDetachActorsClicked) ]
						+ SHorizontalBox::Slot().FillWidth(1.0f)
						[ SNew(SButton).HAlign(HAlign_Center).Text(LOCTEXT("ExportJsonBtn", "Export JSON")).OnClicked(this, &SDungeonForgeTab::OnExportJsonClicked) ]
					]
				]

				// Telemetry Card
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
					.Padding(8.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[
							SNew(STextBlock)
							.Text(LOCTEXT("TelemetryTitle", "LIVE SOLVER & GRAPH ANALYTICS"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FLinearColor(0.35f, 0.85f, 1.0f))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(this, &SDungeonForgeTab::GetTelemetrySummaryText)
							.AutoWrapText(true)
						]
					]
				]
			]
		]

		// RIGHT: 2D Minimap & Graph Analytics Canvas
		+ SSplitter::Slot()
		.Value(0.55f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(8.0f, 6.0f)
			[
				SNew(STextBlock)
				.Text(this, &SDungeonForgeTab::GetLegendText)
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
				.AutoWrapText(true)
			]
			+ SVerticalBox::Slot().FillHeight(1.0f).Padding(6.0f)
			[
				SAssignNew(PreviewCanvas, SDungeonPreviewCanvas)
			]
		]
	];

	if (PreviewCanvas.IsValid())
	{
		PreviewCanvas->SetPreviewData(LivePreviewLayout, ViewMode, bShowShortestPath, bShowGraphOverlay);
	}
}

ADungeonForgeActor* SDungeonForgeTab::FindOrRefreshActiveActor()
{
	if (ActiveActor.IsValid())
	{
		return ActiveActor.Get();
	}

	if (GEditor)
	{
		if (UWorld* EditorWorld = GEditor->GetEditorWorldContext().World())
		{
			for (TActorIterator<ADungeonForgeActor> It(EditorWorld); It; ++It)
			{
				ActiveActor = *It;
				return *It;
			}
		}
	}
	return nullptr;
}

void SDungeonForgeTab::SyncFromActor()
{
	if (ADungeonForgeActor* Act = ActiveActor.Get())
	{
		PreviewGridSize = Act->GridSize;
		PreviewTileSize = Act->TileSize;
		PreviewWallHeight = Act->WallHeight;
		PreviewSeed = Act->Seed;
		PreviewTurnBias = Act->TurnBias;
		PreviewMaxStraightRun = Act->MaxStraightRun;
		PreviewLoopProb = Act->LoopProbability;
		bPreviewSpawnCeiling = Act->bSpawnCeiling;
		bPreviewBossMode = Act->bEnableBossRooms;
		PreviewBossCount = FMath::Clamp(Act->BossRooms.Num() > 0 ? Act->BossRooms.Num() : 1, 1, MaxStudioBossRooms);

		PreviewThemeAsset = Act->ThemeAsset.Get();
		PreviewFloorMesh = Act->FloorOverride.Mesh;
		PreviewCeilingMesh = Act->CeilingOverride.Mesh;
		PreviewWallMesh = Act->WallOverride.Mesh;
		PreviewCornerPillarMesh = Act->CornerPillarOverride.Mesh;
		PreviewDoorwayMesh = Act->DoorwayOverride.Mesh;
		bPreviewUseBasicShapesFallback = Act->bUseEngineBasicShapesFallback;

		if (Act->BossRooms.Num() > 0)
		{
			PreviewBossStaticMesh = Act->BossRooms[0].BossStaticMesh;
			PreviewBossSkeletalMesh = Act->BossRooms[0].BossSkeletalMesh;
		}
	}
}

void SDungeonForgeTab::ApplySettingsToActor(ADungeonForgeActor* Act)
{
	if (!Act)
	{
		return;
	}

	Act->Modify();
	Act->GridSize = PreviewGridSize;
	Act->TileSize = PreviewTileSize;
	Act->WallHeight = PreviewWallHeight;
	Act->Seed = PreviewSeed;
	Act->TurnBias = PreviewTurnBias;
	Act->MaxStraightRun = PreviewMaxStraightRun;
	Act->LoopProbability = PreviewLoopProb;
	Act->bSpawnCeiling = bPreviewSpawnCeiling;
	Act->bEnableBossRooms = bPreviewBossMode;

	Act->ThemeAsset = PreviewThemeAsset.IsNull() ? nullptr : PreviewThemeAsset.LoadSynchronous();
	Act->FloorOverride.Mesh = PreviewFloorMesh;
	Act->CeilingOverride.Mesh = PreviewCeilingMesh;
	Act->WallOverride.Mesh = PreviewWallMesh;
	Act->CornerPillarOverride.Mesh = PreviewCornerPillarMesh;
	Act->DoorwayOverride.Mesh = PreviewDoorwayMesh;
	Act->bUseEngineBasicShapesFallback = bPreviewUseBasicShapesFallback;

	if (bPreviewBossMode)
	{
		const int32 DesiredCount = FMath::Clamp(PreviewBossCount, 1, MaxStudioBossRooms);
		while (Act->BossRooms.Num() < DesiredCount)
		{
			FDungeonBossRoomConfig Cfg;
			Cfg.RoomName = FName(*FString::Printf(TEXT("BossArena_%d"), Act->BossRooms.Num() + 1));
			Cfg.BossStaticMesh = PreviewBossStaticMesh;
			Cfg.BossSkeletalMesh = PreviewBossSkeletalMesh;
			Act->BossRooms.Add(Cfg);
		}
		if (Act->BossRooms.Num() > DesiredCount)
		{
			Act->BossRooms.SetNum(DesiredCount);
		}
		if (Act->BossRooms.Num() > 0)
		{
			Act->BossRooms[0].BossStaticMesh = PreviewBossStaticMesh;
			Act->BossRooms[0].BossSkeletalMesh = PreviewBossSkeletalMesh;
		}
	}
}

void SDungeonForgeTab::Refresh2DPreviewOnly()
{
	FDungeonLayoutParams Params;
	if (ADungeonForgeActor* Act = ActiveActor.Get())
	{
		Params = Act->BuildLayoutParams();
	}

	Params.GridSize = PreviewGridSize;
	Params.TileSize = PreviewTileSize;
	Params.WallHeight = PreviewWallHeight;
	Params.Seed = PreviewSeed;
	Params.TurnBias = PreviewTurnBias;
	Params.MaxStraightRun = PreviewMaxStraightRun;
	Params.LoopProbability = PreviewLoopProb;
	Params.bEnableBossRooms = bPreviewBossMode;

	if (bPreviewBossMode && Params.RequestedArenaSizes.Num() == 0)
	{
		const int32 DesiredCount = FMath::Clamp(PreviewBossCount, 1, MaxStudioBossRooms);
		for (int32 i = 0; i < DesiredCount; ++i)
		{
			Params.RequestedArenaSizes.Add(5);
			Params.RequestedArenaNames.Add(*FString::Printf(TEXT("BossArena_%d"), i + 1));
		}
	}

	FDungeonLayoutSolver::Solve(Params, LivePreviewLayout);

	if (PreviewCanvas.IsValid())
	{
		PreviewCanvas->SetPreviewData(LivePreviewLayout, ViewMode, bShowShortestPath, bShowGraphOverlay);
		PreviewCanvas->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

FReply SDungeonForgeTab::OnSpawnActorClicked()
{
	if (FindOrRefreshActiveActor())
	{
		SyncFromActor();
		Refresh2DPreviewOnly();
		return FReply::Handled();
	}

	if (GEditor)
	{
		if (UWorld* EditorWorld = GEditor->GetEditorWorldContext().World())
		{
			const FScopedTransaction Transaction(LOCTEXT("TxSpawnDF", "Spawn DungeonForge Actor"));
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ADungeonForgeActor* NewAct = EditorWorld->SpawnActor<ADungeonForgeActor>(ADungeonForgeActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params))
			{
				NewAct->SetActorLabel(TEXT("DungeonForge_Generator"));
				ApplySettingsToActor(NewAct);
				ActiveActor = NewAct;
				Refresh2DPreviewOnly();
			}
		}
	}
	return FReply::Handled();
}

FReply SDungeonForgeTab::OnSyncFromActorClicked()
{
	if (FindOrRefreshActiveActor())
	{
		SyncFromActor();
		Refresh2DPreviewOnly();
	}
	return FReply::Handled();
}

FReply SDungeonForgeTab::OnSpawnOverrideVolumeClicked()
{
	if (GEditor)
	{
		if (UWorld* EditorWorld = GEditor->GetEditorWorldContext().World())
		{
			const FScopedTransaction Transaction(LOCTEXT("TxSpawnVol", "Spawn DungeonOverrideVolume"));
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector Center = ActiveActor.IsValid()
				? ActiveActor->GridToWorldCenter(PreviewGridSize / 2, PreviewGridSize / 2, 150.0f)
				: FVector(2000.0f, 2000.0f, 150.0f);
			if (ADungeonOverrideVolume* Vol = EditorWorld->SpawnActor<ADungeonOverrideVolume>(ADungeonOverrideVolume::StaticClass(), Center, FRotator::ZeroRotator, Params))
			{
				UCubeBuilder* CubeBuilder = NewObject<UCubeBuilder>(Vol);
				const float BoxXY = ActiveActor.IsValid() ? (ActiveActor->TileSize * 2.0f) : 800.0f;
				const float BoxZ = ActiveActor.IsValid() ? ActiveActor->WallHeight : 400.0f;
				CubeBuilder->X = BoxXY;
				CubeBuilder->Y = BoxXY;
				CubeBuilder->Z = BoxZ;
				UActorFactory::CreateBrushForVolumeActor(Vol, CubeBuilder);
				Vol->SetActorLabel(TEXT("DungeonForge_OverrideVolume"));
			}
		}
	}
	return FReply::Handled();
}

FReply SDungeonForgeTab::OnRoll2DSeedClicked()
{
	PreviewSeed = FMath::RandRange(1, 9999999);
	if (ADungeonForgeActor* Act = ActiveActor.Get())
	{
		const FScopedTransaction Tx(LOCTEXT("TxRollSeed", "Roll DungeonForge Seed"));
		Act->Modify();
		Act->Seed = PreviewSeed;
	}
	Refresh2DPreviewOnly();
	return FReply::Handled();
}

FReply SDungeonForgeTab::OnBuild3DClicked()
{
	const bool bHadActor = (FindOrRefreshActiveActor() != nullptr);
	if (!bHadActor)
	{
		OnSpawnActorClicked();
	}
	if (ADungeonForgeActor* Act = ActiveActor.Get())
	{
		const FScopedTransaction Transaction(LOCTEXT("TxStudioBuild3D", "Build 3D DungeonForge Geometry"));
		Act->Modify();
		// Only push cached tab settings when spawning a fresh actor; existing actors already receive live edits from each control
		// and may have newer changes made in the Details panel.
		if (!bHadActor)
		{
			ApplySettingsToActor(Act);
		}
		Act->GenerateDungeon();
		SyncFromActor();
		LivePreviewLayout = Act->CachedLayout;
		if (PreviewCanvas.IsValid())
		{
			PreviewCanvas->SetPreviewData(LivePreviewLayout, ViewMode, bShowShortestPath, bShowGraphOverlay);
			PreviewCanvas->Invalidate(EInvalidateWidgetReason::Paint);
		}
	}
	return FReply::Handled();
}

FReply SDungeonForgeTab::OnClear3DClicked()
{
	if (ADungeonForgeActor* Act = FindOrRefreshActiveActor())
	{
		const FScopedTransaction Transaction(LOCTEXT("TxStudioClear", "Clear 3D DungeonForge Geometry"));
		Act->Modify();
		Act->ClearDungeon();
	}
	return FReply::Handled();
}

FReply SDungeonForgeTab::OnBakeActorsClicked()
{
	if (ADungeonForgeActor* Act = FindOrRefreshActiveActor())
	{
		const FScopedTransaction Transaction(LOCTEXT("TxStudioBake", "Bake DungeonForge Instances"));
		Act->Modify();
		Act->BakeToStaticMeshActors();
	}
	return FReply::Handled();
}

FReply SDungeonForgeTab::OnDetachActorsClicked()
{
	if (ADungeonForgeActor* Act = FindOrRefreshActiveActor())
	{
		const FScopedTransaction Transaction(LOCTEXT("TxStudioDetach", "Detach DungeonForge Manual Edits"));
		Act->Modify();
		Act->DetachBakedActors();
	}
	return FReply::Handled();
}

FReply SDungeonForgeTab::OnExportJsonClicked()
{
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (!DesktopPlatform) return FReply::Handled();

	TArray<FString> OutFiles;
	const void* ParentHandle = FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr);
	const FString DefaultName = FString::Printf(TEXT("DungeonLayout_%d.json"), LivePreviewLayout.Seed);

	if (DesktopPlatform->SaveFileDialog(
		ParentHandle,
		TEXT("Export DungeonForge Layout as JSON"),
		FPaths::ProjectSavedDir(),
		DefaultName,
		TEXT("JSON Files (*.json)|*.json"),
		EFileDialogFlags::None,
		OutFiles) && OutFiles.Num() > 0)
	{
		const FString Json = FDungeonLayoutSolver::SerializeToJson(LivePreviewLayout);
		FFileHelper::SaveStringToFile(Json, *OutFiles[0]);
	}
	return FReply::Handled();
}

FText SDungeonForgeTab::GetTargetActorStatusText() const
{
	if (const ADungeonForgeActor* Act = ActiveActor.Get())
	{
		return FText::FromString(FString::Printf(TEXT("Target Actor: %s"), *Act->GetActorLabel()));
	}
	return LOCTEXT("NoActor", "Target Actor: Standalone 2D Preview (Scrub seeds in <1ms, then Build 3D)");
}

FText SDungeonForgeTab::GetModeBadgeText() const
{
	const int32 N = LivePreviewLayout.GridSize;
	if (LivePreviewLayout.bBossModeUsed)
	{
		if (bPreviewBossMode && LivePreviewLayout.Rooms.Num() < PreviewBossCount)
		{
			return FText::FromString(FString::Printf(
				TEXT("Mode: BOSS DUNGEON (%d / %d fit in %dx%d) — increase Grid Size for more | Blockers: %d"),
				LivePreviewLayout.Rooms.Num(), PreviewBossCount, N, N, LivePreviewLayout.Stats.BlockedVolumeCellsCount));
		}
		return FText::FromString(FString::Printf(
			TEXT("Mode: BOSS DUNGEON (%d Arenas) | Volume Blockers: %d"),
			LivePreviewLayout.Rooms.Num(), LivePreviewLayout.Stats.BlockedVolumeCellsCount));
	}
	if (bPreviewBossMode)
	{
		return FText::FromString(FString::Printf(
			TEXT("Mode: Grid %dx%d too small for Boss Rooms (Pure Maze) — increase Grid Size"),
			N, N));
	}
	return LOCTEXT("NormalModeBadge", "Mode: Standard Normal Maze (Boss Rooms Optional/Off)");
}

FText SDungeonForgeTab::GetLegendText() const
{
	if (ViewMode == EDungeonPreviewViewMode::PacingHeatmap)
	{
		return LOCTEXT("LegendHeat", "BFS Pacing Heatmap: Blue=Start (Safe) -> Teal -> Gold -> Crimson (Max Backtrack Risk)");
	}
	if (ViewMode == EDungeonPreviewViewMode::Chokepoints)
	{
		return LOCTEXT("LegendChoke", "Chokepoints: Orange=Critical Bottleneck | Amber=Branch Cut-Vertex | Magenta=Loop Bypass | Cyan=Shortest Path");
	}
	return LOCTEXT("LegendLayout", "Layout: Green=Start | Gold=Exit | Slate=Corridors | Purple=Loop | Crimson=Boss Arena / Blocked Volume");
}

FText SDungeonForgeTab::GetTelemetrySummaryText() const
{
	const FDungeonTelemetryStats& S = LivePreviewLayout.Stats;
	return FText::FromString(FString::Printf(
		TEXT("Grid: %dx%d (Seed %d)\n"
		     "Solve + Analytics: %.2f ms (3D Build: %.2f ms)\n"
		     "Walkable: %d / %d | Volume Blocked Cells: %d\n"
		     "Dead Ends: %d | Loop Bridges: %d | Max BFS Depth: %d\n"
		     "Critical Chokepoints: %d (All Articulations: %d)\n"
		     "ISM Instances: %d (%d batches) | Path Verified: %s (%d tiles)"),
		LivePreviewLayout.GridSize, LivePreviewLayout.GridSize, LivePreviewLayout.Seed,
		S.CarveTimeMs + S.StitchAndVerifyTimeMs, S.MeshBuildTimeMs,
		S.WalkableCells, S.TotalGridCells, S.BlockedVolumeCellsCount,
		S.DeadEndCount, S.LoopEdgeCount, S.MaxBfsDepth,
		S.CriticalSpineChokepointCount, S.ArticulationChokepointCount,
		S.TotalISMInstances, S.DrawCallComponents,
		S.bStartToExitReachable ? TEXT("VERIFIED") : TEXT("FAILED"),
		S.ShortestPathLength));
}

#undef LOCTEXT_NAMESPACE
