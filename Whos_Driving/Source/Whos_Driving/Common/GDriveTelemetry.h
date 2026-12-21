#pragma once

#include "Blueprint/UserWidget.h"
#include "GDriveTelemetry.generated.h"

/** View of the local operator and their vehicle, hosted in the HP widget's scale box. */
UCLASS(Abstract)
class WHOS_DRIVING_API UGDriveTelemetry : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& args, const FGeometry& geometry, const FSlateRect& clip,
		FSlateWindowElementList& elements, int32 layer, const FWidgetStyle& style, bool enabled) const override;
};
