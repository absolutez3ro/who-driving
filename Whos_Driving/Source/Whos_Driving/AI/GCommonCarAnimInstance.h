#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GCommonCarAnimInstance.generated.h"

class USkeletalMeshComponent;
class UChaosWheeledVehicleMovementComponent;
struct FPoseContext;

// Shared Chaos-to-bone wheel posing for enemy vehicles: pitch rolls around the axle, yaw steers around chassis up,
// roll stays zero, and suspension travel moves the bone along the chassis suspension axis.
namespace GEnemyWheelAnim
{
	struct FWheelPose
	{
		int32 Bone = INDEX_NONE;
		FQuat SpinSteer = FQuat::Identity;
		FVector SuspensionOffset = FVector::ZeroVector;
	};

	void ReadWheels(UChaosWheeledVehicleMovementComponent* movement, const USkeletalMeshComponent& mesh, TArray<FWheelPose>& outWheels);
	void ApplyWheels(FPoseContext& output, const TArray<FWheelPose>& wheels);
}

// Poses the Fastbeck chassis wheels from the Chaos vehicle simulation without an animation blueprint.
UCLASS(Transient)
class WHOS_DRIVING_API UGCommonCarAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	void DestroyAnimInstanceProxy(FAnimInstanceProxy* proxy) override;
};
