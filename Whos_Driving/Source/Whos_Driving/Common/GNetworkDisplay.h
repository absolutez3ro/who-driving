#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "GNetworkDisplay.generated.h"

UCLASS()
class UGNetworkDisplay : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	bool DoesSupportWorldType(EWorldType::Type type) const override;
	void OnWorldBeginPlay(UWorld& world) override;
	void OnWorldEndPlay(UWorld& world) override;

private:
	void Refresh();
	FTimerHandle timer;
	TSharedPtr<class SWidget> layer;
	TSharedPtr<class STextBlock> label;
};
