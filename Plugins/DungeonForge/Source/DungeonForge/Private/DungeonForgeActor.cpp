#include "DungeonForgeActor.h"
#include "DungeonForgeModule.h"
#include "DungeonLayoutSolver.h"
#include "DungeonOverrideVolume.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/PointLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

ADungeonForgeActor::ADungeonForgeActor()
{
	PrimaryActorTick.bCanEverTick = false;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	RootComponent = RootScene;

	auto MakeISMC = [this](const TCHAR* Name) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* Comp = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Comp->SetupAttachment(RootScene);
		Comp->SetMobility(EComponentMobility::Movable);
		return Comp;
	};

	FloorISMC = MakeISMC(TEXT("FloorISMC"));
	CeilingISMC = MakeISMC(TEXT("CeilingISMC"));
	WallISMC = MakeISMC(TEXT("WallISMC"));
	PillarISMC = MakeISMC(TEXT("PillarISMC"));
	DoorwayISMC = MakeISMC(TEXT("DoorwayISMC"));
	LightFixtureISMC = MakeISMC(TEXT("LightFixtureISMC"));
	LightFixtureISMC->SetCastShadow(false);

	CorridorLightMeshOverride.bAutoFitToTile = false;

	VisualizerComp = CreateDefaultSubobject<UDungeonVisualizerComponent>(TEXT("VisualizerComp"));
}

void ADungeonForgeActor::BeginPlay()
{
	Super::BeginPlay();

	if (bKeepISMCsAtRuntime)
	{
		bSpawnAsIndividualActors = false;
	}
	if (bRandomizeSeedOnBeginPlay)
	{
		Seed = FMath::RandRange(1, 9999999);
	}
	GenerateDungeon();
}

void ADungeonForgeActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
}

void ADungeonForgeActor::Destroyed()
{
	if (!GExitPurge)
	{
		UWorld* World = GetWorld();
		if (World && !World->bIsTearingDown)
		{
			ClearBossLights();
			ClearCorridorLights();
			ClearSpawnedAuxiliaryActors();
			ClearBakedActors();
		}
	}
	Super::Destroyed();
}

void ADungeonForgeActor::AttachSpawnedActor(AActor* Act) const
{
	if (!IsValid(Act) || !RootScene)
	{
		return;
	}
	Act->SetOwner(const_cast<ADungeonForgeActor*>(this));
	Act->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
}

#if WITH_EDITOR
void ADungeonForgeActor::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
	bool bHandledBossLight = false;
	const FName HeadPropName = PropertyChangedEvent.PropertyChain.GetHead() && PropertyChangedEvent.PropertyChain.GetHead()->GetValue()
		? PropertyChangedEvent.PropertyChain.GetHead()->GetValue()->GetFName()
		: NAME_None;

	if (HeadPropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, BossRooms))
	{
		bool bAppearanceChange = false;
		bool bRebuildChange = false;
		auto* Node = PropertyChangedEvent.PropertyChain.GetHead();
		while (Node)
		{
			if (const FProperty* Prop = Node->GetValue())
			{
				const FName Name = Prop->GetFName();
				if (Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightColor) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightIntensity) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightRadiusMultiplier) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightSourceRadius) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, bArenaLightsCastShadows) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossTorchColor) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossTorchIntensity) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossTorchRadiusMultiplier) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossTorchSourceRadius) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, bBossTorchesCastShadows))
				{
					bAppearanceChange = true;
				}
				else if (Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, bSpawnArenaLight) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, bSpawnQuadrantLights) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, bSpawnPerimeterWallTorches) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, PerimeterTorchIntervalTiles) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossLightActorOverride) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossLightMeshOverride) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossLightEmissionOffset) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightActorClass) ||
					Name == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightMeshOverride))
				{
					bRebuildChange = true;
				}
			}
			Node = Node->GetNextNode();
		}

		if (bRebuildChange)
		{
			bHandledBossLight = true;
			bBossLightHandledInChain = true;
			Super::PostEditChangeChainProperty(PropertyChangedEvent);
			bBossLightHandledInChain = false;
			RebuildBossLights();
			return;
		}
		if (bAppearanceChange)
		{
			bHandledBossLight = true;
			bBossLightHandledInChain = true;
			Super::PostEditChangeChainProperty(PropertyChangedEvent);
			bBossLightHandledInChain = false;
			ApplyBossLightingSettings();
			return;
		}
	}

	if (!bHandledBossLight)
	{
		Super::PostEditChangeChainProperty(PropertyChangedEvent);
	}
}

void ADungeonForgeActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (bBossLightHandledInChain || !PropertyChangedEvent.Property)
	{
		return;
	}

	const FName PropName = PropertyChangedEvent.GetPropertyName();
	const FName MemberPropName = PropertyChangedEvent.MemberProperty
		? PropertyChangedEvent.MemberProperty->GetFName()
		: NAME_None;

	if (PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, bShow3DGraphOverlay) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, bShowShortestPathOverlay))
	{
		return;
	}

	// Live-update lighting appearance without rebuilding geometry or respawning actors
	if (PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, CorridorLightColor) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, CorridorLightIntensity) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, LightAttenuationRadiusMultiplier) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, LightSourceRadius) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, bCorridorLightsCastShadows) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, LightMaxDrawDistance) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, bApplyLightOverridesToCustomActor) ||
		MemberPropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, CorridorLightColor))
	{
		ApplyLightingSettings();
		return;
	}

	// Rebuild only corridor lights & fixture meshes when placement or fixture assets change
	if (PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, bSpawnCorridorLights) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, bOverrideThemeLighting) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, LightMountMode) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, CorridorLightActorOverride) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, CorridorLightMeshOverride) ||
		MemberPropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, CorridorLightMeshOverride) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, LightIntervalInTiles) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, MinLightSpacingTiles) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, bFillDarkZones) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, MaxUnlitDistanceTiles) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, LightMountHeightRatio) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, LightWallOffset) ||
		PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, LightEmissionOffset) ||
		MemberPropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, LightEmissionOffset))
	{
		RebuildCorridorLights();
		return;
	}

	// Live-update boss room lighting appearance without rebuilding geometry
	if (MemberPropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, BossRooms))
	{
		if (PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightColor) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightIntensity) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightRadiusMultiplier) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightSourceRadius) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, bArenaLightsCastShadows) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossTorchColor) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossTorchIntensity) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossTorchRadiusMultiplier) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossTorchSourceRadius) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, bBossTorchesCastShadows))
		{
			ApplyBossLightingSettings();
			return;
		}
		if (PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, bSpawnArenaLight) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, bSpawnQuadrantLights) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, bSpawnPerimeterWallTorches) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossLightActorOverride) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossLightMeshOverride) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, BossLightEmissionOffset) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightActorClass) ||
			PropName == GET_MEMBER_NAME_CHECKED(FDungeonBossRoomConfig, ArenaLightMeshOverride))
		{
			RebuildBossLights();
			return;
		}
	}

	if (PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, ThemeAsset) &&
		!bAutoRegenerateInEditor && CachedLayout.GridSize > 0)
	{
		RebuildCorridorLights();
		RebuildBossLights();
		return;
	}

	// Toggling individual editable actors ON immediately bakes existing ISMCs without re-solving
	if (PropName == GET_MEMBER_NAME_CHECKED(ADungeonForgeActor, bSpawnAsIndividualActors) &&
		bSpawnAsIndividualActors && CachedLayout.GridSize > 0)
	{
		BakeToStaticMeshActors();
		return;
	}

	if (bAutoRegenerateInEditor)
	{
		GenerateDungeon();
	}
	else
	{
		SolveLayoutPreview();
	}
}

EDataValidationResult ADungeonForgeActor::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (GridSize % 2 == 0)
	{
		Context.AddWarning(FText::FromString(TEXT("GridSize is even; DungeonForge automatically rounds it up to the nearest odd size for symmetrical border walls.")));
	}

	if (bEnableBossRooms)
	{
		if (BossRooms.Num() == 0)
		{
			Context.AddWarning(FText::FromString(TEXT("bEnableBossRooms is checked, but BossRooms array is empty. Add at least one room entry or uncheck bEnableBossRooms for a normal maze.")));
		}
		else
		{
			for (int32 i = 0; i < BossRooms.Num(); ++i)
			{
				if (!BossRooms[i].HasAnyBossRepresentation())
				{
					Context.AddWarning(FText::FromString(FString::Printf(
						TEXT("BossRoom[%d] ('%s') has no BossActorClass, BossStaticMesh, or BossSkeletalMesh assigned. An empty arena will be carved."),
						i, *BossRooms[i].RoomName.ToString())));
				}
			}
		}
	}

	return Result;
}
#endif

FDungeonLayoutParams ADungeonForgeActor::BuildLayoutParams() const
{
	FDungeonLayoutParams Params;
	Params.GridSize = GridSize;
	Params.TileSize = TileSize;
	Params.WallHeight = WallHeight;
	Params.Seed = Seed;
	Params.TurnBias = TurnBias;
	Params.MaxStraightRun = MaxStraightRun;
	Params.LoopProbability = LoopProbability;
	Params.bEnableBossRooms = bEnableBossRooms && BossRooms.Num() > 0;

	// Non-destructive 3D ADungeonOverrideVolume scanning (BlockMazeCarving mode)
	if (UWorld* World = GetWorld())
	{
		const int32 RawGrid = FMath::Max(GridSize, 5);
		const int32 EffectiveGrid = (RawGrid % 2 == 0) ? (RawGrid + 1) : RawGrid;
		const FTransform& ActorXform = GetActorTransform();
		const FTransform InvXform = ActorXform.Inverse();
		const float ActorZ = ActorXform.GetLocation().Z;
		const FVector2D SampleOffsets[5] = {
			FVector2D(0.5f, 0.5f),
			FVector2D(0.15f, 0.15f),
			FVector2D(0.85f, 0.15f),
			FVector2D(0.15f, 0.85f),
			FVector2D(0.85f, 0.85f)
		};

		for (TActorIterator<ADungeonOverrideVolume> It(World); It; ++It)
		{
			const ADungeonOverrideVolume* Vol = *It;
			if (!IsValid(Vol) || Vol->OverrideMode != EDungeonOverrideVolumeMode::BlockMazeCarving)
			{
				continue;
			}

			const FBox WorldBounds = Vol->GetComponentsBoundingBox(true);
			if (!WorldBounds.IsValid)
			{
				continue;
			}

			// Skip volumes completely above or below the dungeon's vertical span
			if (WorldBounds.Max.Z < ActorZ || WorldBounds.Min.Z > ActorZ + WallHeight)
			{
				continue;
			}

			const float ClampedMidZ = FMath::Clamp(WorldBounds.GetCenter().Z, ActorZ, ActorZ + WallHeight);
			const FBox LocalBounds = WorldBounds.TransformBy(InvXform);
			const int32 MinX = FMath::Max(1, FMath::FloorToInt(LocalBounds.Min.X / TileSize));
			const int32 MaxX = FMath::Min(EffectiveGrid - 2, FMath::FloorToInt(LocalBounds.Max.X / TileSize));
			const int32 MinY = FMath::Max(1, FMath::FloorToInt(LocalBounds.Min.Y / TileSize));
			const int32 MaxY = FMath::Min(EffectiveGrid - 2, FMath::FloorToInt(LocalBounds.Max.Y / TileSize));

			for (int32 X = MinX; X <= MaxX; ++X)
			{
				for (int32 Y = MinY; Y <= MaxY; ++Y)
				{
					bool bInside = false;
					for (const FVector2D& Off : SampleOffsets)
					{
						const FVector WorldPt = ActorXform.TransformPosition(FVector((X + Off.X) * TileSize, (Y + Off.Y) * TileSize, 0.0f));
						if (Vol->EncompassesPoint(FVector(WorldPt.X, WorldPt.Y, ClampedMidZ)))
						{
							bInside = true;
							break;
						}
					}
					if (bInside)
					{
						Params.VolumeBlockedCells.Add(FIntPoint(X, Y));
					}
				}
			}
		}
	}

	if (Params.bEnableBossRooms)
	{
		for (const FDungeonBossRoomConfig& Cfg : BossRooms)
		{
			Params.RequestedArenaSizes.Add(Cfg.ArenaSizeInTiles);
			Params.RequestedArenaNames.Add(Cfg.RoomName);
		}
	}
	return Params;
}

