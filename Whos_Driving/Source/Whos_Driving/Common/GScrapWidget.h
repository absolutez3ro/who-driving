#pragma once

#include "Blueprint/UserWidget.h"
#include "GScrapWidget.generated.h"

/** Small, local render offsets. Layout and gameplay aim stay in viewport space. */
UCLASS(Abstract)
class WHOS_DRIVING_API UGScrapWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& geometry, float deltaTime) override;

	virtual int32 NativePaint(const FPaintArgs& args, const FGeometry& geometry, const FSlateRect& culling,
		FSlateWindowElementList& elements, int32 layer, const FWidgetStyle& style, bool enabled) const override;

private:
	struct FLayer
	{
		TWeakObjectPtr<UWidget> widget;
		FVector2D origin;
		float depth;
	};
	TArray<FLayer> layers;
	FVector2D offset = FVector2D::ZeroVector;
	FRotator previousView = FRotator::ZeroRotator;
	TWeakObjectPtr<class UImage> operatorImage;
	TWeakObjectPtr<UWidget> mainButtons;
	TWeakObjectPtr<class UPanelWidget> pausePanel;
	TWeakObjectPtr<UWidget> controls;
	bool driving = false;
	bool hasView = false;
};
