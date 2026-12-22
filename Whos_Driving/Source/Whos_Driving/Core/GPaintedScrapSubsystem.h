#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "GPaintedScrapSubsystem.generated.h"

class APostProcessVolume;
class SRetainerWidget;
class SViewport;
class SWidget;
class UMaterialInterface;

/** One unbound grade per playable world. Screen UI is a separate, optional pass. */
UCLASS()
class WHOS_DRIVING_API UGPaintedScrapSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	bool DoesSupportWorldType(EWorldType::Type worldType) const override;
	void OnWorldBeginPlay(UWorld& world) override;
	void OnWorldEndPlay(UWorld& world) override;

	UFUNCTION(BlueprintCallable, Category = "Painted Scrap")
	void SetApplyToUI(bool enabled);

private:
	void UpdateViewport(float deltaTime);
	void RestoreUI();
	void UpdateWorldStyle();

	TWeakObjectPtr<APostProcessVolume> styleVolume;
	int32 lastStyle = INDEX_NONE;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> sunline;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> amber;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> paintedScrap;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> uiMaterial;

	TWeakPtr<SViewport> viewport;
	TWeakPtr<SWidget> originalContent;
	TWeakPtr<SRetainerWidget> retainer;
};
