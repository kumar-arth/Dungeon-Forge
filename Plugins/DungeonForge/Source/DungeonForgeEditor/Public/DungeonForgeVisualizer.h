#pragma once

#include "CoreMinimal.h"
#include "ComponentVisualizer.h"

/**
 * 3D Editor Viewport Visualizer for ADungeonForgeActor:
 * Draws grid bounding box, sector boundaries, Boss Arena footprints,
 * and the BFS Start-to-Exit verification path in the 3D scene.
 */
class FDungeonForgeVisualizer : public FComponentVisualizer
{
public:
	virtual void DrawVisualization(const UActorComponent* Component, const FSceneView* View, FPrimitiveDrawInterface* PDI) override;
};
