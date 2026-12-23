#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "DungeonForgeTypes.h"
#include "DungeonOverrideVolume.generated.h"

/**
 * Non-destructive 3D level-designer volume for DungeonForge.
 * Place and scale anywhere in the viewport to either:
 * - PreserveManualGeometry: Prevents DungeonForge from spawning Floors, Walls, or Ceilings inside this 3D region.
 * - BlockMazeCarving: Forces the procedural solver to treat cells inside this box as impassable Voids and route around it.
 */
UCLASS(Blueprintable, ClassGroup = (DungeonForge))
class DUNGEONFORGE_API ADungeonOverrideVolume : public AVolume
{
	GENERATED_BODY()

public:
	ADungeonOverrideVolume();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Override")
	EDungeonOverrideVolumeMode OverrideMode = EDungeonOverrideVolumeMode::PreserveManualGeometry;

	/** Optional tag/note identifying what handcrafted feature sits inside this volume. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DungeonForge|Override")
	FName DesignerNote = TEXT("ManualHeroArea");
};
