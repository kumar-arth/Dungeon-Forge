#include "DungeonForgeDetailsCustomization.h"
#include "DungeonForgeActor.h"
#include "DungeonForgeEditorModule.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "ScopedTransaction.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DungeonForgeDetailsCustomization"

TSharedRef<IDetailCustomization> FDungeonForgeDetailsCustomization::MakeInstance()
{
	return MakeShared<FDungeonForgeDetailsCustomization>();
}

void FDungeonForgeDetailsCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	TArray<TWeakObjectPtr<UObject>> Objects;
	DetailBuilder.GetObjectsBeingCustomized(Objects);
	if (Objects.Num() > 0)
	{
		CachedActor = Cast<ADungeonForgeActor>(Objects[0].Get());
	}

	IDetailCategoryBuilder& ToolCategory = DetailBuilder.EditCategory(
		"DungeonForge Studio",
		LOCTEXT("StudioHeader", "DungeonForge Studio"),
		ECategoryPriority::Important);

	// 1. Branded Header & Quick Action Toolbar
	ToolCategory.AddCustomRow(LOCTEXT("ToolbarFilter", "Generate Clear Bake Studio"))
		.WholeRowContent()
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
			.Padding(8.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 6.0f)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("BannerTitle", "DUNGEONFORGE PROCEDURAL ARCHITECTURE TOOL"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
					.ColorAndOpacity(FLinearColor(0.35f, 0.85f, 1.0f))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2.0f)
					[
						SNew(SButton)
						.HAlign(HAlign_Center)
						.Text(LOCTEXT("GenBtn", "Generate 3D"))
						.ToolTipText(LOCTEXT("GenTip", "Solve layout and build ISMC meshes (Undoable via Ctrl+Z)"))
						.OnClicked(this, &FDungeonForgeDetailsCustomization::OnGenerateClicked)
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2.0f)
					[
						SNew(SButton)
						.HAlign(HAlign_Center)
						.Text(LOCTEXT("RollBtn", "New Seed"))
						.ToolTipText(LOCTEXT("RollTip", "Roll a fresh random seed and build 3D geometry"))
						.OnClicked(this, &FDungeonForgeDetailsCustomization::OnNewSeedClicked)
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2.0f)
					[
						SNew(SButton)
						.HAlign(HAlign_Center)
						.Text(LOCTEXT("ClearBtn", "Clear"))
						.OnClicked(this, &FDungeonForgeDetailsCustomization::OnClearClicked)
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2.0f)
					[
						SNew(SButton)
						.HAlign(HAlign_Center)
						.Text(LOCTEXT("BakeBtn", "Bake"))
						.ToolTipText(LOCTEXT("BakeTip", "Convert ISM instances into individually editable StaticMeshActors under DungeonForge_Level/*"))
						.OnClicked(this, &FDungeonForgeDetailsCustomization::OnBakeClicked)
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2.0f)
					[
						SNew(SButton)
						.HAlign(HAlign_Center)
						.Text(LOCTEXT("DetachBtn", "Detach"))
						.ToolTipText(LOCTEXT("DetachTip", "Detach baked actors and lights so future regenerations never overwrite your manual edits"))
						.OnClicked(this, &FDungeonForgeDetailsCustomization::OnDetachClicked)
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 6.0f, 0.0f, 0.0f)
				[
					SNew(SButton)
					.HAlign(HAlign_Center)
					.Text(LOCTEXT("StudioBtn", "Open 2D Previewer & Telemetry Tab"))
					.OnClicked(this, &FDungeonForgeDetailsCustomization::OnOpenStudioTabClicked)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(2.0f, 6.0f, 2.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(this, &FDungeonForgeDetailsCustomization::GetTelemetryText)
					.AutoWrapText(true)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
					.ColorAndOpacity(FLinearColor(0.82f, 0.86f, 0.90f))
				]
			]
		];
}

FReply FDungeonForgeDetailsCustomization::OnGenerateClicked()
{
	if (ADungeonForgeActor* Actor = CachedActor.Get())
	{
		const FScopedTransaction Transaction(LOCTEXT("TxGenerate", "Generate DungeonForge Layout"));
		Actor->Modify();
		Actor->GenerateDungeon();
	}
	return FReply::Handled();
}

FReply FDungeonForgeDetailsCustomization::OnNewSeedClicked()
{
	if (ADungeonForgeActor* Actor = CachedActor.Get())
	{
		const FScopedTransaction Transaction(LOCTEXT("TxNewSeed", "Roll DungeonForge Seed"));
		Actor->Modify();
		Actor->RegenerateWithNewSeed();
	}
	return FReply::Handled();
}

FReply FDungeonForgeDetailsCustomization::OnClearClicked()
{
	if (ADungeonForgeActor* Actor = CachedActor.Get())
	{
		const FScopedTransaction Transaction(LOCTEXT("TxClear", "Clear DungeonForge Geometry"));
		Actor->Modify();
		Actor->ClearDungeon();
	}
	return FReply::Handled();
}

FReply FDungeonForgeDetailsCustomization::OnBakeClicked()
{
	if (ADungeonForgeActor* Actor = CachedActor.Get())
	{
		const FScopedTransaction Transaction(LOCTEXT("TxBake", "Bake DungeonForge to StaticMeshActors"));
		Actor->Modify();
		Actor->BakeToStaticMeshActors();
	}
	return FReply::Handled();
}

FReply FDungeonForgeDetailsCustomization::OnDetachClicked()
{
	if (ADungeonForgeActor* Actor = CachedActor.Get())
	{
		const FScopedTransaction Transaction(LOCTEXT("TxDetach", "Detach DungeonForge Manual Edits"));
		Actor->Modify();
		Actor->DetachBakedActors();
	}
	return FReply::Handled();
}

FReply FDungeonForgeDetailsCustomization::OnOpenStudioTabClicked()
{
	FDungeonForgeEditorModule::OpenDungeonForgeTab();
	return FReply::Handled();
}

FText FDungeonForgeDetailsCustomization::GetTelemetryText() const
{
	if (const ADungeonForgeActor* Actor = CachedActor.Get())
	{
		const FDungeonLayoutData& L = Actor->CachedLayout;
		const FDungeonTelemetryStats& S = L.Stats;
		if (L.GridSize <= 0)
		{
			return LOCTEXT("NoStats", "Status: Not solved yet. Click 'Generate 3D' or open the 2D Studio tab.");
		}
		return FText::FromString(FString::Printf(
			TEXT("Mode: %s | Grid: %dx%d | Carve: %.2f ms | Total: %.2f ms | ISM Instances: %d (%d batches) | Walkable: %d | DeadEnds: %d | Loops: %d | Path Verified: %s"),
			L.bBossModeUsed ? TEXT("Boss Dungeon") : TEXT("Standard Maze"),
			L.GridSize, L.GridSize,
			S.CarveTimeMs,
			S.TotalTimeMs,
			S.TotalISMInstances,
			S.DrawCallComponents,
			S.WalkableCells,
			S.DeadEndCount,
			S.LoopEdgeCount,
			S.bStartToExitReachable ? TEXT("YES") : TEXT("NO")));
	}
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