bool ADungeonForgeActor::SolveLayoutPreview()
{
	return FDungeonLayoutSolver::Solve(BuildLayoutParams(), CachedLayout);
}

void ADungeonForgeActor::GenerateDungeon()
{
	const double TotalStart = FPlatformTime::Seconds();

	if (bEnableBossRooms && BossRooms.Num() == 0)
	{
		UE_LOG(LogDungeonForge, Warning, TEXT("DungeonForge: bEnableBossRooms is true but BossRooms array is empty — falling back to normal maze generation."));
	}

	ClearDungeon();

	if (!SolveLayoutPreview())
	{
		UE_LOG(LogDungeonForge, Error, TEXT("DungeonForge: Solver failed for Seed %d."), Seed);
		return;
	}

	const double MeshStart = FPlatformTime::Seconds();
	Build3DGeometry();
	SpawnCorridorLights();
	if (CachedLayout.bBossModeUsed)
	{
		SpawnBossEntitiesAndGates();
	}
	UpdateISMCTelemetry();
#if WITH_EDITOR
	if (bSpawnAsIndividualActors && GetWorld() && !GetWorld()->IsGameWorld())
	{
		BakeToStaticMeshActors();
	}
#endif
	const double EndSec = FPlatformTime::Seconds();

	CachedLayout.Stats.MeshBuildTimeMs = (EndSec - MeshStart) * 1000.0;
	CachedLayout.Stats.TotalTimeMs = (EndSec - TotalStart) * 1000.0;

	UE_LOG(LogDungeonForge, Log,
		TEXT("DungeonForge Generated (Seed=%d, Grid=%dx%d, BossMode=%s, Instances=%d, TotalMs=%.2f ms, Reachable=%s)"),
		CachedLayout.Seed,
		CachedLayout.GridSize,
		CachedLayout.GridSize,
		CachedLayout.bBossModeUsed ? TEXT("YES") : TEXT("NO"),
		CachedLayout.Stats.TotalISMInstances,
		CachedLayout.Stats.TotalTimeMs,
		CachedLayout.Stats.bStartToExitReachable ? TEXT("YES") : TEXT("NO"));
}

void ADungeonForgeActor::ClearDungeon()
{
	if (FloorISMC)   FloorISMC->ClearInstances();
	if (CeilingISMC) CeilingISMC->ClearInstances();
	if (WallISMC)    WallISMC->ClearInstances();
	if (PillarISMC)  PillarISMC->ClearInstances();
	if (DoorwayISMC) DoorwayISMC->ClearInstances();
	if (LightFixtureISMC) LightFixtureISMC->ClearInstances();

	for (UInstancedStaticMeshComponent* Comp : ExtraVariantISMCs)
	{
		if (Comp)
		{
			Comp->ClearInstances();
			Comp->DestroyComponent();
		}
	}
	ExtraVariantISMCs.Empty();

	ClearBossLights();
	ClearCorridorLights();
	ClearSpawnedAuxiliaryActors();
	ClearBakedActors();

	// Also clean up any legacy orphaned dynamic ISMCs from older saved maps
	TInlineComponentArray<UInstancedStaticMeshComponent*> AllISMCs(this);
	for (UInstancedStaticMeshComponent* Comp : AllISMCs)
	{
		if (Comp &&
			(Comp->ComponentHasTag(TEXT("DF_DecorativeWall")) ||
			 Comp->ComponentHasTag(TEXT("DF_Prop")) ||
			 Comp->ComponentHasTag(TEXT("DF_LightFixture"))))
		{
			Comp->ClearInstances();
			Comp->DestroyComponent();
		}
	}

	CachedBossConfigOrder.Empty();
	CachedLayout = FDungeonLayoutData();
}

void ADungeonForgeActor::ClearBossLights()
{
	for (UInstancedStaticMeshComponent* Comp : ExtraLightFixtureISMCs)
	{
		if (Comp)
		{
			Comp->ClearInstances();
			Comp->DestroyComponent();
		}
	}
	ExtraLightFixtureISMCs.Empty();

	UWorld* World = GetWorld();
	for (TWeakObjectPtr<AActor>& WeakAct : SpawnedBossLightActors)
	{
		if (AActor* Act = WeakAct.Get())
		{
			if (IsValid(Act))
			{
#if WITH_EDITOR
				if (World && !World->IsGameWorld())
				{
					World->EditorDestroyActor(Act, true);
					continue;
				}
#endif
				Act->Destroy();
			}
		}
	}
	SpawnedBossLightActors.Empty();
}

void ADungeonForgeActor::ClearCorridorLights()
{
	if (LightFixtureISMC)
	{
		LightFixtureISMC->ClearInstances();
	}

	UWorld* World = GetWorld();
	for (TWeakObjectPtr<AActor>& WeakAct : SpawnedLightActors)
	{
		if (AActor* Act = WeakAct.Get())
		{
			if (IsValid(Act))
			{
#if WITH_EDITOR
				if (World && !World->IsGameWorld())
				{
					World->EditorDestroyActor(Act, true);
					continue;
				}
#endif
				Act->Destroy();
			}
		}
	}
	SpawnedLightActors.Empty();
}

void ADungeonForgeActor::ClearSpawnedAuxiliaryActors()
{
	UWorld* World = GetWorld();
	for (TWeakObjectPtr<AActor>& WeakAct : SpawnedAuxiliaryActors)
	{
		if (AActor* Act = WeakAct.Get())
		{
			if (IsValid(Act))
			{
#if WITH_EDITOR
				if (World && !World->IsGameWorld())
				{
					World->EditorDestroyActor(Act, true);
					continue;
				}
#endif
				Act->Destroy();
			}
		}
	}
	SpawnedAuxiliaryActors.Empty();
}

void ADungeonForgeActor::RegenerateWithNewSeed()
{
	Seed = FMath::RandRange(1, 9999999);
	GenerateDungeon();
}

FDungeonMeshSlot ADungeonForgeActor::ResolveSlot(
	const FDungeonMeshSlot& ActorOverride,
	const FDungeonMeshSlot* ThemeSlot,
	const TCHAR* FallbackMeshPath) const
{
	if (ActorOverride.IsValid())
	{
		return ActorOverride;
	}
	if (ThemeSlot && ThemeSlot->IsValid())
	{
		return *ThemeSlot;
	}

	FDungeonMeshSlot Fallback;
	if (bUseEngineBasicShapesFallback && FallbackMeshPath != nullptr)
	{
		const bool bThemeAllowsFallback = !ThemeAsset || ThemeAsset->bUseEngineBasicShapesFallback;
		if (bThemeAllowsFallback)
		{
			Fallback.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FallbackMeshPath));
			Fallback.MaterialOverride = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
			Fallback.bAutoFitToTile = true;
			if (FCString::Strstr(FallbackMeshPath, TEXT("BasicShapes/Plane")) != nullptr)
			{
				Fallback.RotationOffset = FRotator(180.0f, 0.0f, 0.0f);
			}
		}
	}
	return Fallback;
}

UStaticMesh* ADungeonForgeActor::LoadMeshAndAssignISMC(UInstancedStaticMeshComponent* ISMC, const FDungeonMeshSlot& Slot) const
{
	if (!ISMC || !Slot.IsValid())
	{
		if (ISMC)
		{
			ISMC->EmptyOverrideMaterials();
			ISMC->SetStaticMesh(nullptr);
		}
		return nullptr;
	}

	UStaticMesh* LoadedMesh = Slot.Mesh.LoadSynchronous();
	ISMC->SetStaticMesh(LoadedMesh);

	if (LoadedMesh && !Slot.MaterialOverride.IsNull())
	{
		if (UMaterialInterface* Mat = Slot.MaterialOverride.LoadSynchronous())
		{
			ISMC->SetMaterial(0, Mat);
		}
	}
	else
	{
		// Clear stale fallback/previous material overrides so the mesh uses its own authored materials
		ISMC->EmptyOverrideMaterials();
	}
	return LoadedMesh;
}

FTransform ADungeonForgeActor::ComputeFittedTransform(
	const FDungeonMeshSlot& Slot,
	UStaticMesh* LoadedMesh,
	const FVector& BaseLocalPos,
	const FRotator& BaseRot,
	bool bIsFloor,
	bool bIsCeiling,
	bool bIsWall,
	bool bIsPillar) const
{
	FVector Scale = Slot.CustomScale;
	FVector PivotFix = FVector::ZeroVector;
	FRotator EffectiveRotOffset = Slot.RotationOffset;
	bool bCenterXYPivot = false;
	FVector LocalCenter = FVector::ZeroVector;

	if (Slot.bAutoFitToTile && LoadedMesh)
	{
		const FBox Box = LoadedMesh->GetBoundingBox();
		const FVector Size = Box.GetSize().ComponentMax(FVector(1.0f));
		const FVector MinBounds = Box.Min;
		LocalCenter = Box.GetCenter();

		if (bIsFloor)
		{
			Scale.X *= (TileSize / Size.X);
			Scale.Y *= (TileSize / Size.Y);
			// If thick solid block (like 100cm BasicShapes Cube), flatten slab to 20cm with top at Z=0
			if (Size.Z > 40.0f)
			{
				const float TargetThickness = 20.0f;
				Scale.Z *= (TargetThickness / Size.Z);
				PivotFix.Z = -(Box.Max.Z * Scale.Z);
			}
			else
			{
				PivotFix.Z = -(MinBounds.Z * Scale.Z);
			}
			bCenterXYPivot = true;
		}
		else if (bIsCeiling)
		{
			Scale.X *= (TileSize / Size.X);
			Scale.Y *= (TileSize / Size.Y);
			if (Size.Z > 40.0f)
			{
				const float TargetThickness = 20.0f;
				Scale.Z *= (TargetThickness / Size.Z);
			}
			PivotFix.Z = -(MinBounds.Z * Scale.Z);
			bCenterXYPivot = true;
		}
		else if (bIsWall)
		{
			// Support wall assets authored along either +X (default) or +Y (e.g. modular packs)
			const bool bWallAlongY = (Size.Y > Size.X * 1.5f);
			if (bWallAlongY)
			{
				Scale.Y *= (TileSize / Size.Y);
				if (Size.X >= 80.0f)
				{
					const float TargetWallThickness = FMath::Min(40.0f, TileSize * 0.10f);
					Scale.X *= (TargetWallThickness / Size.X);
				}
				EffectiveRotOffset.Yaw += 90.0f;
			}
			else
			{
				Scale.X *= (TileSize / Size.X);
				// Keep slender wall thickness even when using a 100cm cube fallback
				if (Size.Y >= 80.0f)
				{
					const float TargetWallThickness = FMath::Min(40.0f, TileSize * 0.10f);
					Scale.Y *= (TargetWallThickness / Size.Y);
				}
			}
			Scale.Z *= (WallHeight / Size.Z);
			PivotFix.Z = -(MinBounds.Z * Scale.Z);
			bCenterXYPivot = true;
		}
		else if (bIsPillar)
		{
			const float TargetPillarSize = FMath::Min(60.0f, TileSize * 0.15f);
			if (Size.X > TargetPillarSize * 1.2f)
			{
				Scale.X *= (TargetPillarSize / Size.X);
				Scale.Y *= (TargetPillarSize / Size.Y);
			}
			Scale.Z *= (WallHeight / Size.Z);
			PivotFix.Z = -(MinBounds.Z * Scale.Z);
			bCenterXYPivot = true;
		}
	}

	const FRotator FinalRot = BaseRot + EffectiveRotOffset;
	const FVector XYCenterFix = bCenterXYPivot
		? -FinalRot.RotateVector(FVector(LocalCenter.X * Scale.X, LocalCenter.Y * Scale.Y, 0.0f))
		: FVector::ZeroVector;
	const FVector FinalLoc = BaseLocalPos + PivotFix + XYCenterFix + FinalRot.RotateVector(Slot.LocationOffset);
	return FTransform(FinalRot, FinalLoc, Scale);
}

