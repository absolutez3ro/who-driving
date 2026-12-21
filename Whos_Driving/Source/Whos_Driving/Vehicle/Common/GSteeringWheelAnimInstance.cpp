#include "GSteeringWheelAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Components/SkeletalMeshComponent.h"
#include "GPlayerCar.h"

const FName UGSteeringWheelAnimInstance::SteeringBoneName(TEXT("SteeringWheel"));

namespace
{
	class FGSteeringWheelAnimProxy final : public FAnimInstanceProxy
	{
	public:
		using FAnimInstanceProxy::FAnimInstanceProxy;

		void PreUpdate(UAnimInstance* instance, float deltaSeconds) override
		{
			FAnimInstanceProxy::PreUpdate(instance, deltaSeconds);
			const auto* mesh = instance->GetSkelMeshComponent();
			const auto* car = Cast<AGPlayerCar>(instance->GetOwningActor());
			wheel = mesh->GetBoneIndex(UGSteeringWheelAnimInstance::SteeringBoneName);
			gas = mesh->GetBoneIndex(TEXT("Pedal_Accelerator"));
			brake = mesh->GetBoneIndex(TEXT("Pedal_Brake"));
			angle = car ? car->GetSteeringWheelAngle() : 0.0f;
			throttleTravel = car ? car->GetAcceleratorTravel() : 0.0f;
			brakeTravel = car ? car->GetBrakeTravel() : 0.0f;
		}

		bool Evaluate(FPoseContext& output) override
		{
			output.ResetToRefPose();
			auto rotate = [&output](int32 boneIndex, float degrees)
			{
				if (boneIndex == INDEX_NONE)
				{
					return;
				}
				const FCompactPoseBoneIndex poseIndex = output.Pose.GetBoneContainer().MakeCompactPoseIndex(FMeshPoseBoneIndex(boneIndex));
				if (poseIndex.IsValid())
				{
					FTransform& joint = output.Pose[poseIndex];
					const FQuat spin(FVector::YAxisVector, FMath::DegreesToRadians(degrees));
					joint.SetRotation((joint.GetRotation() * spin).GetNormalized());
				}
			};
			rotate(wheel, -angle);
			rotate(gas, -11.0f * throttleTravel);
			rotate(brake, -9.0f * brakeTravel);
			return true;
		}

	private:
		int32 wheel = INDEX_NONE;
		int32 gas = INDEX_NONE;
		int32 brake = INDEX_NONE;
		float throttleTravel = 0.0f;
		float brakeTravel = 0.0f;
		float angle = 0.0f;
	};
}

FAnimInstanceProxy* UGSteeringWheelAnimInstance::CreateAnimInstanceProxy()
{
	return new FGSteeringWheelAnimProxy(this);
}

void UGSteeringWheelAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* proxy)
{
	delete proxy;
}