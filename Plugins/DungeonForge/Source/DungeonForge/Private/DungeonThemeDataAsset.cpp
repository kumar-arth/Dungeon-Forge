#include "DungeonThemeDataAsset.h"

UDungeonThemeDataAsset::UDungeonThemeDataAsset()
{
	PopulateEngineBasicShapesDefaults();
}

void UDungeonThemeDataAsset::PopulateEngineBasicShapesDefaults()
{
	if (FloorMesh.Mesh.IsNull())
	{
		FloorMesh.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
		FloorMesh.MaterialOverride = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
		FloorMesh.bAutoFitToTile = true;
	}

	if (CeilingMesh.Mesh.IsNull())
	{
		CeilingMesh.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Plane.Plane")));
		CeilingMesh.MaterialOverride = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
		CeilingMesh.bAutoFitToTile = true;
		CeilingMesh.RotationOffset = FRotator(180.0f, 0.0f, 0.0f);
	}

	if (WallMesh.Mesh.IsNull())
	{
		WallMesh.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
		WallMesh.MaterialOverride = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
		WallMesh.bAutoFitToTile = true;
	}

	if (CornerPillarMesh.Mesh.IsNull())
	{
		CornerPillarMesh.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		CornerPillarMesh.MaterialOverride = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
		CornerPillarMesh.bAutoFitToTile = true;
	}
}