void ADungeonForgeActor::Build3DGeometry()
{
	const int32 N = CachedLayout.GridSize;
	const float FTile = TileSize;
	FRandomStream PropRng(CachedLayout.Seed + 991);

	const FDungeonMeshSlot FloorSlot = ResolveSlot(
		FloorOverride, ThemeAsset ? &ThemeAsset->FloorMesh : nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	const FDungeonMeshSlot CeilingSlot = ResolveSlot(
		CeilingOverride, ThemeAsset ? &ThemeAsset->CeilingMesh : nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	const FDungeonMeshSlot WallSlot = ResolveSlot(
		WallOverride, ThemeAsset ? &ThemeAsset->WallMesh : nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	const FDungeonMeshSlot PillarSlot = ResolveSlot(
		CornerPillarOverride, ThemeAsset ? &ThemeAsset->CornerPillarMesh : nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	const FDungeonMeshSlot DoorwaySlot = ResolveSlot(
		DoorwayOverride, ThemeAsset ? &ThemeAsset->DoorwayMesh : nullptr, nullptr);

	UStaticMesh* FloorMeshObj   = LoadMeshAndAssignISMC(FloorISMC, FloorSlot);
	UStaticMesh* CeilingMeshObj = LoadMeshAndAssignISMC(CeilingISMC, CeilingSlot);
	UStaticMesh* WallMeshObj    = LoadMeshAndAssignISMC(WallISMC, WallSlot);
	UStaticMesh* PillarMeshObj  = LoadMeshAndAssignISMC(PillarISMC, PillarSlot);
	UStaticMesh* DoorwayMeshObj = LoadMeshAndAssignISMC(DoorwayISMC, DoorwaySlot);

	// Prepare optional decorative wall variants
	const TArray<FDungeonMeshSlot>& DecSlots = (DecorativeWallOverrides.Num() > 0)
		? DecorativeWallOverrides
		: (ThemeAsset ? ThemeAsset->DecorativeWallVariants : TArray<FDungeonMeshSlot>());
	const float DecProb = (DecorativeWallOverrides.Num() > 0)
		? DecorativeWallProbability
		: (ThemeAsset ? ThemeAsset->DecorativeWallProbability : 0.0f);

	auto PickWeightedIndex = [](const TArray<FDungeonMeshSlot>& Slots, FRandomStream& Rng) -> int32
	{
		if (Slots.Num() <= 1)
		{
			return 0;
		}
		float TotalWeight = 0.0f;
		for (const FDungeonMeshSlot& S : Slots)
		{
			TotalWeight += FMath::Max(0.0f, S.SelectionWeight);
		}
		if (TotalWeight <= KINDA_SMALL_NUMBER)
		{
			return Rng.RandRange(0, Slots.Num() - 1);
		}
		float Roll = Rng.FRandRange(0.0f, TotalWeight);
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			Roll -= FMath::Max(0.0f, Slots[i].SelectionWeight);
			if (Roll <= 0.0f)
			{
				return i;
			}
		}
		return Slots.Num() - 1;
	};

	TArray<UInstancedStaticMeshComponent*> DecISMCs;
	TArray<UStaticMesh*> DecMeshes;
	TArray<FDungeonMeshSlot> ActiveDecSlots;
	for (int32 i = 0; i < DecSlots.Num(); ++i)
	{
		if (!DecSlots[i].IsValid()) continue;
		UInstancedStaticMeshComponent* Comp = NewObject<UInstancedStaticMeshComponent>(this);
		Comp->SetupAttachment(RootScene);
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->RegisterComponent();
		if (UStaticMesh* M = LoadMeshAndAssignISMC(Comp, DecSlots[i]))
		{
			Comp->ComponentTags.Add(TEXT("DF_DecorativeWall"));
			ExtraVariantISMCs.Add(Comp);
			DecISMCs.Add(Comp);
			DecMeshes.Add(M);
			ActiveDecSlots.Add(DecSlots[i]);
		}
		else
		{
			Comp->DestroyComponent();
		}
	}

	// Prepare optional dead-end props
	const TArray<FDungeonMeshSlot>& PropSlots = (PropOverrides.Num() > 0)
		? PropOverrides
		: (ThemeAsset ? ThemeAsset->DeadEndPropVariants : TArray<FDungeonMeshSlot>());
	const float PropProb = (PropOverrides.Num() > 0)
		? DeadEndPropProbability
		: (ThemeAsset ? ThemeAsset->DeadEndPropProbability : 0.0f);

	TArray<UInstancedStaticMeshComponent*> PropISMCs;
	TArray<UStaticMesh*> PropMeshes;
	TArray<FDungeonMeshSlot> ActivePropSlots;
	for (int32 i = 0; i < PropSlots.Num(); ++i)
	{
		if (!PropSlots[i].IsValid()) continue;
		UInstancedStaticMeshComponent* Comp = NewObject<UInstancedStaticMeshComponent>(this);
		Comp->SetupAttachment(RootScene);
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->RegisterComponent();
		if (UStaticMesh* M = LoadMeshAndAssignISMC(Comp, PropSlots[i]))
		{
			Comp->ComponentTags.Add(TEXT("DF_Prop"));
			ExtraVariantISMCs.Add(Comp);
			PropISMCs.Add(Comp);
			PropMeshes.Add(M);
			ActivePropSlots.Add(PropSlots[i]);
		}
		else
		{
			Comp->DestroyComponent();
		}
	}

	TSet<FIntPoint> PlacedPillarCorners;
	bool bOpenedMazeEntrance = false;

	// 1. Floor, Ceiling, Walls, Corner Pillars, and Dead-End Props
	for (int32 X = 0; X < N; ++X)
	{
		for (int32 Y = 0; Y < N; ++Y)
		{
			if (!CachedLayout.IsWalkable(X, Y))
			{
				continue;
			}

			const FVector CellCenter((X + 0.5f) * FTile, (Y + 0.5f) * FTile, 0.0f);
			if (IsWorldPointInsidePreserveVolume(GetActorTransform().TransformPosition(CellCenter)))
			{
				continue;
			}

			if (FloorMeshObj)
			{
				FloorISMC->AddInstance(ComputeFittedTransform(
					FloorSlot, FloorMeshObj, CellCenter, FRotator::ZeroRotator,
					true, false, false, false));
			}

			if (bSpawnCeiling && CeilingMeshObj)
			{
				const FVector CeilCenter = CellCenter + FVector(0.0f, 0.0f, WallHeight);
				CeilingISMC->AddInstance(ComputeFittedTransform(
					CeilingSlot, CeilingMeshObj, CeilCenter, FRotator::ZeroRotator,
					false, true, false, false));
			}

			// Helper for spawning walls along the 4 edges of walkable cell (X, Y)
			const EDungeonForgeCellType ThisCell = CachedLayout.GetCell(X, Y);
			auto TrySpawnWallEdge = [&](int32 NX, int32 NY, const FVector& EdgeLocalPos, const FRotator& EdgeRot)
			{
				if (CachedLayout.IsWalkable(NX, NY))
				{
					return;
				}
				if (IsWorldPointInsidePreserveVolume(GetActorTransform().TransformPosition(EdgeLocalPos)))
				{
					return;
				}

				// Open strictly 1 outer-perimeter wall segment at StartCell as the maze's single point of entry
				const bool bIsOuterBorderEdge = (NX == 0 || NX == N - 1 || NY == 0 || NY == N - 1);
				if (!bOpenedMazeEntrance && ThisCell == EDungeonForgeCellType::Start && bIsOuterBorderEdge)
				{
					bOpenedMazeEntrance = true;
					if (DoorwayMeshObj)
					{
						DoorwayISMC->AddInstance(ComputeFittedTransform(
							DoorwaySlot, DoorwayMeshObj, EdgeLocalPos, EdgeRot,
							false, false, true, false));
					}
					return;
				}

				// Decorative wall roll (only if variants exist & away from doors)
				const bool bAvoidDec = (ThisCell == EDungeonForgeCellType::BossDoorEnter ||
					ThisCell == EDungeonForgeCellType::BossDoorExit ||
					ThisCell == EDungeonForgeCellType::Start ||
					ThisCell == EDungeonForgeCellType::Exit);

				if (!bAvoidDec && DecISMCs.Num() > 0 && PropRng.FRand() < DecProb)
				{
					const int32 Pick = PickWeightedIndex(ActiveDecSlots, PropRng);
					DecISMCs[Pick]->AddInstance(ComputeFittedTransform(
						ActiveDecSlots[Pick], DecMeshes[Pick], EdgeLocalPos, EdgeRot,
						false, false, true, false));
				}
				else if (WallMeshObj)
				{
					WallISMC->AddInstance(ComputeFittedTransform(
						WallSlot, WallMeshObj, EdgeLocalPos, EdgeRot,
						false, false, true, false));
				}
			};

			// South (-Y) first so StartCell(1,1) opens cleanly at the bottom edge, then West/North/East
			TrySpawnWallEdge(X, Y - 1, CellCenter + FVector(0.0f, -FTile * 0.5f, 0.0f), FRotator(0.0f, 180.0f, 0.0f));
			TrySpawnWallEdge(X - 1, Y, CellCenter + FVector(-FTile * 0.5f, 0.0f, 0.0f), FRotator(0.0f, -90.0f, 0.0f));
			TrySpawnWallEdge(X, Y + 1, CellCenter + FVector(0.0f, +FTile * 0.5f, 0.0f), FRotator(0.0f, 0.0f, 0.0f));
			TrySpawnWallEdge(X + 1, Y, CellCenter + FVector(+FTile * 0.5f, 0.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f));

			// Doorway arch at Boss entrances/exits & Start/Exit if provided
			const EDungeonForgeCellType CellType = CachedLayout.GetCell(X, Y);
			if (DoorwayMeshObj &&
				(CellType == EDungeonForgeCellType::BossDoorEnter || CellType == EDungeonForgeCellType::BossDoorExit))
			{
				const bool bHorizDoor = CachedLayout.IsWalkable(X, Y + 1) && CachedLayout.IsWalkable(X, Y - 1);
				const FRotator DoorRot = bHorizDoor ? FRotator(0.0f, 0.0f, 0.0f) : FRotator(0.0f, 90.0f, 0.0f);
				DoorwayISMC->AddInstance(ComputeFittedTransform(
					DoorwaySlot, DoorwayMeshObj, CellCenter, DoorRot,
					false, false, true, false));
			}

			// Corner pillars at grid vertices (skip boss interiors so arenas remain spacious)
			if (PillarMeshObj && CellType != EDungeonForgeCellType::BossRoom)
			{
				const FIntPoint Corners[4] = {
					{X, Y}, {X + 1, Y}, {X, Y + 1}, {X + 1, Y + 1}
				};
				for (const FIntPoint& C : Corners)
				{
					if (!PlacedPillarCorners.Contains(C))
					{
						PlacedPillarCorners.Add(C);
						const FVector PillarPos(C.X * FTile, C.Y * FTile, 0.0f);
						PillarISMC->AddInstance(ComputeFittedTransform(
							PillarSlot, PillarMeshObj, PillarPos, FRotator::ZeroRotator,
							false, false, false, true));
					}
				}
			}

			// Dead-end props
			if (PropISMCs.Num() > 0 && CellType == EDungeonForgeCellType::Corridor)
			{
				int32 OpenCount = 0;
				const FIntPoint Dirs[4] = { {0,1},{0,-1},{1,0},{-1,0} };
				for (int32 d = 0; d < 4; ++d)
				{
					if (CachedLayout.IsWalkable(X + Dirs[d].X, Y + Dirs[d].Y)) OpenCount++;
				}
				if (OpenCount == 1 && PropRng.FRand() < PropProb)
				{
					const int32 Pick = PickWeightedIndex(ActivePropSlots, PropRng);
					const FRotator PropRot(0.0f, PropRng.RandRange(0, 3) * 90.0f, 0.0f);
					PropISMCs[Pick]->AddInstance(ComputeFittedTransform(
						ActivePropSlots[Pick], PropMeshes[Pick], CellCenter, PropRot,
						false, false, false, false));
				}
			}
		}
	}

	UpdateISMCTelemetry();

	// Optional Start & Exit Marker Meshes
	UWorld* World = GetWorld();
	auto SpawnMarkerMesh = [&](const FDungeonMeshSlot& Slot, const FIntPoint& Cell, const TCHAR* Label)
	{
		if (!World || !Slot.IsValid()) return;
		if (UStaticMesh* MeshObj = Slot.Mesh.LoadSynchronous())
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector WorldPos = GridToWorldCenter(Cell.X, Cell.Y, 0.0f) + Slot.LocationOffset;
			if (AStaticMeshActor* Marker = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), WorldPos, Slot.RotationOffset, Params))
			{
				Marker->GetStaticMeshComponent()->SetStaticMesh(MeshObj);
				Marker->GetStaticMeshComponent()->SetWorldScale3D(Slot.CustomScale);
				if (!Slot.MaterialOverride.IsNull())
				{
					if (UMaterialInterface* Mat = Slot.MaterialOverride.LoadSynchronous())
					{
						Marker->GetStaticMeshComponent()->SetMaterial(0, Mat);
					}
				}
#if WITH_EDITOR
				Marker->SetActorLabel(Label);
#endif
				AttachSpawnedActor(Marker);
				SpawnedAuxiliaryActors.Add(Marker);
			}
		}
	};

	const FDungeonMeshSlot StartSlot = ResolveSlot(StartMarkerOverride, ThemeAsset ? &ThemeAsset->StartMarkerMesh : nullptr, nullptr);
	const FDungeonMeshSlot ExitSlot  = ResolveSlot(ExitMarkerOverride,  ThemeAsset ? &ThemeAsset->ExitMarkerMesh  : nullptr, nullptr);
	SpawnMarkerMesh(StartSlot, CachedLayout.StartCell, TEXT("DungeonForge_StartMarker"));
	SpawnMarkerMesh(ExitSlot,  CachedLayout.ExitCell,  TEXT("DungeonForge_ExitMarker"));
}

