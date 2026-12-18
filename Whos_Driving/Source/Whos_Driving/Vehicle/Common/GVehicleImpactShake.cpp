#include "GVehicleImpactShake.h"
#include "Shakes/PerlinNoiseCameraShakePattern.h"

UGVehicleImpactShake::UGVehicleImpactShake(const FObjectInitializer& objectInitializer) : Super(objectInitializer)
{
	bSingleInstance = true;
	auto* pattern = CreateDefaultSubobject<UPerlinNoiseCameraShakePattern>(TEXT("Impact"));
	pattern->Duration = 0.26f;
	pattern->BlendInTime = 0.02f;
	pattern->BlendOutTime = 0.20f;
	pattern->LocationAmplitudeMultiplier = 2.0f;
	pattern->LocationFrequencyMultiplier = 21.f;
	pattern->RotationAmplitudeMultiplier = 1.6f;
	pattern->RotationFrequencyMultiplier = 17.f;
	pattern->Yaw.Amplitude = 0.45f;
	pattern->Roll.Amplitude = 0.7f;
	SetRootShakePattern(pattern);
}
