#include "DungeonForgeEditorModule.h"
#include "DungeonForgeActor.h"
#include "DungeonForgeDetailsCustomization.h"
#include "DungeonForgeVisualizer.h"
#include "SDungeonForgeTab.h"

#include "Editor.h"
#include "Editor/UnrealEdEngine.h"
#include "Framework/Docking/TabManager.h"
#include "PropertyEditorModule.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "UnrealEdGlobals.h"
#include "Widgets/Docking/SDockTab.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"

#define LOCTEXT_NAMESPACE "FDungeonForgeEditorModule"

const FName FDungeonForgeEditorModule::DungeonForgeTabName(TEXT("DungeonForgeStudioTab"));

void FDungeonForgeEditorModule::StartupModule()
{
	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	PropertyModule.RegisterCustomClassLayout(
		ADungeonForgeActor::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FDungeonForgeDetailsCustomization::MakeInstance));

	if (GUnrealEd)
	{
		TSharedPtr<FDungeonForgeVisualizer> Visualizer = MakeShared<FDungeonForgeVisualizer>();
		GUnrealEd->RegisterComponentVisualizer(UDungeonVisualizerComponent::StaticClass()->GetFName(), Visualizer);
		Visualizer->OnRegister();
	}

	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
		DungeonForgeTabName,
		FOnSpawnTab::CreateRaw(this, &FDungeonForgeEditorModule::SpawnDungeonForgeTab))
		.SetDisplayName(LOCTEXT("DungeonForgeTabTitle", "DungeonForge Studio"))
		.SetTooltipText(LOCTEXT("DungeonForgeTabTooltip", "Open the DungeonForge 2D Brush & Heatmap Procedural Level Tool"))
		.SetGroup(WorkspaceMenu::GetMenuStructure().GetLevelEditorCategory())
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Modes"));

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FDungeonForgeEditorModule::RegisterMenus));
	if (UToolMenus::IsToolMenuUIEnabled())
	{
		RegisterMenus();
	}
}

void FDungeonForgeEditorModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);

	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(DungeonForgeTabName);

	if (GUnrealEd)
	{
		GUnrealEd->UnregisterComponentVisualizer(UDungeonVisualizerComponent::StaticClass()->GetFName());
	}

	if (FModuleManager::Get().IsModuleLoaded("PropertyEditor"))
	{
		FPropertyEditorModule& PropertyModule = FModuleManager::GetModuleChecked<FPropertyEditorModule>("PropertyEditor");
		PropertyModule.UnregisterCustomClassLayout(ADungeonForgeActor::StaticClass()->GetFName());
	}
}

void FDungeonForgeEditorModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	// 1. Add to Main Menu -> Tools -> DungeonForge Studio
	if (UToolMenu* ToolsMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools"))
	{
		FToolMenuSection& Section = ToolsMenu->FindOrAddSection("Instrumentation");
		Section.AddMenuEntry(
			"OpenDungeonForgeToolsMenu",
			LOCTEXT("ToolsMenuLabel", "DungeonForge Studio"),
			LOCTEXT("ToolsMenuTip", "Open DungeonForge 2D Layout Painter, Heatmap & Procedural Dungeon Generator"),
			FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Build"),
			FUIAction(FExecuteAction::CreateStatic(&FDungeonForgeEditorModule::OpenDungeonForgeTab)));
	}

	// 2. Add to Level Editor User Toolbar
	if (UToolMenu* ToolbarMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User"))
	{
		FToolMenuSection& Section = ToolbarMenu->FindOrAddSection("PluginTools");
		FToolMenuEntry Entry = FToolMenuEntry::InitToolBarButton(
			"OpenDungeonForgeStudioToolbar",
			FUIAction(FExecuteAction::CreateStatic(&FDungeonForgeEditorModule::OpenDungeonForgeTab)),
			LOCTEXT("ToolbarLabel", "DungeonForge"),
			LOCTEXT("ToolbarTooltip", "Open DungeonForge Studio"),
			FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Build"));
		Section.AddEntry(Entry);
	}
}

void FDungeonForgeEditorModule::OpenDungeonForgeTab()
{
	FGlobalTabmanager::Get()->TryInvokeTab(DungeonForgeTabName);
}

TSharedRef<SDockTab> FDungeonForgeEditorModule::SpawnDungeonForgeTab(const FSpawnTabArgs& SpawnTabArgs)
{
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SDungeonForgeTab)
		];
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FDungeonForgeEditorModule, DungeonForgeEditor)
