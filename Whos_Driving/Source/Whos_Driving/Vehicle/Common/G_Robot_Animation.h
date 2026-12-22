#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Engine/DataAsset.h"
#include "GVehicleSeatComponent.h"
#include "G_Robot_Animation.generated.h"

class UAnimSequence;
class USkeletalMesh;

USTRUCT(BlueprintType)
struct WHOS_DRIVING_API FGRobotSeatClips
{
	GENERATED_BODY()

	// Frame zero is the seated idle. The last frame is the aiming pose.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> window;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TMap<EGVehicleSeat, TObjectPtr<UAnimSequence>> transfers;

	// Offset in mesh space, in centimetres.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FVector poseOffset = FVector::ZeroVector;
};

UCLASS(BlueprintType)
class WHOS_DRIVING_API UGRobotAnimationSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UGRobotAnimationSet();

	// A complete body without the head and neck. It must share the world skeleton.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First Person")
	TObjectPtr<USkeletalMesh> firstPersonBody;

	// Centimetres from the head pivot, relative to the horizontal look direction.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First Person")
	FVector eyeOffset = FVector(8.0f, 0.0f, 4.6f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First Person", meta = (ClampMin = "0"))
	float chestClearance = 32.6f;

	// Extra horizontal clearance in cm when a seated passenger looks down into the cabin.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First Person", meta = (ClampMin = "0", ClampMax = "18", Units = "cm"))
	float passengerLookDownOffset = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First Person", meta = (ClampMin = "0", ClampMax = "1"))
	float transferLookWeight = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TMap<EGVehicleSeat, FGRobotSeatClips> seats;

	// Normalized control clips. Steering and look have their neutral pose at 50%.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driving")
	TObjectPtr<UAnimSequence> driveSteer;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driving")
	TObjectPtr<UAnimSequence> driveThrottle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driving")
	TObjectPtr<UAnimSequence> driveBrake;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driving")
	TObjectPtr<UAnimSequence> driveLookYaw;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driving")
	TObjectPtr<UAnimSequence> driveLookPitch;

	// Pistol transform relative to hand_l in the authored driving pose.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driving")
	FTransform driverGrip;

	// End poses of A_DriveLookYaw and A_DriveLookPitch in vehicle space.
	static constexpr float MinYaw = -112.0f;
	static constexpr float MaxYaw = 92.0f;
	static constexpr float MinPitch = -11.0f;
	static constexpr float MaxPitch = 12.0f;
	static constexpr float GripChangeAlpha = 0.15f;
	// The gun is modelled along +Y. Both the mesh attachment and IK use this wrist frame.
	static FTransform RightWristInGun();
	FVector EyePosition(const FVector& head, const FVector& chest, const FRotator& aim, float passengerWeight) const;
	bool CanDrive(const USkeleton* skeleton) const;
	const FGRobotSeatClips* FindSeat(int32 seatIndex) const;
	UAnimSequence* FindClip(int32 sourceSeat, int32 targetSeat) const;
};

UCLASS(Transient, Blueprintable)
class WHOS_DRIVING_API UGRobotAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	void DestroyAnimInstanceProxy(FAnimInstanceProxy* proxy) override;
};
