#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GVehicleMirrorComponent.generated.h"

class USceneCaptureComponent2D;
class USkeletalMeshComponent;

// Only the local view needs mirror images. The mesh supplies the material and its UVs.
UCLASS()
class UGVehicleMirrorComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UGVehicleMirrorComponent();

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FView
	{
		TWeakObjectPtr<USkeletalMeshComponent> Surface;
		TWeakObjectPtr<USceneCaptureComponent2D> Camera;
		FVector Glass;
		FVector Normal;
		double NextCapture = 0;
		int32 Slot = INDEX_NONE;
		int32 Side = 0;
	};

	TArray<FView, TInlineAllocator<3>> Views;
	void UpdateView(FView& View, USkeletalMeshComponent& Body, double Time);
};
