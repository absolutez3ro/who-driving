#pragma once

#include "Animation/AnimInstance.h"
#include "GBusAnimInstance.generated.h"

// Poses the chassis of AGBusCar without an animation blueprint: plays the door and gun clips the car names, each on
// the bones it moves, by the gun state the server replicates, and turns the wheels with the vehicle simulation.
UCLASS(Transient)
class WHOS_DRIVING_API UGBusAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	void DestroyAnimInstanceProxy(FAnimInstanceProxy* proxy) override;
};
