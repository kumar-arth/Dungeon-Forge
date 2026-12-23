#include "PCGDungeonForgeSampler.h"
#include "DungeonForgeActor.h"
#include "DungeonLayoutSolver.h"

#include "PCGComponent.h"
#include "PCGContext.h"
#include "Data/PCGBasePointData.h"
#include "Metadata/PCGMetadata.h"
#include "Metadata/PCGMetadataAttributeTpl.h"
#include "Engine/World.h"
#include "EngineUtils.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(PCGDungeonForgeSampler)

UPCGDungeonForgeSamplerSettings::UPCGDungeonForgeSamplerSettings()
{
}

FPCGElementPtr UPCGDungeonForgeSamplerSettings::CreateElement() const
{
	return MakeShared<FPCGDungeonForgeSamplerElement>();
}

bool FPCGDungeonForgeSamplerElement::ExecuteInternal(FPCGContext* Context) const
{
	check(Context);
	if (!Context->ExecutionSource.IsValid())
	{
		return true;
	}

	const UPCGDungeonForgeSamplerSettings* Settings = Context->GetInputSettings<UPCGDungeonForgeSamplerSettings>();
	if (!Settings)
	{
		return true;
	}

	AActor* OwnerActor = nullptr;
	if (const UPCGComponent* SourceComp = Cast<UPCGComponent>(Context->ExecutionSource.Get()))
	{
		OwnerActor = SourceComp->GetOwner();
	}

	ADungeonForgeActor* DungeonActor = Cast<ADungeonForgeActor>(OwnerActor);
	if (DungeonActor && !Settings->TargetActorTag.IsNone() && !DungeonActor->ActorHasTag(Settings->TargetActorTag))
	{
		DungeonActor = nullptr;
	}
	if (!DungeonActor && OwnerActor && OwnerActor->GetWorld())
	{
		for (TActorIterator<ADungeonForgeActor> It(OwnerActor->GetWorld()); It; ++It)
		{
			if (Settings->TargetActorTag.IsNone() || It->ActorHasTag(Settings->TargetActorTag))
			{
				DungeonActor = *It;
				break;
			}
		}
	}

	if (!DungeonActor)
	{
		return true;
	}

	TArray<FDungeonPCGCellSample> Samples = DungeonActor->GetPCGCellSamples();
	Samples.RemoveAll([Settings](const FDungeonPCGCellSample& Sample)
	{
		if (!Settings->bIncludeBossRooms && Sample.CellType == EDungeonForgeCellType::BossRoom) return true;
		if (Settings->bOnlyDeadEnds && !Sample.bIsDeadEnd) return true;
		if (Settings->bOnlyChokepoints && !Sample.bIsChokepoint) return true;
		return false;
	});

	if (Samples.Num() == 0)
	{
		return true;
	}

	UPCGBasePointData* PtData = FPCGContext::NewPointData_AnyThread(Context);
	if (!PtData)
	{
		return true;
	}

	PtData->SetNumPoints(Samples.Num());
	PtData->SetExtents(FVector(DungeonActor->TileSize * 0.45f, DungeonActor->TileSize * 0.45f, 25.0f));
	PtData->AllocateProperties(EPCGPointNativeProperties::Transform | EPCGPointNativeProperties::Seed | EPCGPointNativeProperties::MetadataEntry);

	FPCGMetadataAttribute<FString>* CellTypeAttr = PtData->Metadata
		? PtData->Metadata->CreateAttribute<FString>(TEXT("CellType"), TEXT("Corridor"), false, true)
		: nullptr;
	FPCGMetadataAttribute<float>* DistAttr = PtData->Metadata
		? PtData->Metadata->CreateAttribute<float>(TEXT("NormalizedStartDist"), 0.0f, true, true)
		: nullptr;
	FPCGMetadataAttribute<bool>* DeadEndAttr = PtData->Metadata
		? PtData->Metadata->CreateAttribute<bool>(TEXT("IsDeadEnd"), false, false, true)
		: nullptr;
	FPCGMetadataAttribute<bool>* ChokepointAttr = PtData->Metadata
		? PtData->Metadata->CreateAttribute<bool>(TEXT("IsChokepoint"), false, false, true)
		: nullptr;

	TPCGValueRange<FTransform> TransformRange = PtData->GetTransformValueRange(false);
	TPCGValueRange<int32> SeedRange = PtData->GetSeedValueRange(false);
	TPCGValueRange<int64> MetadataEntryRange = PtData->GetMetadataEntryValueRange(true);

	for (int32 i = 0; i < Samples.Num(); ++i)
	{
		const FDungeonPCGCellSample& S = Samples[i];
		TransformRange[i] = S.WorldTransform;
		SeedRange[i] = DungeonActor->Seed + S.GridCoord.X * 73856093 + S.GridCoord.Y * 19349663;

		if (PtData->Metadata)
		{
			PCGMetadataEntryKey EntryKey = PtData->Metadata->AddEntry();
			MetadataEntryRange[i] = EntryKey;

			if (CellTypeAttr)   CellTypeAttr->SetValue(EntryKey, FDungeonLayoutSolver::CellTypeToString(S.CellType));
			if (DistAttr)       DistAttr->SetValue(EntryKey, S.NormalizedDistanceFromStart);
			if (DeadEndAttr)    DeadEndAttr->SetValue(EntryKey, S.bIsDeadEnd);
			if (ChokepointAttr) ChokepointAttr->SetValue(EntryKey, S.bIsChokepoint);
		}
	}

	FPCGTaggedData& OutputData = Context->OutputData.TaggedData.Emplace_GetRef();
	OutputData.Data = PtData;
	OutputData.Pin = PCGPinConstants::DefaultOutputLabel;

	return true;
}
