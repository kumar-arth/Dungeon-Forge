#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"
#include "DungeonForgeTypes.h"
#include "DungeonThemeDataAsset.h"
#include "DungeonForgeActor.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

/**
 * Lightweight marker component attached to ADungeonForgeActor so the Editor
 * FComponentVisualizer can draw 3D sector bounds, boss rooms, and graph paths.
 */
UCLASS(ClassGroup = (DungeonForge), meta = (BlueprintSpawnableComponent))
class DUNGEONFORGE_API UDungeonVisualizerComponent : public UActorComponent
{
	GENERATED_BODY()
};

/**
 * ADungeonForgeActor
 *
 * Game-agnostic procedural maze & modular dungeon generator tool.
 * - Generates a clean DFS + braided maze by default (no boss rooms required).
 * - Supports reusable UDungeonThemeDataAsset presets OR per-actor custom meshes
 *   with automatic bounding-box tile fitting.
 * - Optionally partitions the dungeon into 1..N custom Boss Arenas when
 *   bEnableBossRooms is checked and BossRooms configs are provided.
 */
UCLASS(Blueprintable, ClassGroup = (DungeonForge))
class DUNGEONFORGE_API ADungeonForgeActor : public AActor
{
	GENERATED_BODY()

public:
	ADungeonForgeActor();

	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Destroyed() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent) override;
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	// =========================================================================
	// Tool Actions (Available in Details Panel, Blueprints & Editor Tab)
	// =========================================================================

	/** Solves layout AND builds all 3D geometry, props, lights, and optional bosses. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "DungeonForge|Actions")
	void GenerateDungeon();

	/** Clears all generated ISMC instances and spawned actors. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "DungeonForge|Actions")
	void ClearDungeon();

	/** Rolls a fresh random seed and regenerates the dungeon. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "DungeonForge|Actions")
	void RegenerateWithNewSeed();

	/** Solves ONLY the 2D layout & telemetry (<1ms) without spawning 3D geometry. */
	UFUNCTION(BlueprintCallable, Category = "DungeonForge|Actions")
	bool SolveLayoutPreview();

	/** Converts ISMC batches into individual editable StaticMeshActors (organized by folder) for manual artist editing. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "DungeonForge|Baking")
	void BakeToStaticMeshActors();

	/** Detaches all baked actors and spawned lights from DungeonForge so future regenerations never overwrite your manual edits. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "DungeonForge|Baking")
	void DetachBakedActors();

	/** Destroys previously baked StaticMeshActors. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "DungeonForge|Baking")
	void ClearBakedActors();

	/** Exports the current layout, rooms, and telemetry to a JSON file. */
	UFUNCTION(BlueprintCallable, Category = "DungeonForge|Export")
	bool ExportLayoutJsonToFile(const FString& FilePath) const;

	/** Returns all walkable cell samples with BFS heatmap distance, dead-end, and chokepoint tags for Blueprints & UE5 PCG. */
	UFUNCTION(BlueprintPure, Category = "DungeonForge|PCG")
	TArray<FDungeonPCGCellSample> GetPCGCellSamples() const;

	// =========================================================================
	// Core Layout Configuration
	// =========================================================================

	/** World dimension of a single grid cell in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Layout", meta = (ClampMin = "100.0", ClampMax = "2000.0"))
	float TileSize = 400.0f;

	/** Odd grid dimension (e.g., 25 = 25x25 tiles). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Layout", meta = (ClampMin = "5", ClampMax = "99"))
	int32 GridSize = 25;

	/** Vertical height of walls and ceiling placement in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Layout", meta = (ClampMin = "100.0", ClampMax = "2000.0"))
	float WallHeight = 400.0f;

	/** Deterministic seed controlling layout, loops, and prop selection. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Layout")
	int32 Seed = 133742;

	/** Automatically pick a fresh seed at runtime BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Layout")
	bool bRandomizeSeedOnBeginPlay = false;

	/** If true, regenerates automatically in Editor when properties change. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Layout")
	bool bAutoRegenerateInEditor = false;

	/** Probability [0..1] that the DFS carver turns instead of moving straight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|MazeTuning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TurnBias = 0.80f;

	/** Maximum straight corridor run before forcing a turn (0 = no cap). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|MazeTuning", meta = (ClampMin = "0", ClampMax = "8"))
	int32 MaxStraightRun = 2;

	/** Probability [0..0.5] to inject tactical loops through separating corridor walls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|MazeTuning", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float LoopProbability = 0.12f;

	/** Toggle ceiling/roof generation (uncheck for top-down visibility). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|MazeTuning")
	bool bSpawnCeiling = true;

	// =========================================================================
	// Optional Boss Dungeon Mode (Disabled by Default -> Pure Normal Maze)
	// =========================================================================

	/** When false (default), builds a pure normal maze. Enable and add entries to BossRooms to build Boss Arenas. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|BossRooms")
	bool bEnableBossRooms = false;

	/** Custom Boss Room definitions. Only used when bEnableBossRooms is true. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|BossRooms", meta = (EditCondition = "bEnableBossRooms"))
	TArray<FDungeonBossRoomConfig> BossRooms;

	/** Randomly shuffle the BossRooms encounter order on each generation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|BossRooms", meta = (EditCondition = "bEnableBossRooms"))
	bool bShuffleBossOrder = false;

	// =========================================================================
	// Theme & Custom User Meshes (Drop in ANY asset pack!)
	// =========================================================================

	/** Optional reusable Theme DataAsset preset. Inline slots below override matching slots on the Theme. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes")
	TObjectPtr<UDungeonThemeDataAsset> ThemeAsset;

	/** Optional per-actor floor mesh override (falls back to ThemeAsset or BasicShapes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes|Overrides")
	FDungeonMeshSlot FloorOverride;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes|Overrides")
	FDungeonMeshSlot CeilingOverride;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes|Overrides")
	FDungeonMeshSlot WallOverride;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes|Overrides")
	FDungeonMeshSlot CornerPillarOverride;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes|Overrides")
	FDungeonMeshSlot DoorwayOverride;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes|Overrides")
	FDungeonMeshSlot StartMarkerOverride;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes|Overrides")
	FDungeonMeshSlot ExitMarkerOverride;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes|Overrides")
	TArray<FDungeonMeshSlot> DecorativeWallOverrides;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes|Overrides", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DecorativeWallProbability = 0.20f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes|Overrides")
	TArray<FDungeonMeshSlot> PropOverrides;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes|Overrides", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DeadEndPropProbability = 0.45f;

	/** Master switch for corridor lights / torches. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting")
	bool bSpawnCorridorLights = true;

	/** When false and a ThemeAsset is assigned, lighting settings are pulled from the ThemeAsset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (EditCondition = "bSpawnCorridorLights"))
	bool bOverrideThemeLighting = false;

	/** Wall-mounted torches/sconces (two-pass alternating placement with dark-zone fill) or ceiling center grid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting)"))
	EDungeonLightMountMode LightMountMode = EDungeonLightMountMode::WallMounted;

	/** Optional Blueprint torch/light actor override (takes priority over ThemeAsset and CorridorLightMeshOverride). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (EditCondition = "bSpawnCorridorLights"))
	TSubclassOf<AActor> CorridorLightActorOverride;

	/** Optional StaticMesh sconce/lamp/torch fixture override (instanced via LightFixtureISMC; takes priority over ThemeAsset mesh). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (EditCondition = "bSpawnCorridorLights"))
	FDungeonMeshSlot CorridorLightMeshOverride;

	/** Push Color/Intensity/Radius/Shadow/DrawDistance overrides onto UPointLightComponents inside custom torch actors. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting)"))
	bool bApplyLightOverridesToCustomActor = true;

	/** Grid spacing used in CeilingCenter mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (ClampMin = "1", ClampMax = "16", EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting) && LightMountMode == EDungeonLightMountMode::CeilingCenter"))
	int32 LightIntervalInTiles = 4;

	/** Minimum spacing between wall-mounted torches (in TileSize multiples) to prevent corner stacking. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (ClampMin = "0.5", ClampMax = "8.0", EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting) && LightMountMode == EDungeonLightMountMode::WallMounted"))
	float MinLightSpacingTiles = 1.0f;

	/** Pass 2 dark-zone elimination: ensures every playable corridor tile has a light within MaxUnlitDistanceTiles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting) && LightMountMode == EDungeonLightMountMode::WallMounted"))
	bool bFillDarkZones = true;

	/** Max distance (in TileSize multiples) allowed from a corridor cell center to the nearest light during dark-zone fill. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (ClampMin = "1.0", ClampMax = "10.0", EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting) && LightMountMode == EDungeonLightMountMode::WallMounted && bFillDarkZones"))
	float MaxUnlitDistanceTiles = 2.5f;

	/** Mount height as a fraction of WallHeight (0.65 = wall sconce height). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (ClampMin = "0.15", ClampMax = "0.98", EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting)"))
	float LightMountHeightRatio = 0.65f;

	/** Distance in cm pushed inward from the inner wall face so sconces sit flush without clipping. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (ClampMin = "-50.0", ClampMax = "100.0", EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting) && LightMountMode == EDungeonLightMountMode::WallMounted"))
	float LightWallOffset = 8.0f;

	/** Local offset (cm) from the mounted fixture to the default point light bulb/flame tip (+X faces into corridor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting)"))
	FVector LightEmissionOffset = FVector(18.0f, 0.0f, 18.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting)"))
	FLinearColor CorridorLightColor = FLinearColor(1.0f, 0.68f, 0.34f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (ClampMin = "0.0", ClampMax = "25000.0", EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting)"))
	float CorridorLightIntensity = 3500.0f;

	/** Attenuation radius as a multiple of TileSize. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (ClampMin = "0.5", ClampMax = "10.0", EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting)"))
	float LightAttenuationRadiusMultiplier = 2.4f;

	/** Point light source radius (cm) to soften harsh hotspots on adjacent walls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (ClampMin = "0.0", ClampMax = "100.0", EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting)"))
	float LightSourceRadius = 18.0f;

	/** Whether corridor lights cast dynamic shadows (off by default for performance). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting)"))
	bool bCorridorLightsCastShadows = false;

	/** Distance culling for corridor lights (cm). 0 disables culling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Lighting", meta = (ClampMin = "0.0", ClampMax = "20000.0", EditCondition = "bSpawnCorridorLights && (ThemeAsset == nullptr || bOverrideThemeLighting)"))
	float LightMaxDrawDistance = 4500.0f;

	/** Use Engine BasicShapes as fallback if no Theme or custom mesh is provided. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Meshes")
	bool bUseEngineBasicShapesFallback = true;

	// =========================================================================
	// Manual Level Editing (Individual Clickable Actors vs. Batched ISMCs)
	// =========================================================================

	/** When true in Editor, spawns every wall, pillar, door, floor, ceiling, prop, and light fixture as an individual editable StaticMeshActor organized into DungeonForge_Level/* folders. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Editing")
	bool bSpawnAsIndividualActors = false;

	/** Keep fast ISMC batching at runtime BeginPlay even if bSpawnAsIndividualActors is enabled for Editor tweaking. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Editing", meta = (EditCondition = "bSpawnAsIndividualActors"))
	bool bKeepISMCsAtRuntime = true;

	// =========================================================================
	// Editor Debug & Telemetry
	// =========================================================================

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Debug")
	bool bShow3DGraphOverlay = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Debug", meta = (EditCondition = "bShow3DGraphOverlay"))
	bool bShowShortestPathOverlay = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DungeonForge|Telemetry")
	FDungeonLayoutData CachedLayout;

	/** World-space location of the maze entrance / player start cell. */
	UFUNCTION(BlueprintPure, Category = "DungeonForge|Query")
	FVector GetStartWorldLocation() const;

	/** World-space location of the maze exit cell. */
	UFUNCTION(BlueprintPure, Category = "DungeonForge|Query")
	FVector GetExitWorldLocation() const;

	/** Converts grid (X, Y) to actor-relative or world center coordinate. */
	UFUNCTION(BlueprintPure, Category = "DungeonForge|Query")
	FVector GridToWorldCenter(int32 X, int32 Y, float ZOffset = 0.0f) const;

	/** Builds solver params from the current actor properties. */
	FDungeonLayoutParams BuildLayoutParams() const;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DungeonForge|Components")
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DungeonForge|Components")
	TObjectPtr<UInstancedStaticMeshComponent> FloorISMC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DungeonForge|Components")
	TObjectPtr<UInstancedStaticMeshComponent> CeilingISMC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DungeonForge|Components")
	TObjectPtr<UInstancedStaticMeshComponent> WallISMC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DungeonForge|Components")
	TObjectPtr<UInstancedStaticMeshComponent> PillarISMC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DungeonForge|Components")
	TObjectPtr<UInstancedStaticMeshComponent> DoorwayISMC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DungeonForge|Components")
	TObjectPtr<UInstancedStaticMeshComponent> LightFixtureISMC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DungeonForge|Components")
	TObjectPtr<UDungeonVisualizerComponent> VisualizerComp;

	/** Dynamic ISMC pool created for weighted DecorativeWallVariants & DeadEndPropVariants. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> ExtraVariantISMCs;

	/** Dynamic ISMC pool for custom boss-room light fixture meshes (wall sconces, chandeliers). */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> ExtraLightFixtureISMCs;

	/** Spawned actors (boss entities, gates, markers) tracked cleanly across save/reload for ClearDungeon(). */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> SpawnedAuxiliaryActors;

	/** Spawned corridor light / torch actors tracked separately so lighting changes never rebuild geometry. */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> SpawnedLightActors;

	/** Spawned boss room light / torch actors tracked separately for instant live updates. */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> SpawnedBossLightActors;

	/** Cached boss room config order from the last generation (used by live boss light updates). */
	UPROPERTY()
	TArray<int32> CachedBossConfigOrder;

	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> BakedMeshActors;

