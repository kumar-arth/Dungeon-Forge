#pragma once

#include "CoreMinimal.h"
#include "PCGSettings.h"
#include "DungeonForgeTypes.h"
#include "PCGDungeonForgeSampler.generated.h"

/**
 * Custom Unreal Engine 5 PCG Graph Node: "DungeonForge: Sample Maze Layout"
 * Samples walkable cells from the active ADungeonForgeActor and outputs rich PCG points
 * tagged with CellType, NormalizedStartDist (BFS heatmap), IsDeadEnd, and IsChokepoint.
 */
UCLASS(BlueprintType, ClassGroup = (Procedural))
class DUNGEONFORGE_API UPCGDungeonForgeSamplerSettings : public UPCGSettings
{
	GENERATED_BODY()

public:
	UPCGDungeonForgeSamplerSettings();

#if WITH_EDITOR
	virtual FName GetDefaultNodeName() const override { return FName(TEXT("DungeonForgeSampler")); }
	virtual FText GetDefaultNodeTitle() const override { return NSLOCTEXT("DungeonForgePCG", "NodeTitle", "DungeonForge: Sample Maze Layout"); }
	virtual FText GetNodeTooltipText() const override { return NSLOCTEXT("DungeonForgePCG", "NodeTooltip", "Outputs tagged PCG points from ADungeonForgeActor corridors, dead-ends, chokepoints, and boss arenas."); }
	virtual EPCGSettingsType GetType() const override { return EPCGSettingsType::Spatial; }
#endif

	/** If true, includes BossRoom interior tiles in sampled output. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Settings", meta = (PCG_Overridable))
	bool bIncludeBossRooms = true;

	/** Filter to output ONLY dead-end alcoves (great for treasure/skull dressing). */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Settings", meta = (PCG_Overridable))
	bool bOnlyDeadEnds = false;

	/** Filter to output ONLY critical Tarjan chokepoints (great for traps/gatekeepers). */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Settings", meta = (PCG_Overridable))
	bool bOnlyChokepoints = false;

	/** Optional Actor Tag used to pick a specific ADungeonForgeActor when multiple exist in the level. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Settings", meta = (PCG_Overridable))
	FName TargetActorTag = NAME_None;

protected:
	virtual TArray<FPCGPinProperties> InputPinProperties() const override { return TArray<FPCGPinProperties>(); }
	virtual TArray<FPCGPinProperties> OutputPinProperties() const override { return Super::DefaultPointOutputPinProperties(); }
	virtual FPCGElementPtr CreateElement() const override;
};

class FPCGDungeonForgeSamplerElement : public IPCGElement
{
public:
	virtual bool CanExecuteOnlyOnMainThread(FPCGContext* Context) const override { return true; }

protected:
	virtual bool ExecuteInternal(FPCGContext* Context) const override;
};
