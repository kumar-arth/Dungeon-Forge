#pragma once

#include "Modules/ModuleManager.h"

class FDungeonForgeEditorModule : public IModuleInterface
{
public:
	static const FName DungeonForgeTabName;

	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	static void OpenDungeonForgeTab();

private:
	void RegisterMenus();
	TSharedRef<class SDockTab> SpawnDungeonForgeTab(const class FSpawnTabArgs& SpawnTabArgs);
};