private:
	FDungeonMeshSlot ResolveSlot(const FDungeonMeshSlot& ActorOverride, const FDungeonMeshSlot* ThemeSlot, const TCHAR* FallbackMeshPath) const;
	UStaticMesh* LoadMeshAndAssignISMC(UInstancedStaticMeshComponent* ISMC, const FDungeonMeshSlot& Slot) const;
	FTransform ComputeFittedTransform(const FDungeonMeshSlot& Slot, UStaticMesh* LoadedMesh, const FVector& BaseLocalPos, const FRotator& BaseRot, bool bIsFloor, bool bIsCeiling, bool bIsWall, bool bIsPillar) const;

	void Build3DGeometry();
	void SpawnBossEntitiesAndGates();
	void SpawnBossRoomLights(const FDungeonRoomBounds& Bounds, const FDungeonBossRoomConfig& Cfg, int32 RoomIdx);
	void RebuildBossLights();
	void ApplyBossLightingSettings();
	void ClearBossLights();
	void SpawnCorridorLights();
	void RebuildCorridorLights();
	void ApplyLightingSettings();
	void ClearCorridorLights();
	void ClearSpawnedAuxiliaryActors();
	void ClearBakedLightFixtures(bool bBossFixtures);
	void BakeLightFixtureISMCs(bool bBossFixtures);
	void UpdateISMCTelemetry();
	void AttachSpawnedActor(AActor* Act) const;
	UInstancedStaticMeshComponent* GetOrCreateFixtureISMC(const FDungeonMeshSlot& Slot, UStaticMesh*& OutMesh);
	float GetEffectiveWallHalfThickness() const;
	bool IsNearBossDoorway(const FVector& LocalPos, float MinDist) const;
	bool IsWorldPointInsidePreserveVolume(const FVector& WorldPoint) const;

#if WITH_EDITORONLY_DATA
	bool bBossLightHandledInChain = false;
#endif
};
