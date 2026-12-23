#include "DungeonOverrideVolume.h"
#include "Components/BrushComponent.h"

ADungeonOverrideVolume::ADungeonOverrideVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	if (UBrushComponent* BrushComp = GetBrushComponent())
	{
		BrushComp->SetCollisionProfileName(TEXT("NoCollision"));
		BrushComp->SetGenerateOverlapEvents(false);
	}
}
