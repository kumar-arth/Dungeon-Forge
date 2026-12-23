#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DungeonForgeTypes.h"
#include "DungeonThemeDataAsset.generated.h"

/**
 * Reusable dungeon art & prop theme preset.
 * Create instances in the Content Browser to swap entire visual biomes
 * (e.g., Crypt, Sci-Fi Corridor, Temple, Prototyping) across any level.
 */
UCLASS(BlueprintType)
class DUNGEONFORGE_API UDungeonThemeDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UDungeonThemeDataAsset();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Architecture")
	FDungeonMeshSlot FloorMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Architecture")
	FDungeonMeshSlot CeilingMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Architecture")
	FDungeonMeshSlot WallMesh;

	/** Optional corner pillar spawned at grid intersections around walkable tiles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Architecture")
	FDungeonMeshSlot CornerPillarMesh;

	/** Optional doorway frame placed at boss room entrances/exits and maze start/exit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Architecture")
	FDungeonMeshSlot DoorwayMesh;

	/** Weighted decorative wall variants that occasionally replace standard walls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Variation")
	TArray<FDungeonMeshSlot> DecorativeWallVariants;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Variation", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DecorativeWallProbability = 0.20f;

	/** Optional weighted props scattered along dead-ends or corridor edges. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Props")
	TArray<FDungeonMeshSlot> DeadEndPropVariants;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Props", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DeadEndPropProbability = 0.45f;

	/** Optional Start & Exit visual marker meshes (e.g. pedestal, archway, beacon). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Markers")
	FDungeonMeshSlot StartMarkerMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Markers")
	FDungeonMeshSlot ExitMarkerMesh;

	/** Controls whether corridor lights/torches mount flush on walls (two-pass placement with dark-zone fill) or at ceiling centers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting")
	EDungeonLightMountMode LightMountMode = EDungeonLightMountMode::WallMounted;

	/** Optional wall-mounted light/torch Blueprint actor class (takes priority over CorridorLightMesh). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting")
	TSubclassOf<AActor> CorridorLightActorClass;

	/** Optional StaticMesh sconce/lamp/torch fixture rendered via ISMC with a point light at LightEmissionOffset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting")
	FDungeonMeshSlot CorridorLightMesh;

	/** If no custom CorridorLightActorClass is set, spawn lightweight point lights (with CorridorLightMesh if assigned). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting")
	bool bSpawnDefaultCorridorLights = true;

	/** Push Color/Intensity/Radius/Shadow/DrawDistance overrides onto UPointLightComponents inside custom torch actors. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting")
	bool bApplyLightOverridesToCustomActor = true;

	/** Grid spacing used in CeilingCenter mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting", meta = (ClampMin = "1", ClampMax = "16", EditCondition = "LightMountMode == EDungeonLightMountMode::CeilingCenter"))
	int32 LightIntervalInTiles = 4;

	/** Minimum spacing between wall-mounted torches (in TileSize multiples) to prevent corner stacking. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting", meta = (ClampMin = "0.5", ClampMax = "8.0", EditCondition = "LightMountMode == EDungeonLightMountMode::WallMounted"))
	float MinLightSpacingTiles = 1.0f;

	/** Pass 2 dark-zone elimination: ensures every playable corridor tile has a light within MaxUnlitDistanceTiles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting", meta = (EditCondition = "LightMountMode == EDungeonLightMountMode::WallMounted"))
	bool bFillDarkZones = true;

	/** Max distance (in TileSize multiples) allowed from a corridor cell center to the nearest light during dark-zone fill. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting", meta = (ClampMin = "1.0", ClampMax = "10.0", EditCondition = "LightMountMode == EDungeonLightMountMode::WallMounted && bFillDarkZones"))
	float MaxUnlitDistanceTiles = 2.5f;

	/** Mount height as a fraction of WallHeight (0.65 = chest/head-high wall sconce). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting", meta = (ClampMin = "0.15", ClampMax = "0.98"))
	float LightMountHeightRatio = 0.65f;

	/** Distance in cm pushed inward from the inner wall face so sconces sit flush without clipping. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting", meta = (ClampMin = "-50.0", ClampMax = "100.0", EditCondition = "LightMountMode == EDungeonLightMountMode::WallMounted"))
	float LightWallOffset = 8.0f;

	/** Local offset (cm) from the mounted fixture to the default point light bulb/flame tip (+X faces into corridor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting")
	FVector LightEmissionOffset = FVector(18.0f, 0.0f, 18.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting")
	FLinearColor CorridorLightColor = FLinearColor(1.0f, 0.68f, 0.34f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting", meta = (ClampMin = "0.0", ClampMax = "25000.0"))
	float CorridorLightIntensity = 3500.0f;

	/** Attenuation radius as a multiple of TileSize. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting", meta = (ClampMin = "0.5", ClampMax = "10.0"))
	float LightAttenuationRadiusMultiplier = 2.4f;

	/** Point light source radius (cm) to soften harsh hotspots on adjacent walls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float LightSourceRadius = 18.0f;

	/** Whether corridor lights cast dynamic shadows (off by default for performance). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting")
	bool bCorridorLightsCastShadows = false;

	/** Distance culling for corridor lights (cm). 0 disables culling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Lighting", meta = (ClampMin = "0.0", ClampMax = "20000.0"))
	float LightMaxDrawDistance = 4500.0f;

	/** If true, missing Floor/Ceiling/Wall meshes automatically fall back to Engine BasicShapes scaled to TileSize. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Fallback")
	bool bUseEngineBasicShapesFallback = true;

	/** Populates default Engine BasicShapes fallback paths so the theme works in an empty project out of the box. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Theme|Fallback")
	void PopulateEngineBasicShapesDefaults();
};
