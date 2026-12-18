#include "AI/GCommonCarAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "ChaosVehicleManagerAsyncCallback.h"
#include "ChaosVehicleWheel.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "WheeledVehiclePawn.h"

void GEnemyWheelAnim::ReadWheels(UChaosWheeledVehicleMovementComponent* movement, const USkeletalMeshComponent& mesh,
	TArray<FWheelPose>& outWheels)
{
	outWheels.Reset();
	if (!movement || !movement->PhysicsVehicleOutput().IsValid())
	{
		return;
	}

	const int32 simulatedWheels = movement->PhysicsVehicleOutput()->Wheels.Num();
	const int32 count = FMath::Min3(movement->Wheels.Num(), movement->WheelSetups.Num(), simulatedWheels);
	for (int32 index = 0; index < count; ++index)
	{
		const UChaosVehicleWheel* wheel = movement->Wheels[index];
		const int32 bone = mesh.GetBoneIndex(movement->WheelSetups[index].BoneName);
		if (!wheel || bone == INDEX_NONE)
		{
			continue;
		}

		FWheelPose& pose = outWheels.AddDefaulted_GetRef();
		pose.Bone = bone;
		pose.SpinSteer = FQuat(FRotator(wheel->GetRotationAngle(), wheel->GetSteerAngle(), 0.0f));
		pose.SuspensionOffset = -wheel->GetSuspensionAxis() * wheel->GetSuspensionOffset();
	}
}

void GEnemyWheelAnim::ApplyWheels(FPoseContext& output, const TArray<FWheelPose>& wheels)
{
	const FBoneContainer& bones = output.Pose.GetBoneContainer();
	for (const FWheelPose& wheel : wheels)
	{
		const FCompactPoseBoneIndex index = bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(wheel.Bone));
		if (!index.IsValid())
		{
			continue;
		}

		FTransform parentToChassis = FTransform::Identity;
		for (FCompactPoseBoneIndex parent = bones.GetParentBoneIndex(index); parent.IsValid(); parent = bones.GetParentBoneIndex(parent))
		{
			parentToChassis = parentToChassis * output.Pose[parent];
		}

		FTransform wheelToChassis = output.Pose[index] * parentToChassis;
		wheelToChassis.SetRotation((wheel.SpinSteer * wheelToChassis.GetRotation()).GetNormalized());
		wheelToChassis.AddToTranslation(wheel.SuspensionOffset);
		output.Pose[index] = wheelToChassis.GetRelativeTransform(parentToChassis);
	}
}

namespace
{
	class FGCommonCarAnimProxy final : public FAnimInstanceProxy
	{
	public:
		using FAnimInstanceProxy::FAnimInstanceProxy;

		void PreUpdate(UAnimInstance* instance, float deltaSeconds) override
		{
			FAnimInstanceProxy::PreUpdate(instance, deltaSeconds);
			wheels.Reset();

			const USkeletalMeshComponent* mesh = instance->GetSkelMeshComponent();
			const AWheeledVehiclePawn* car = Cast<AWheeledVehiclePawn>(instance->GetOwningActor());
			if (!mesh || !car)
			{
				return;
			}

			GEnemyWheelAnim::ReadWheels(Cast<UChaosWheeledVehicleMovementComponent>(car->GetVehicleMovementComponent()), *mesh, wheels);
		}

		bool Evaluate(FPoseContext& output) override
		{
			output.ResetToRefPose();
			GEnemyWheelAnim::ApplyWheels(output, wheels);
			return true;
		}

	private:
		TArray<GEnemyWheelAnim::FWheelPose> wheels;
	};
}

FAnimInstanceProxy* UGCommonCarAnimInstance::CreateAnimInstanceProxy()
{
	return new FGCommonCarAnimProxy(this);
}

void UGCommonCarAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* proxy)
{
	delete proxy;
}
