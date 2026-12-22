#pragma once

#include "Blueprint/UserWidget.h"
#include "GDriveTelemetry.generated.h"

/** View of the local operator and their vehicle, hosted in the HP widget's scale box. */
UCLASS(Abstract)
class WHOS_DRIVING_API UGDriveTelemetry : public UUserWidget
{
	GENERATED_BODY()

protected:
	/** Fraction of the dial used by the unupgraded engine. Upgrades do not rescale it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Speedometer", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float baseSpeedFraction = 0.60f;

	/** Time for the client display to follow a server velocity sample. Zero disables smoothing. */
	UPROPERTY(EditDefaultsOnly, Category = "Speedometer", meta = (ClampMin = "0", ClampMax = "0.5", Units = "s"))
	float clientSmoothing = 0.12f;

	TWeakObjectPtr<class AGPlayerCar> sampledCar;
	float displaySpeed = 0.f;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& geometry, float deltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& args, const FGeometry& geometry, const FSlateRect& clip,
		FSlateWindowElementList& elements, int32 layer, const FWidgetStyle& style, bool enabled) const override;
};
