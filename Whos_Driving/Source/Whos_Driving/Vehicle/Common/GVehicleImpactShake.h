#pragma once

#include "Camera/CameraShakeBase.h"
#include "GVehicleImpactShake.generated.h"

UCLASS()
class UGVehicleImpactShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UGVehicleImpactShake(const FObjectInitializer& objectInitializer);

	static constexpr float MinImpactSpeed = 100.f; // cm/s
	static float ImpactScale(float closingSpeed)
	{
		return FMath::GetMappedRangeValueClamped(FVector2f(MinImpactSpeed, 2200.f), FVector2f(0.f, 1.f), closingSpeed);
	}
};