float ADungeonForgeActor::GetEffectiveWallHalfThickness() const
{
	const float FallbackThickness = FMath::Min(40.0f, TileSize * 0.10f);
	if (!WallISMC || !WallISMC->GetStaticMesh())
	{
		return FallbackThickness * 0.5f;
	}

	const FDungeonMeshSlot WallSlot = ResolveSlot(
		WallOverride, ThemeAsset ? &ThemeAsset->WallMesh : nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	const FVector Size = WallISMC->GetStaticMesh()->GetBoundingBox().GetSize();
	FVector Scale = WallSlot.CustomScale;
	float EffectiveYaw = WallSlot.RotationOffset.Yaw;
	if (WallSlot.bAutoFitToTile)
	{
		const FVector SafeSize = Size.ComponentMax(FVector(1.0f));
		const bool bWallAlongY = (SafeSize.Y > SafeSize.X * 1.5f);
		if (bWallAlongY)
		{
			Scale.Y *= (TileSize / SafeSize.Y);
			if (Size.X >= 80.0f)
			{
				Scale.X *= (FallbackThickness / SafeSize.X);
			}
			EffectiveYaw += 90.0f;
		}
		else
		{
			Scale.X *= (TileSize / SafeSize.X);
			if (Size.Y >= 80.0f)
			{
				Scale.Y *= (FallbackThickness / SafeSize.Y);
			}
		}
	}
	const float ScaledX = FMath::Max(1.0f, Size.X * FMath::Abs(Scale.X));
	const float ScaledY = FMath::Max(1.0f, Size.Y * FMath::Abs(Scale.Y));
	const float YawRad = FMath::DegreesToRadians(EffectiveYaw);
	const float ProjectedThickness = FMath::Abs(FMath::Cos(YawRad)) * ScaledY + FMath::Abs(FMath::Sin(YawRad)) * ScaledX;
	return FMath::Clamp(ProjectedThickness, 1.0f, TileSize * 0.45f) * 0.5f;
}

bool ADungeonForgeActor::IsNearBossDoorway(const FVector& LocalPos, float MinDist) const
{
	const float MinDistSq = FMath::Square(MinDist);
	for (const FDungeonRoomBounds& Room : CachedLayout.Rooms)
	{
		const FVector EnterLocal((Room.EntranceDoorCell.X + 0.5f) * TileSize, (Room.EntranceDoorCell.Y + 0.5f) * TileSize, LocalPos.Z);
		const FVector ExitLocal((Room.ExitDoorCell.X + 0.5f) * TileSize, (Room.ExitDoorCell.Y + 0.5f) * TileSize, LocalPos.Z);
		if (FVector::DistSquared2D(LocalPos, EnterLocal) < MinDistSq ||
			FVector::DistSquared2D(LocalPos, ExitLocal) < MinDistSq)
		{
			return true;
		}
	}
	return false;
}

namespace DungeonForgeLightingInternal
{
	struct FResolvedLightConfig
	{
		EDungeonLightMountMode MountMode = EDungeonLightMountMode::WallMounted;
		TSubclassOf<AActor> CustomLightClass;
		FDungeonMeshSlot FixtureMeshSlot;
		bool bAllowDefaultLights = true;
		bool bApplyOverridesToCustomActor = true;
		int32 IntervalInTiles = 4;
		float MinSpacingTiles = 1.0f;
		bool bFillDarkZones = true;
		float MaxUnlitDistanceTiles = 2.5f;
		float MountHeightRatio = 0.65f;
		float WallOffset = 8.0f;
		FVector EmissionOffset = FVector(18.0f, 0.0f, 18.0f);
		FLinearColor Color = FLinearColor(1.0f, 0.68f, 0.34f, 1.0f);
		float Intensity = 3500.0f;
		float AttenuationRadiusMult = 2.4f;
		float SourceRadius = 18.0f;
		bool bCastShadows = false;
		float MaxDrawDistance = 4500.0f;
	};

	static FResolvedLightConfig ResolveLightConfig(const ADungeonForgeActor* Actor)
	{
		FResolvedLightConfig Cfg;
		const UDungeonThemeDataAsset* Theme = Actor->ThemeAsset;
		const bool bUseTheme = (Theme != nullptr && !Actor->bOverrideThemeLighting);

		if (bUseTheme)
		{
			Cfg.MountMode                    = Theme->LightMountMode;
			Cfg.bAllowDefaultLights          = Theme->bSpawnDefaultCorridorLights;
			Cfg.bApplyOverridesToCustomActor = Theme->bApplyLightOverridesToCustomActor;
			Cfg.IntervalInTiles              = Theme->LightIntervalInTiles;
			Cfg.MinSpacingTiles              = Theme->MinLightSpacingTiles;
			Cfg.bFillDarkZones               = Theme->bFillDarkZones;
			Cfg.MaxUnlitDistanceTiles        = Theme->MaxUnlitDistanceTiles;
			Cfg.MountHeightRatio             = Theme->LightMountHeightRatio;
			Cfg.WallOffset                   = Theme->LightWallOffset;
			Cfg.EmissionOffset               = Theme->LightEmissionOffset;
			Cfg.Color                        = Theme->CorridorLightColor;
			Cfg.Intensity                    = Theme->CorridorLightIntensity;
			Cfg.AttenuationRadiusMult        = Theme->LightAttenuationRadiusMultiplier;
			Cfg.SourceRadius                 = Theme->LightSourceRadius;
			Cfg.bCastShadows                 = Theme->bCorridorLightsCastShadows;
			Cfg.MaxDrawDistance              = Theme->LightMaxDrawDistance;
		}
		else
		{
			Cfg.MountMode                    = Actor->LightMountMode;
			Cfg.bAllowDefaultLights          = true;
			Cfg.bApplyOverridesToCustomActor = Actor->bApplyLightOverridesToCustomActor;
			Cfg.IntervalInTiles              = Actor->LightIntervalInTiles;
			Cfg.MinSpacingTiles              = Actor->MinLightSpacingTiles;
			Cfg.bFillDarkZones               = Actor->bFillDarkZones;
			Cfg.MaxUnlitDistanceTiles        = Actor->MaxUnlitDistanceTiles;
			Cfg.MountHeightRatio             = Actor->LightMountHeightRatio;
			Cfg.WallOffset                   = Actor->LightWallOffset;
			Cfg.EmissionOffset               = Actor->LightEmissionOffset;
			Cfg.Color                        = Actor->CorridorLightColor;
			Cfg.Intensity                    = Actor->CorridorLightIntensity;
			Cfg.AttenuationRadiusMult        = Actor->LightAttenuationRadiusMultiplier;
			Cfg.SourceRadius                 = Actor->LightSourceRadius;
			Cfg.bCastShadows                 = Actor->bCorridorLightsCastShadows;
			Cfg.MaxDrawDistance              = Actor->LightMaxDrawDistance;
		}

		// Explicit actor overrides for custom torch BP / fixture mesh always win
		Cfg.CustomLightClass = Actor->CorridorLightActorOverride
			? Actor->CorridorLightActorOverride
			: (Theme ? Theme->CorridorLightActorClass : nullptr);

		if (Actor->CorridorLightMeshOverride.IsValid())
		{
			Cfg.FixtureMeshSlot = Actor->CorridorLightMeshOverride;
		}
		else if (Theme && Theme->CorridorLightMesh.IsValid())
		{
			Cfg.FixtureMeshSlot = Theme->CorridorLightMesh;
		}

		return Cfg;
	}

	static void ApplySettingsToPointLight(UPointLightComponent* Comp, const FResolvedLightConfig& Cfg, float TileSize)
	{
		if (!Comp)
		{
			return;
		}
		Comp->bUseInverseSquaredFalloff = true;
		Comp->SetIntensity(Cfg.Intensity);
		Comp->SetLightColor(Cfg.Color);
		Comp->SetAttenuationRadius(TileSize * Cfg.AttenuationRadiusMult);
		Comp->SetSourceRadius(Cfg.SourceRadius);
		Comp->SetSoftSourceRadius(Cfg.SourceRadius * 0.75f);
		Comp->ShadowBias = 0.30f;
		Comp->ShadowSlopeBias = 0.30f;
		Comp->SetCastShadows(Cfg.bCastShadows);
		Comp->bCastVolumetricShadow = false;
		Comp->MaxDrawDistance = Cfg.MaxDrawDistance;
		Comp->MaxDistanceFadeRange = (Cfg.MaxDrawDistance > 0.0f) ? 500.0f : 0.0f;
		Comp->MarkRenderStateDirty();
	}
}

void ADungeonForgeActor::ApplyLightingSettings()
{
	const DungeonForgeLightingInternal::FResolvedLightConfig Cfg =
		DungeonForgeLightingInternal::ResolveLightConfig(this);

	for (const TWeakObjectPtr<AActor>& WeakAct : SpawnedLightActors)
	{
		AActor* Act = WeakAct.Get();
		if (!IsValid(Act))
		{
			continue;
		}

		const bool bIsDefaultPointLight = Act->IsA<APointLight>();
		if (!bIsDefaultPointLight && !Cfg.bApplyOverridesToCustomActor)
		{
			continue;
		}

		TArray<UPointLightComponent*> PointLights;
		Act->GetComponents<UPointLightComponent>(PointLights);
		for (UPointLightComponent* Comp : PointLights)
		{
			DungeonForgeLightingInternal::ApplySettingsToPointLight(Comp, Cfg, TileSize);
		}
	}
}

void ADungeonForgeActor::RebuildCorridorLights()
{
	ClearCorridorLights();
	ClearBakedLightFixtures(false);
	SpawnCorridorLights();
#if WITH_EDITOR
	if (bSpawnAsIndividualActors && GetWorld() && !GetWorld()->IsGameWorld())
	{
		BakeLightFixtureISMCs(false);
	}
#endif
	UpdateISMCTelemetry();
}

void ADungeonForgeActor::SpawnCorridorLights()
{
	UWorld* World = GetWorld();
	if (!World || !bSpawnCorridorLights || CachedLayout.GridSize <= 0)
	{
		return;
	}

	const DungeonForgeLightingInternal::FResolvedLightConfig Cfg =
		DungeonForgeLightingInternal::ResolveLightConfig(this);

	if (!Cfg.CustomLightClass && !Cfg.bAllowDefaultLights)
	{
		return;
	}

	// Load optional StaticMesh sconce/lamp fixture (used when no custom Blueprint actor class is assigned)
	UStaticMesh* FixtureMeshObj = nullptr;
	if (!Cfg.CustomLightClass && LightFixtureISMC && Cfg.FixtureMeshSlot.IsValid())
	{
		FixtureMeshObj = LoadMeshAndAssignISMC(LightFixtureISMC, Cfg.FixtureMeshSlot);
	}

	const FTransform& ActorXform = GetActorTransform();
	const float FTile = TileSize;
	const float MountZ = WallHeight * Cfg.MountHeightRatio;
	const float WallHalfT = GetEffectiveWallHalfThickness();
	const float InwardDist = WallHalfT + Cfg.WallOffset;
	const int32 N = CachedLayout.GridSize;

	TArray<FVector> PlacedLocalLocations;

	auto PlaceLightAt = [&](const FVector& MountLocalPos, const FRotator& LocalFacingRot, bool bUseEmissionOffset)
	{
		const FVector WorldMountPos = ActorXform.TransformPosition(MountLocalPos);
		if (IsWorldPointInsidePreserveVolume(WorldMountPos))
		{
			return;
		}

		const FRotator WorldRot = ActorXform.TransformRotation(LocalFacingRot.Quaternion()).Rotator();

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		if (Cfg.CustomLightClass)
		{
			if (AActor* Act = World->SpawnActor<AActor>(Cfg.CustomLightClass, WorldMountPos, WorldRot, Params))
			{
				Act->Tags.AddUnique(TEXT("DungeonForgeLight"));
#if WITH_EDITOR
				Act->SetFolderPath(FName(TEXT("DungeonForge_Lights")));
				Act->SetActorLabel(FString::Printf(TEXT("DF_Torch_%d"), SpawnedLightActors.Num() + 1));
#endif
				if (Cfg.bApplyOverridesToCustomActor)
				{
					TArray<UPointLightComponent*> PointLights;
					Act->GetComponents<UPointLightComponent>(PointLights);
					for (UPointLightComponent* Comp : PointLights)
					{
						DungeonForgeLightingInternal::ApplySettingsToPointLight(Comp, Cfg, TileSize);
					}
				}
				AttachSpawnedActor(Act);
				SpawnedLightActors.Add(Act);
				PlacedLocalLocations.Add(MountLocalPos);
			}
			return;
		}

		// Optional StaticMesh fixture rendered via ISMC (uses authored CustomScale rather than TileSize auto-fit)
		if (FixtureMeshObj && LightFixtureISMC)
		{
			const FRotator MeshLocalRot = LocalFacingRot + Cfg.FixtureMeshSlot.RotationOffset;
			const FVector MeshLocalPos = MountLocalPos + MeshLocalRot.RotateVector(Cfg.FixtureMeshSlot.LocationOffset);
			LightFixtureISMC->AddInstance(FTransform(MeshLocalRot, MeshLocalPos, Cfg.FixtureMeshSlot.CustomScale));
		}

		const FVector LightLocalPos = bUseEmissionOffset
			? (MountLocalPos + LocalFacingRot.RotateVector(Cfg.EmissionOffset))
			: MountLocalPos;
		const FVector LightWorldPos = ActorXform.TransformPosition(LightLocalPos);

		if (APointLight* PtLight = World->SpawnActor<APointLight>(APointLight::StaticClass(), LightWorldPos, WorldRot, Params))
		{
			PtLight->SetMobility(EComponentMobility::Movable);
			PtLight->Tags.AddUnique(TEXT("DungeonForgeLight"));
#if WITH_EDITOR
			PtLight->SetFolderPath(FName(TEXT("DungeonForge_Lights")));
			PtLight->SetActorLabel(FString::Printf(
				TEXT("%s_%d"),
				(Cfg.MountMode == EDungeonLightMountMode::WallMounted) ? TEXT("DF_Torch") : TEXT("DF_Light"),
				SpawnedLightActors.Num() + 1));
#endif
			DungeonForgeLightingInternal::ApplySettingsToPointLight(PtLight->PointLightComponent, Cfg, TileSize);
			AttachSpawnedActor(PtLight);
			SpawnedLightActors.Add(PtLight);
			PlacedLocalLocations.Add(MountLocalPos);
		}
	};

	if (Cfg.MountMode == EDungeonLightMountMode::CeilingCenter)
	{
		const int32 Step = FMath::Max(1, Cfg.IntervalInTiles);
		for (int32 X = 1; X < N - 1; X += Step)
		{
			for (int32 Y = 1; Y < N - 1; Y += Step)
			{
				if (CachedLayout.GetCell(X, Y) != EDungeonForgeCellType::Corridor)
				{
					continue;
				}
				const FVector LocalPos((X + 0.5f) * FTile, (Y + 0.5f) * FTile, MountZ);
				PlaceLightAt(LocalPos, FRotator::ZeroRotator, FixtureMeshObj != nullptr);
			}
		}
		return;
	}

	// WallMounted (two-pass alternating wall placement with dark-zone fill)
	const float MinSpacingSq = FMath::Square(FMath::Max(0.1f, Cfg.MinSpacingTiles * FTile));
	const float DoorClearance = FTile * 0.85f;
	const bool bUseEmissionOffset = true;

	auto TryPlaceWallTorch = [&](const FVector& LocalPos, const FRotator& FacingRot) -> bool
	{
		if (IsNearBossDoorway(LocalPos, DoorClearance))
		{
			return false;
		}
		for (const FVector& Existing : PlacedLocalLocations)
		{
			if (FVector::DistSquared2D(LocalPos, Existing) < MinSpacingSq)
			{
				return false;
			}
		}
		PlaceLightAt(LocalPos, FacingRot, bUseEmissionOffset);
		return true;
	};

	// Pass 1: Alternating solid walls along corridors
	for (int32 Y = 1; Y < N - 1; ++Y)
	{
		for (int32 X = 1; X < N - 1; ++X)
		{
			if (CachedLayout.GetCell(X, Y) != EDungeonForgeCellType::Corridor)
			{
				continue;
			}

			// South wall (facing North / +Y, Yaw = 90)
			if (!CachedLayout.IsWalkable(X, Y - 1) && (X % 2 == 0))
			{
				TryPlaceWallTorch(FVector((X + 0.5f) * FTile, Y * FTile + InwardDist, MountZ), FRotator(0.0f, 90.0f, 0.0f));
			}
			// North wall (facing South / -Y, Yaw = -90)
			if (!CachedLayout.IsWalkable(X, Y + 1) && (X % 2 == 1))
			{
				TryPlaceWallTorch(FVector((X + 0.5f) * FTile, (Y + 1) * FTile - InwardDist, MountZ), FRotator(0.0f, -90.0f, 0.0f));
			}
			// West wall (facing East / +X, Yaw = 0)
			if (!CachedLayout.IsWalkable(X - 1, Y) && (Y % 2 == 0))
			{
				TryPlaceWallTorch(FVector(X * FTile + InwardDist, (Y + 0.5f) * FTile, MountZ), FRotator(0.0f, 0.0f, 0.0f));
			}
			// East wall (facing West / -X, Yaw = 180)
			if (!CachedLayout.IsWalkable(X + 1, Y) && (Y % 2 == 1))
			{
				TryPlaceWallTorch(FVector((X + 1) * FTile - InwardDist, (Y + 0.5f) * FTile, MountZ), FRotator(0.0f, 180.0f, 0.0f));
			}
		}
	}

	// Pass 2: Dark-zone elimination
	if (Cfg.bFillDarkZones)
	{
		const float MaxUnlitSq = FMath::Square(FMath::Max(1.0f, Cfg.MaxUnlitDistanceTiles * FTile));
		for (int32 Y = 1; Y < N - 1; ++Y)
		{
			for (int32 X = 1; X < N - 1; ++X)
			{
				if (CachedLayout.GetCell(X, Y) != EDungeonForgeCellType::Corridor)
				{
					continue;
				}
				const FVector CellCenter((X + 0.5f) * FTile, (Y + 0.5f) * FTile, MountZ);
				bool bHasLightNearby = false;
				for (const FVector& Existing : PlacedLocalLocations)
				{
					if (FVector::DistSquared2D(CellCenter, Existing) < MaxUnlitSq)
					{
						bHasLightNearby = true;
						break;
					}
				}
				if (!bHasLightNearby)
				{
					if (!CachedLayout.IsWalkable(X, Y - 1))
					{
						TryPlaceWallTorch(FVector((X + 0.5f) * FTile, Y * FTile + InwardDist, MountZ), FRotator(0.0f, 90.0f, 0.0f));
					}
					else if (!CachedLayout.IsWalkable(X, Y + 1))
					{
						TryPlaceWallTorch(FVector((X + 0.5f) * FTile, (Y + 1) * FTile - InwardDist, MountZ), FRotator(0.0f, -90.0f, 0.0f));
					}
					else if (!CachedLayout.IsWalkable(X - 1, Y))
					{
						TryPlaceWallTorch(FVector(X * FTile + InwardDist, (Y + 0.5f) * FTile, MountZ), FRotator(0.0f, 0.0f, 0.0f));
					}
					else if (!CachedLayout.IsWalkable(X + 1, Y))
					{
						TryPlaceWallTorch(FVector((X + 1) * FTile - InwardDist, (Y + 0.5f) * FTile, MountZ), FRotator(0.0f, 180.0f, 0.0f));
					}
				}
			}
		}
	}
}

UInstancedStaticMeshComponent* ADungeonForgeActor::GetOrCreateFixtureISMC(const FDungeonMeshSlot& Slot, UStaticMesh*& OutMesh)
{
	OutMesh = nullptr;
	if (!Slot.IsValid())
	{
		return nullptr;
	}

	UStaticMesh* MeshObj = Slot.Mesh.LoadSynchronous();
	if (!MeshObj)
	{
		return nullptr;
	}
	UMaterialInterface* MatObj = Slot.MaterialOverride.IsNull() ? nullptr : Slot.MaterialOverride.LoadSynchronous();

	for (UInstancedStaticMeshComponent* Existing : ExtraLightFixtureISMCs)
	{
		if (Existing && Existing->GetStaticMesh() == MeshObj && Existing->GetMaterial(0) == MatObj)
		{
			OutMesh = MeshObj;
			return Existing;
		}
	}

	UInstancedStaticMeshComponent* NewComp = NewObject<UInstancedStaticMeshComponent>(this);
	NewComp->SetupAttachment(RootScene);
	NewComp->SetMobility(EComponentMobility::Movable);
	NewComp->SetCastShadow(false);
	NewComp->SetStaticMesh(MeshObj);
	if (MatObj)
	{
		NewComp->SetMaterial(0, MatObj);
	}
	NewComp->ComponentTags.Add(TEXT("DF_LightFixture"));
	NewComp->RegisterComponent();
	ExtraLightFixtureISMCs.Add(NewComp);
	OutMesh = MeshObj;
	return NewComp;
}

void ADungeonForgeActor::SpawnBossRoomLights(const FDungeonRoomBounds& Bounds, const FDungeonBossRoomConfig& Cfg, int32 RoomIdx)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const DungeonForgeLightingInternal::FResolvedLightConfig BaseCfg =
		DungeonForgeLightingInternal::ResolveLightConfig(this);
	const FTransform& ActorXform = GetActorTransform();
	const float FTile = TileSize;
	const float WallHalfT = GetEffectiveWallHalfThickness();
	const float InwardDist = WallHalfT + BaseCfg.WallOffset;
	const float TorchMountZ = WallHeight * BaseCfg.MountHeightRatio;
	const FName RoomTag(*FString::Printf(TEXT("BossRoom_%d"), RoomIdx));
	const FString FolderName = TEXT("DungeonForge_BossLights");

	auto ApplyPointLightValues = [&](UPointLightComponent* Comp, const FLinearColor& Color, float Intensity, float Radius, float SourceRadius, bool bShadows)
	{
		if (!Comp) return;
		Comp->bUseInverseSquaredFalloff = true;
		Comp->SetIntensity(Intensity);
		Comp->SetLightColor(Color);
		Comp->SetAttenuationRadius(Radius);
		Comp->SetSourceRadius(SourceRadius);
		Comp->SetSoftSourceRadius(SourceRadius * 0.75f);
		Comp->ShadowBias = 0.30f;
		Comp->ShadowSlopeBias = 0.30f;
		Comp->SetCastShadows(bShadows);
		Comp->bCastVolumetricShadow = false;
		Comp->MaxDrawDistance = BaseCfg.MaxDrawDistance;
		Comp->MaxDistanceFadeRange = (BaseCfg.MaxDrawDistance > 0.0f) ? 500.0f : 0.0f;
		Comp->MarkRenderStateDirty();
	};

	const float BossTorchRadius = FTile * Cfg.BossTorchRadiusMultiplier;
	const float ArenaRadius = FTile * FMath::Max(3, Bounds.Width) * Cfg.ArenaLightRadiusMultiplier;

	// 1. Perimeter Wall-Mounted Torches (all 4 solid walls, skipping doorways)
	if (Cfg.bSpawnPerimeterWallTorches)
	{
		TSubclassOf<AActor> TorchClass = Cfg.BossLightActorOverride
			? Cfg.BossLightActorOverride
			: BaseCfg.CustomLightClass;

		FDungeonMeshSlot TorchMeshSlot = Cfg.BossLightMeshOverride.IsValid()
			? Cfg.BossLightMeshOverride
			: BaseCfg.FixtureMeshSlot;

		UStaticMesh* TorchFixtureMesh = nullptr;
		UInstancedStaticMeshComponent* TorchFixtureISMC = nullptr;
		if (!TorchClass && TorchMeshSlot.IsValid())
		{
			TorchFixtureISMC = GetOrCreateFixtureISMC(TorchMeshSlot, TorchFixtureMesh);
		}

		const FVector EnterLocal((Bounds.EntranceDoorCell.X + 0.5f) * FTile, (Bounds.EntranceDoorCell.Y + 0.5f) * FTile, TorchMountZ);
		const FVector ExitLocal((Bounds.ExitDoorCell.X + 0.5f) * FTile, (Bounds.ExitDoorCell.Y + 0.5f) * FTile, TorchMountZ);
		const float DoorClearSq = FMath::Square(FTile * 0.90f);
		int32 TorchCounter = 0;

		auto TrySpawnBossTorch = [&](const FVector& LocalMount, const FRotator& FacingRot)
		{
			if (FVector::DistSquared2D(LocalMount, EnterLocal) < DoorClearSq ||
				FVector::DistSquared2D(LocalMount, ExitLocal) < DoorClearSq)
			{
				return;
			}

			const FVector WorldMount = ActorXform.TransformPosition(LocalMount);
			if (IsWorldPointInsidePreserveVolume(WorldMount))
			{
				return;
			}

			const FRotator WorldRot = ActorXform.TransformRotation(FacingRot.Quaternion()).Rotator();
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			TorchCounter++;

			if (TorchClass)
			{
				if (AActor* Act = World->SpawnActor<AActor>(TorchClass, WorldMount, WorldRot, Params))
				{
					Act->Tags.AddUnique(TEXT("DungeonForgeBossLight"));
					Act->Tags.AddUnique(RoomTag);
					Act->Tags.AddUnique(TEXT("BossTorch"));
#if WITH_EDITOR
					Act->SetFolderPath(FName(*FolderName));
					Act->SetActorLabel(FString::Printf(TEXT("DF_Boss%d_Torch_%d"), RoomIdx + 1, TorchCounter));
#endif
					if (BaseCfg.bApplyOverridesToCustomActor)
					{
						TArray<UPointLightComponent*> PointLights;
						Act->GetComponents<UPointLightComponent>(PointLights);
						for (UPointLightComponent* Comp : PointLights)
						{
							ApplyPointLightValues(Comp, Cfg.BossTorchColor, Cfg.BossTorchIntensity, BossTorchRadius, Cfg.BossTorchSourceRadius, Cfg.bBossTorchesCastShadows);
						}
					}
					AttachSpawnedActor(Act);
					SpawnedBossLightActors.Add(Act);
				}
				return;
			}

			if (TorchFixtureISMC && TorchFixtureMesh)
			{
				const FRotator MeshRot = FacingRot + TorchMeshSlot.RotationOffset;
				const FVector MeshPos = LocalMount + MeshRot.RotateVector(TorchMeshSlot.LocationOffset);
				TorchFixtureISMC->AddInstance(FTransform(MeshRot, MeshPos, TorchMeshSlot.CustomScale));
			}

			const FVector LightWorld = ActorXform.TransformPosition(LocalMount + FacingRot.RotateVector(Cfg.BossLightEmissionOffset));
			if (APointLight* PtLight = World->SpawnActor<APointLight>(APointLight::StaticClass(), LightWorld, WorldRot, Params))
			{
				PtLight->SetMobility(EComponentMobility::Movable);
				PtLight->Tags.AddUnique(TEXT("DungeonForgeBossLight"));
				PtLight->Tags.AddUnique(RoomTag);
				PtLight->Tags.AddUnique(TEXT("BossTorch"));
#if WITH_EDITOR
				PtLight->SetFolderPath(FName(*FolderName));
				PtLight->SetActorLabel(FString::Printf(TEXT("DF_Boss%d_Torch_%d"), RoomIdx + 1, TorchCounter));
#endif
				ApplyPointLightValues(PtLight->PointLightComponent, Cfg.BossTorchColor, Cfg.BossTorchIntensity, BossTorchRadius, Cfg.BossTorchSourceRadius, Cfg.bBossTorchesCastShadows);
				AttachSpawnedActor(PtLight);
				SpawnedBossLightActors.Add(PtLight);
			}
		};

		const int32 TorchStep = FMath::Max(1, Cfg.PerimeterTorchIntervalTiles);

		// South wall (+Y inward, Yaw 90) & North wall (-Y inward, Yaw -90)
		for (int32 X = Bounds.OriginX; X < Bounds.OriginX + Bounds.Width; ++X)
		{
			if ((X - Bounds.OriginX) % TorchStep != 0)
			{
				continue;
			}
			if (!CachedLayout.IsWalkable(X, Bounds.OriginY - 1))
			{
				TrySpawnBossTorch(FVector((X + 0.5f) * FTile, Bounds.OriginY * FTile + InwardDist, TorchMountZ), FRotator(0.0f, 90.0f, 0.0f));
			}
			if (!CachedLayout.IsWalkable(X, Bounds.OriginY + Bounds.Height))
			{
				TrySpawnBossTorch(FVector((X + 0.5f) * FTile, (Bounds.OriginY + Bounds.Height) * FTile - InwardDist, TorchMountZ), FRotator(0.0f, -90.0f, 0.0f));
			}
		}

		// West wall (+X inward, Yaw 0) & East wall (-X inward, Yaw 180)
		for (int32 Y = Bounds.OriginY; Y < Bounds.OriginY + Bounds.Height; ++Y)
		{
			if ((Y - Bounds.OriginY) % TorchStep != 0)
			{
				continue;
			}
			if (!CachedLayout.IsWalkable(Bounds.OriginX - 1, Y))
			{
				TrySpawnBossTorch(FVector(Bounds.OriginX * FTile + InwardDist, (Y + 0.5f) * FTile, TorchMountZ), FRotator(0.0f, 0.0f, 0.0f));
			}
			if (!CachedLayout.IsWalkable(Bounds.OriginX + Bounds.Width, Y))
			{
				TrySpawnBossTorch(FVector((Bounds.OriginX + Bounds.Width) * FTile - InwardDist, (Y + 0.5f) * FTile, TorchMountZ), FRotator(0.0f, 180.0f, 0.0f));
			}
		}
	}

	// 2. Central Grand Vault Illuminator + 4 Quadrant Arena Lights
	if (Cfg.bSpawnArenaLight)
	{
		const FVector CenterLocal((Bounds.CenterCell.X + 0.5f) * FTile, (Bounds.CenterCell.Y + 0.5f) * FTile, 0.0f);
		auto SpawnArenaSource = [&](const FVector& LocalPos, float Intensity, float Radius, float SourceRadius, FName RoleTag, const FString& Label, bool bAllowCenterFixture)
		{
			const FVector WorldPos = ActorXform.TransformPosition(LocalPos);
			if (IsWorldPointInsidePreserveVolume(WorldPos))
			{
				return;
			}

			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

			if (Cfg.ArenaLightActorClass)
			{
				if (AActor* Act = World->SpawnActor<AActor>(Cfg.ArenaLightActorClass, WorldPos, ActorXform.Rotator(), Params))
				{
					Act->Tags.AddUnique(TEXT("DungeonForgeBossLight"));
					Act->Tags.AddUnique(RoomTag);
					Act->Tags.AddUnique(RoleTag);
#if WITH_EDITOR
					Act->SetFolderPath(FName(*FolderName));
					Act->SetActorLabel(Label);
#endif
					if (BaseCfg.bApplyOverridesToCustomActor)
					{
						TArray<UPointLightComponent*> PointLights;
						Act->GetComponents<UPointLightComponent>(PointLights);
						for (UPointLightComponent* Comp : PointLights)
						{
							ApplyPointLightValues(Comp, Cfg.ArenaLightColor, Intensity, Radius, SourceRadius, Cfg.bArenaLightsCastShadows);
						}
					}
					AttachSpawnedActor(Act);
					SpawnedBossLightActors.Add(Act);
				}
				return;
			}

			if (bAllowCenterFixture && Cfg.ArenaLightMeshOverride.IsValid())
			{
				UStaticMesh* FixtureMesh = nullptr;
				if (UInstancedStaticMeshComponent* FixtureISMC = GetOrCreateFixtureISMC(Cfg.ArenaLightMeshOverride, FixtureMesh))
				{
					const FRotator MeshRot = Cfg.ArenaLightMeshOverride.RotationOffset;
					const FVector MeshPos = LocalPos + MeshRot.RotateVector(Cfg.ArenaLightMeshOverride.LocationOffset);
					FixtureISMC->AddInstance(FTransform(MeshRot, MeshPos, Cfg.ArenaLightMeshOverride.CustomScale));
				}
			}

			if (APointLight* ArenaLight = World->SpawnActor<APointLight>(APointLight::StaticClass(), WorldPos, FRotator::ZeroRotator, Params))
			{
				ArenaLight->SetMobility(EComponentMobility::Movable);
				ArenaLight->Tags.AddUnique(TEXT("DungeonForgeBossLight"));
				ArenaLight->Tags.AddUnique(RoomTag);
				ArenaLight->Tags.AddUnique(RoleTag);
#if WITH_EDITOR
				ArenaLight->SetFolderPath(FName(*FolderName));
				ArenaLight->SetActorLabel(Label);
#endif
				ApplyPointLightValues(ArenaLight->PointLightComponent, Cfg.ArenaLightColor, Intensity, Radius, SourceRadius, Cfg.bArenaLightsCastShadows);
				AttachSpawnedActor(ArenaLight);
				SpawnedBossLightActors.Add(ArenaLight);
			}
		};

		// Central Grand Vault Illuminator
		SpawnArenaSource(
			CenterLocal + FVector(0.0f, 0.0f, WallHeight * 0.88f),
			Cfg.ArenaLightIntensity,
			ArenaRadius,
			Cfg.ArenaLightSourceRadius,
			TEXT("BossCenterLight"),
			FString::Printf(TEXT("DF_Boss%d_CenterLight"), RoomIdx + 1),
			true);

		// Four Quadrant Arena Fill Lights (scaled proportionally to arena width)
		if (Cfg.bSpawnQuadrantLights)
		{
			const float QOffset = Bounds.Width * FTile * 0.28f;
			const float QuadZ = WallHeight * 0.70f;
			const FVector QuadOffsets[4] = {
				FVector(-QOffset, -QOffset, QuadZ),
				FVector(+QOffset, -QOffset, QuadZ),
				FVector(-QOffset, +QOffset, QuadZ),
				FVector(+QOffset, +QOffset, QuadZ)
			};
			for (int32 q = 0; q < 4; ++q)
			{
				SpawnArenaSource(
					CenterLocal + QuadOffsets[q],
					Cfg.ArenaLightIntensity * 0.45f,
					ArenaRadius * 0.75f,
					Cfg.ArenaLightSourceRadius * 0.75f,
					TEXT("BossQuadLight"),
					FString::Printf(TEXT("DF_Boss%d_QuadLight_%d"), RoomIdx + 1, q + 1),
					false);
			}
		}
	}
}

