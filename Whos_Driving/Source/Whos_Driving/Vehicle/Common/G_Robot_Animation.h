#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Engine/DataAsset.h"
#include "GVehicleSeatComponent.h"
#include "G_Robot_Animation.generated.h"

class UAnimSequence;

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
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TMap<EGVehicleSeat, FGRobotSeatClips> seats;

	// Additional camera travel in character space. The lateral component is mirrored by seat side.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FVector windowCameraAdjustment = FVector::ZeroVector;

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
