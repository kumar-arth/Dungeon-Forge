#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

class ADungeonForgeActor;

/**
 * Custom Details Panel for ADungeonForgeActor:
 * Adds a branded header, quick-action toolbar with Undo/Redo support,
 * and a live telemetry summary card directly inside the Inspector.
 */
class FDungeonForgeDetailsCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;

private:
	TWeakObjectPtr<ADungeonForgeActor> CachedActor;

	FReply OnGenerateClicked();
	FReply OnNewSeedClicked();
	FReply OnClearClicked();
	FReply OnBakeClicked();
	FReply OnDetachClicked();
	FReply OnOpenStudioTabClicked();

	FText GetTelemetryText() const;
};