void ADungeonForgeActor::ApplyBossLightingSettings()
{
	if (BossRooms.Num() == 0 || CachedLayout.Rooms.Num() == 0)
	{
		return;
	}

	const DungeonForgeLightingInternal::FResolvedLightConfig BaseCfg =
		DungeonForgeLightingInternal::ResolveLightConfig(this);

	for (const TWeakObjectPtr<AActor>& WeakAct : SpawnedBossLightActors)
	{
		AActor* Act = WeakAct.Get();
		if (!IsValid(Act)) continue;
		if (!Act->IsA<APointLight>() && !BaseCfg.bApplyOverridesToCustomActor) continue;

		int32 MatchedRoomIdx = INDEX_NONE;
		for (int32 r = 0; r < CachedLayout.Rooms.Num(); ++r)
		{
			const FName RoomTag(*FString::Printf(TEXT("BossRoom_%d"), r));
			if (Act->ActorHasTag(RoomTag))
			{
				MatchedRoomIdx = r;
				break;
			}
		}
		if (MatchedRoomIdx == INDEX_NONE) continue;

		const int32 ConfigIdx = CachedBossConfigOrder.IsValidIndex(MatchedRoomIdx)
			? CachedBossConfigOrder[MatchedRoomIdx]
			: (MatchedRoomIdx % BossRooms.Num());
		if (!BossRooms.IsValidIndex(ConfigIdx)) continue;

		const FDungeonBossRoomConfig& Cfg = BossRooms[ConfigIdx];
		const FDungeonRoomBounds& Bounds = CachedLayout.Rooms[MatchedRoomIdx];

		FLinearColor Color = Cfg.ArenaLightColor;
		float Intensity = Cfg.ArenaLightIntensity;
		float Radius = TileSize * FMath::Max(3, Bounds.Width) * Cfg.ArenaLightRadiusMultiplier;
		float SourceRadius = Cfg.ArenaLightSourceRadius;
		bool bShadows = Cfg.bArenaLightsCastShadows;

		if (Act->ActorHasTag(TEXT("BossTorch")))
		{
			Color = Cfg.BossTorchColor;
			Intensity = Cfg.BossTorchIntensity;
			Radius = TileSize * Cfg.BossTorchRadiusMultiplier;
			SourceRadius = Cfg.BossTorchSourceRadius;
			bShadows = Cfg.bBossTorchesCastShadows;
		}
		else if (Act->ActorHasTag(TEXT("BossQuadLight")))
		{
			Intensity *= 0.45f;
			Radius *= 0.75f;
			SourceRadius *= 0.75f;
		}

		TArray<UPointLightComponent*> PointLights;
		Act->GetComponents<UPointLightComponent>(PointLights);
		for (UPointLightComponent* Comp : PointLights)
		{
			if (!Comp) continue;
			Comp->SetIntensity(Intensity);
			Comp->SetLightColor(Color);
			Comp->SetAttenuationRadius(Radius);
			Comp->SetSourceRadius(SourceRadius);
			Comp->SetSoftSourceRadius(SourceRadius * 0.75f);
			Comp->SetCastShadows(bShadows);
			Comp->MaxDrawDistance = BaseCfg.MaxDrawDistance;
			Comp->MaxDistanceFadeRange = (BaseCfg.MaxDrawDistance > 0.0f) ? 500.0f : 0.0f;
			Comp->MarkRenderStateDirty();
		}
	}
}

void ADungeonForgeActor::RebuildBossLights()
{
	ClearBossLights();
	ClearBakedLightFixtures(true);
	if (BossRooms.Num() == 0 || CachedLayout.Rooms.Num() == 0)
	{
		return;
	}
	for (int32 r = 0; r < CachedLayout.Rooms.Num(); ++r)
	{
		const int32 ConfigIdx = CachedBossConfigOrder.IsValidIndex(r)
			? CachedBossConfigOrder[r]
			: (r % BossRooms.Num());
		if (BossRooms.IsValidIndex(ConfigIdx))
		{
			SpawnBossRoomLights(CachedLayout.Rooms[r], BossRooms[ConfigIdx], r);
		}
	}
#if WITH_EDITOR
	if (bSpawnAsIndividualActors && GetWorld() && !GetWorld()->IsGameWorld())
	{
		BakeLightFixtureISMCs(true);
	}
#endif
	UpdateISMCTelemetry();
}

void ADungeonForgeActor::SpawnBossEntitiesAndGates()
{
	UWorld* World = GetWorld();
	if (!World || BossRooms.Num() == 0)
	{
		return;
	}

	ClearBossLights();
	CachedBossConfigOrder.Empty();

	TArray<int32> Order;
	for (int32 i = 0; i < BossRooms.Num(); ++i) Order.Add(i);

	if (bShuffleBossOrder)
	{
		FRandomStream Rng(CachedLayout.Seed + 4099);
		for (int32 i = Order.Num() - 1; i > 0; --i)
		{
			Order.Swap(i, Rng.RandRange(0, i));
		}
	}
	CachedBossConfigOrder = Order;

	for (int32 r = 0; r < CachedLayout.Rooms.Num(); ++r)
	{
		const FDungeonRoomBounds& Bounds = CachedLayout.Rooms[r];
		const int32 ConfigIdx = Order.IsValidIndex(r) ? Order[r] : (r % BossRooms.Num());
		const FDungeonBossRoomConfig& Cfg = BossRooms[ConfigIdx];

		const FVector CenterWorld = GridToWorldCenter(Bounds.CenterCell.X, Bounds.CenterCell.Y, 0.0f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		// 1. Boss Room Wall Torches + Central & 4 Quadrant Arena Lights (+ custom light meshes/BPs)
		SpawnBossRoomLights(Bounds, Cfg, r);

		// 2. Optional Custom Gates (Entrance & Exit)
		if (Cfg.EntranceGateClass)
		{
			const FVector EnterLoc = GridToWorldCenter(Bounds.EntranceDoorCell.X, Bounds.EntranceDoorCell.Y, 0.0f);
			if (AActor* Gate = World->SpawnActor<AActor>(Cfg.EntranceGateClass, EnterLoc, FRotator::ZeroRotator, Params))
			{
				AttachSpawnedActor(Gate);
				SpawnedAuxiliaryActors.Add(Gate);
			}
		}
		if (Cfg.ExitGateClass)
		{
			const FVector ExitLoc = GridToWorldCenter(Bounds.ExitDoorCell.X, Bounds.ExitDoorCell.Y, 0.0f);
			if (AActor* Gate = World->SpawnActor<AActor>(Cfg.ExitGateClass, ExitLoc, FRotator::ZeroRotator, Params))
			{
				AttachSpawnedActor(Gate);
				SpawnedAuxiliaryActors.Add(Gate);
			}
		}

		// 3. Optional Boss Representation (Actor Class OR StaticMesh OR SkeletalMesh)
		const FVector BossLoc = CenterWorld + Cfg.BossSpawnOffset;
		if (Cfg.BossActorClass)
		{
			if (AActor* BossAct = World->SpawnActor<AActor>(Cfg.BossActorClass, BossLoc, Cfg.BossFacingOffset, Params))
			{
				BossAct->SetActorScale3D(Cfg.BossScale);
				AttachSpawnedActor(BossAct);
				SpawnedAuxiliaryActors.Add(BossAct);
			}
		}
		else if (!Cfg.BossStaticMesh.IsNull())
		{
			if (UStaticMesh* MeshObj = Cfg.BossStaticMesh.LoadSynchronous())
			{
				if (AStaticMeshActor* PreviewBoss = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), BossLoc, Cfg.BossFacingOffset, Params))
				{
					PreviewBoss->GetStaticMeshComponent()->SetStaticMesh(MeshObj);
					PreviewBoss->SetActorScale3D(Cfg.BossScale);
#if WITH_EDITOR
					PreviewBoss->SetActorLabel(FString::Printf(TEXT("BossPreview_%s"), *Cfg.RoomName.ToString()));
#endif
					AttachSpawnedActor(PreviewBoss);
					SpawnedAuxiliaryActors.Add(PreviewBoss);
				}
			}
		}
		else if (!Cfg.BossSkeletalMesh.IsNull())
		{
			if (USkeletalMesh* SkelObj = Cfg.BossSkeletalMesh.LoadSynchronous())
			{
				if (AActor* SkelHolder = World->SpawnActor<AActor>(AActor::StaticClass(), BossLoc, Cfg.BossFacingOffset, Params))
				{
					USkeletalMeshComponent* SkelComp = NewObject<USkeletalMeshComponent>(SkelHolder);
					SkelComp->SetSkeletalMeshAsset(SkelObj);
					SkelHolder->SetRootComponent(SkelComp);
					SkelComp->RegisterComponent();
					SkelComp->SetWorldLocationAndRotation(BossLoc, Cfg.BossFacingOffset);
					SkelComp->SetWorldScale3D(Cfg.BossScale);
#if WITH_EDITOR
					SkelHolder->SetActorLabel(FString::Printf(TEXT("BossPreview_%s"), *Cfg.RoomName.ToString()));
#endif
					AttachSpawnedActor(SkelHolder);
					SpawnedAuxiliaryActors.Add(SkelHolder);
				}
			}
		}
	}
}

void ADungeonForgeActor::BakeToStaticMeshActors()
{
	UWorld* World = GetWorld();
	if (!World) return;

	ClearBakedActors();

	struct FBakeBucket
	{
		UInstancedStaticMeshComponent* Comp = nullptr;
		const TCHAR* Folder = TEXT("DungeonForge_Level/Props");
		const TCHAR* Prefix = TEXT("DF_Prop");
		FName ExtraTag = NAME_None;
	};

	TArray<FBakeBucket> Buckets = {
		{ FloorISMC,        TEXT("DungeonForge_Level/Floors"),        TEXT("DF_Floor"),        NAME_None },
		{ CeilingISMC,      TEXT("DungeonForge_Level/Ceilings"),      TEXT("DF_Ceiling"),      NAME_None },
		{ WallISMC,         TEXT("DungeonForge_Level/Walls"),         TEXT("DF_Wall"),         NAME_None },
		{ PillarISMC,       TEXT("DungeonForge_Level/Pillars"),       TEXT("DF_Pillar"),       NAME_None },
		{ DoorwayISMC,      TEXT("DungeonForge_Level/Doors"),         TEXT("DF_Door"),         NAME_None },
		{ LightFixtureISMC, TEXT("DungeonForge_Level/LightFixtures"), TEXT("DF_LightFixture"), TEXT("DungeonForgeCorridorLightFixture") }
	};
	for (UInstancedStaticMeshComponent* Extra : ExtraVariantISMCs)
	{
		if (!Extra) continue;
		const bool bIsDecWall = Extra->ComponentHasTag(TEXT("DF_DecorativeWall"));
		Buckets.Add({
			Extra,
			bIsDecWall ? TEXT("DungeonForge_Level/Walls") : TEXT("DungeonForge_Level/Props"),
			bIsDecWall ? TEXT("DF_DecWall") : TEXT("DF_Prop"),
			NAME_None
		});
	}
	for (UInstancedStaticMeshComponent* FixComp : ExtraLightFixtureISMCs)
	{
		if (FixComp)
		{
			Buckets.Add({ FixComp, TEXT("DungeonForge_Level/LightFixtures"), TEXT("DF_BossLightFixture"), TEXT("DungeonForgeBossLightFixture") });
		}
	}

	int32 BakedCount = 0;
	TMap<FString, int32> PrefixCounters;
	for (const FBakeBucket& Bucket : Buckets)
	{
		UInstancedStaticMeshComponent* Comp = Bucket.Comp;
		if (!Comp || !Comp->GetStaticMesh()) continue;
		UStaticMesh* Mesh = Comp->GetStaticMesh();
		const int32 NumMats = Comp->GetNumMaterials();
		const bool bShadows = Comp->CastShadow;
		const FName CollisionProfile = Comp->GetCollisionProfileName();
		const int32 Count = Comp->GetInstanceCount();
		int32& LabelCounter = PrefixCounters.FindOrAdd(Bucket.Prefix);

		for (int32 i = 0; i < Count; ++i)
		{
			FTransform WorldT;
			Comp->GetInstanceTransform(i, WorldT, true);

			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AStaticMeshActor* Baked = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), WorldT, Params))
			{
				UStaticMeshComponent* SMC = Baked->GetStaticMeshComponent();
				SMC->SetStaticMesh(Mesh);
				for (int32 m = 0; m < NumMats; ++m)
				{
					if (UMaterialInterface* Mat = Comp->GetMaterial(m))
					{
						SMC->SetMaterial(m, Mat);
					}
				}
				SMC->SetCastShadow(bShadows);
				SMC->SetCollisionProfileName(CollisionProfile);
				Baked->Tags.AddUnique(TEXT("DungeonForgeEditable"));
				if (!Bucket.ExtraTag.IsNone())
				{
					Baked->Tags.AddUnique(Bucket.ExtraTag);
				}
				LabelCounter++;
#if WITH_EDITOR
				Baked->SetActorLabel(FString::Printf(TEXT("%s_%d"), Bucket.Prefix, LabelCounter));
				Baked->SetFolderPath(FName(Bucket.Folder));
#endif
				AttachSpawnedActor(Baked);
				BakedMeshActors.Add(Baked);
				BakedCount++;
			}
		}
		Comp->ClearInstances();
	}

	UE_LOG(LogDungeonForge, Log, TEXT("DungeonForge: Baked %d individually editable StaticMeshActors into DungeonForge_Level/*."), BakedCount);
}

void ADungeonForgeActor::ClearBakedLightFixtures(bool bBossFixtures)
{
	UWorld* World = GetWorld();
	const FName TargetTag = bBossFixtures ? FName(TEXT("DungeonForgeBossLightFixture")) : FName(TEXT("DungeonForgeCorridorLightFixture"));
	for (int32 i = BakedMeshActors.Num() - 1; i >= 0; --i)
	{
		AActor* Act = BakedMeshActors[i].Get();
		if (!IsValid(Act))
		{
			BakedMeshActors.RemoveAtSwap(i);
			continue;
		}
		if (Act->ActorHasTag(TargetTag))
		{
#if WITH_EDITOR
			if (World && !World->IsGameWorld())
			{
				World->EditorDestroyActor(Act, true);
			}
			else
#endif
			{
				Act->Destroy();
			}
			BakedMeshActors.RemoveAtSwap(i);
		}
	}
}

void ADungeonForgeActor::BakeLightFixtureISMCs(bool bBossFixtures)
{
	UWorld* World = GetWorld();
	if (!World) return;

	const FName TargetTag = bBossFixtures ? FName(TEXT("DungeonForgeBossLightFixture")) : FName(TEXT("DungeonForgeCorridorLightFixture"));
	const TCHAR* Prefix = bBossFixtures ? TEXT("DF_BossLightFixture") : TEXT("DF_LightFixture");
	TArray<UInstancedStaticMeshComponent*> Comps;
	if (bBossFixtures)
	{
		for (UInstancedStaticMeshComponent* FixComp : ExtraLightFixtureISMCs)
		{
			if (FixComp) Comps.Add(FixComp);
		}
	}
	else if (LightFixtureISMC)
	{
		Comps.Add(LightFixtureISMC);
	}

	int32 Counter = 0;
	for (UInstancedStaticMeshComponent* Comp : Comps)
	{
		UStaticMesh* Mesh = Comp ? Comp->GetStaticMesh() : nullptr;
		if (!Mesh) continue;
		const int32 NumMats = Comp->GetNumMaterials();
		const bool bShadows = Comp->CastShadow;
		const FName CollisionProfile = Comp->GetCollisionProfileName();
		const int32 Count = Comp->GetInstanceCount();

		for (int32 i = 0; i < Count; ++i)
		{
			FTransform WorldT;
			Comp->GetInstanceTransform(i, WorldT, true);

			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AStaticMeshActor* Baked = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), WorldT, Params))
			{
				UStaticMeshComponent* SMC = Baked->GetStaticMeshComponent();
				SMC->SetStaticMesh(Mesh);
				for (int32 m = 0; m < NumMats; ++m)
				{
					if (UMaterialInterface* Mat = Comp->GetMaterial(m))
					{
						SMC->SetMaterial(m, Mat);
					}
				}
				SMC->SetCastShadow(bShadows);
				SMC->SetCollisionProfileName(CollisionProfile);
				Baked->Tags.AddUnique(TEXT("DungeonForgeEditable"));
				Baked->Tags.AddUnique(TargetTag);
				Counter++;
#if WITH_EDITOR
				Baked->SetActorLabel(FString::Printf(TEXT("%s_%d"), Prefix, Counter));
				Baked->SetFolderPath(FName(TEXT("DungeonForge_Level/LightFixtures")));
#endif
				AttachSpawnedActor(Baked);
				BakedMeshActors.Add(Baked);
			}
		}
		Comp->ClearInstances();
	}
}

void ADungeonForgeActor::UpdateISMCTelemetry()
{
	int32 Instances = 0;
	int32 Batches = 0;
	auto CountComp = [&](UInstancedStaticMeshComponent* C)
	{
		if (C && C->GetInstanceCount() > 0)
		{
			Instances += C->GetInstanceCount();
			Batches++;
		}
	};
	CountComp(FloorISMC);
	CountComp(CeilingISMC);
	CountComp(WallISMC);
	CountComp(PillarISMC);
	CountComp(DoorwayISMC);
	CountComp(LightFixtureISMC);
	for (UInstancedStaticMeshComponent* C : ExtraVariantISMCs) CountComp(C);
	for (UInstancedStaticMeshComponent* C : ExtraLightFixtureISMCs) CountComp(C);

	CachedLayout.Stats.TotalISMInstances = Instances;
	CachedLayout.Stats.DrawCallComponents = Batches;
}

void ADungeonForgeActor::DetachBakedActors()
{
	auto ReleaseArray = [](TArray<TWeakObjectPtr<AActor>>& Arr) -> int32
	{
		int32 Count = 0;
		for (TWeakObjectPtr<AActor>& WeakAct : Arr)
		{
			if (AActor* Act = WeakAct.Get())
			{
				if (IsValid(Act))
				{
					Act->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
					Act->SetOwner(nullptr);
					Count++;
				}
			}
		}
		Arr.Empty();
		return Count;
	};

	const int32 TotalDetached =
		ReleaseArray(BakedMeshActors) +
		ReleaseArray(SpawnedLightActors) +
		ReleaseArray(SpawnedBossLightActors) +
		ReleaseArray(SpawnedAuxiliaryActors);
	UE_LOG(LogDungeonForge, Log, TEXT("DungeonForge: Detached %d actors — your manual edits are now preserved across regenerations."), TotalDetached);
}

void ADungeonForgeActor::ClearBakedActors()
{
	UWorld* World = GetWorld();
	for (TWeakObjectPtr<AActor>& WeakAct : BakedMeshActors)
	{
		if (AActor* Act = WeakAct.Get())
		{
			if (IsValid(Act))
			{
#if WITH_EDITOR
				if (World && !World->IsGameWorld())
				{
					World->EditorDestroyActor(Act, true);
					continue;
				}
#endif
				Act->Destroy();
			}
		}
	}
	BakedMeshActors.Empty();
}

bool ADungeonForgeActor::ExportLayoutJsonToFile(const FString& FilePath) const
{
	const FString JsonContent = FDungeonLayoutSolver::SerializeToJson(CachedLayout);
	return FFileHelper::SaveStringToFile(JsonContent, *FilePath);
}

FVector ADungeonForgeActor::GridToWorldCenter(int32 X, int32 Y, float ZOffset) const
{
	const FVector LocalPos((X + 0.5f) * TileSize, (Y + 0.5f) * TileSize, ZOffset);
	return GetActorTransform().TransformPosition(LocalPos);
}

FVector ADungeonForgeActor::GetStartWorldLocation() const
{
	return GridToWorldCenter(CachedLayout.StartCell.X, CachedLayout.StartCell.Y, 90.0f);
}

FVector ADungeonForgeActor::GetExitWorldLocation() const
{
	return GridToWorldCenter(CachedLayout.ExitCell.X, CachedLayout.ExitCell.Y, 90.0f);
}

bool ADungeonForgeActor::IsWorldPointInsidePreserveVolume(const FVector& WorldPoint) const
{
	const UWorld* World = GetWorld();
	if (!World) return false;

	const float ActorZ = GetActorLocation().Z;
	for (TActorIterator<ADungeonOverrideVolume> It(World); It; ++It)
	{
		const ADungeonOverrideVolume* Vol = *It;
		if (!IsValid(Vol) || Vol->OverrideMode != EDungeonOverrideVolumeMode::PreserveManualGeometry)
		{
			continue;
		}
		if (Vol->EncompassesPoint(WorldPoint))
		{
			return true;
		}
		const FBox VolBounds = Vol->GetComponentsBoundingBox(true);
		if (VolBounds.IsValid && VolBounds.Max.Z >= ActorZ && VolBounds.Min.Z <= ActorZ + WallHeight)
		{
			const float ClampedMidZ = FMath::Clamp(VolBounds.GetCenter().Z, ActorZ, ActorZ + WallHeight);
			if (Vol->EncompassesPoint(FVector(WorldPoint.X, WorldPoint.Y, ClampedMidZ)))
			{
				return true;
			}
		}
	}
	return false;
}

TArray<FDungeonPCGCellSample> ADungeonForgeActor::GetPCGCellSamples() const
{
	TArray<FDungeonPCGCellSample> OutSamples;
	const int32 N = CachedLayout.GridSize;
	if (N <= 0) return OutSamples;

	const FIntPoint Dirs[4] = { {0,1},{0,-1},{1,0},{-1,0} };
	const float MaxDist = FMath::Max(1.0f, static_cast<float>(CachedLayout.MaxDistanceFromStart));

	for (int32 X = 0; X < N; ++X)
	{
		for (int32 Y = 0; Y < N; ++Y)
		{
			if (!CachedLayout.IsWalkable(X, Y))
			{
				continue;
			}

			const FIntPoint Coord(X, Y);
			const EDungeonForgeCellType CellType = CachedLayout.GetCell(X, Y);

			int32 OpenNeighbors = 0;
			for (int32 d = 0; d < 4; ++d)
			{
				if (CachedLayout.IsWalkable(X + Dirs[d].X, Y + Dirs[d].Y)) OpenNeighbors++;
			}

			FDungeonPCGCellSample Sample;
			Sample.WorldTransform = FTransform(FRotator::ZeroRotator, GridToWorldCenter(X, Y, 0.0f));
			Sample.GridCoord = Coord;
			Sample.CellType = CellType;
			Sample.NormalizedDistanceFromStart = FMath::Clamp(
				static_cast<float>(CachedLayout.GetDistanceFromStart(X, Y)) / MaxDist, 0.0f, 1.0f);
			Sample.bIsDeadEnd = (OpenNeighbors <= 1 && CellType != EDungeonForgeCellType::BossRoom);
			Sample.bIsChokepoint = CachedLayout.CriticalChokepoints.Contains(Coord);
			OutSamples.Add(Sample);
		}
	}
	return OutSamples;
}
