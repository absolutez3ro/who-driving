#include "AI/Bus/GBusAnimInstance.h"

#include "AI/Bus/GBusCar.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "ChaosVehicleManagerAsyncCallback.h"
#include "ChaosVehicleWheel.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogBusAnim, Log, All);

namespace
{
	// A clip moves a bone when it takes it this far from where the reference pose has it: centimetres, degrees, share of its size.
	constexpr float busClipMoveDistance = 0.5f;
	constexpr float busClipMoveAngle = 0.5f;
	constexpr float busClipMoveScale = 0.01f;

	// Moments of a clip looked at to find the bones it moves.
	constexpr int32 busClipSamples = 12;

	// The gun shoots once it is this close to all the way out, seconds.
	constexpr float busGunOutSlack = 0.05f;

	constexpr int32 busSides = 2;

	struct FGBusClip
	{
		const UAnimSequence* sequence = nullptr;
		float length = 0.0f;

		// Mesh bones the clip moves; found the first time the clip is played.
		TArray<int32> movedBones;
		bool bMeasured = false;
	};

	// A clip to lay over the pose this frame, and the moment of it.
	struct FGBusClipSample
	{
		FGBusClip* clip = nullptr;
		float time = 0.0f;
	};

	struct FGBusWheelPose
	{
		int32 bone = INDEX_NONE;

		// Around the axle and around the steering axis, in the space of the chassis.
		FQuat rotation = FQuat::Identity;

		// Suspension travel, in the space of the chassis.
		FVector offset = FVector::ZeroVector;
	};

	enum class EGBusGunClip : uint8
	{
		None,
		Fire,
		SpinDown
	};

	void SetBusClip(FGBusClip& clip, const UAnimSequence* sequence)
	{
		clip = FGBusClip();
		clip.sequence = sequence;
		clip.length = sequence ? sequence->GetPlayLength() : 0.0f;
	}

	bool IsBusBoneMoved(const FTransform& pose, const FTransform& rest)
	{
		return !pose.GetTranslation().Equals(rest.GetTranslation(), busClipMoveDistance)
			|| FMath::RadiansToDegrees(pose.GetRotation().AngularDistance(rest.GetRotation())) > busClipMoveAngle
			|| !pose.GetScale3D().Equals(rest.GetScale3D(), busClipMoveScale);
	}

	class FGBusAnimProxy final : public FAnimInstanceProxy
	{
	public:
		using FAnimInstanceProxy::FAnimInstanceProxy;

		void PreUpdate(UAnimInstance* instance, float deltaSeconds) override
		{
			FAnimInstanceProxy::PreUpdate(instance, deltaSeconds);

			samples.Reset();
			wheels.Reset();

			const USkeletalMeshComponent* mesh = instance->GetSkelMeshComponent();
			const AGBusCar* bus = Cast<AGBusCar>(instance->GetOwningActor());
			if (!mesh || !bus)
			{
				return;
			}

			if (!bHasClips)
			{
				bHasClips = true;
				SetBusClip(doorOpen[0], bus->slideDoorLeftOpen);
				SetBusClip(doorClose[0], bus->slideDoorLeftClose);
				SetBusClip(turretDeploy[0], bus->turretDeployLeft);
				SetBusClip(turretRetract[0], bus->turretRetractLeft);
				SetBusClip(doorOpen[1], bus->slideDoorRightOpen);
				SetBusClip(doorClose[1], bus->slideDoorRightClose);
				SetBusClip(turretDeploy[1], bus->turretDeployRight);
				SetBusClip(turretRetract[1], bus->turretRetractRight);
				SetBusClip(fire, bus->turretFire);
				SetBusClip(spinDown, bus->turretSpinDown);
			}

			AdvanceGun(*bus, deltaSeconds);
			ReadWheels(*bus, *mesh);
		}

		bool Evaluate(FPoseContext& output) override
		{
			output.ResetToRefPose();
			for (const FGBusClipSample& sample : samples)
			{
				ApplyClip(output, *sample.clip, sample.time);
			}

			ApplyWheels(output);
			return true;
		}

	private:
		// Moves the doors and the gun towards what the car asks for. A door leads the gun that comes through it by the
		// car's delay on the way out, and trails it by as much on the way back in.
		void AdvanceGun(const AGBusCar& bus, float deltaSeconds)
		{
			const bool bWantsOut = bus.GetGunState() != EGBusGunState::Stowed;
			const int32 wantedSide = bus.IsGunOnLeftSide() ? 0 : 1;

			// The gun changes sides only when it is all the way in.
			if (turretTime <= 0.0f)
			{
				turretSide = wantedSide;
			}

			for (int32 side = 0; side < busSides; ++side)
			{
				const float length = doorOpen[side].length;
				const float delay = FMath::Min(bus.turretDeployDelay, length);
				const bool bOpens = bWantsOut && side == wantedSide;
				const float heldOpen = side == turretSide && turretTime > 0.0f ? FMath::Min(turretTime + delay, length) : 0.0f;
				doorTime[side] = bOpens ? FMath::Min(doorTime[side] + deltaSeconds, length) : FMath::Max(doorTime[side] - deltaSeconds, heldOpen);

				if (bOpens || doorTime[side] > 0.0f)
				{
					AddSample(doorOpen[side], doorClose[side], bOpens, length > 0.0f ? doorTime[side] / length : 1.0f);
				}
			}

			const float doorLength = doorOpen[turretSide].length;
			const float turretLength = turretDeploy[turretSide].length;
			const bool bDeploys = bWantsOut && turretSide == wantedSide;
			if (bDeploys)
			{
				const float delay = FMath::Min(bus.turretDeployDelay, doorLength);
				const float reach = doorTime[turretSide] >= doorLength ? turretLength : FMath::Max(doorTime[turretSide] - delay, 0.0f);
				turretTime = FMath::Clamp(turretTime + deltaSeconds, turretTime, FMath::Max(FMath::Min(reach, turretLength), turretTime));
			}
			else
			{
				turretTime = FMath::Max(turretTime - deltaSeconds, 0.0f);
			}

			if (bDeploys || turretTime > 0.0f)
			{
				AddSample(turretDeploy[turretSide], turretRetract[turretSide], bDeploys, turretLength > 0.0f ? turretTime / turretLength : 1.0f);
			}

			const bool bShoots = bus.GetGunState() == EGBusGunState::Firing && bDeploys && turretTime >= turretLength - busGunOutSlack;
			if (bShoots)
			{
				gunTime = gunClip == EGBusGunClip::Fire && fire.length > 0.0f ? FMath::Fmod(gunTime + deltaSeconds, fire.length) : 0.0f;
				gunClip = EGBusGunClip::Fire;
			}
			else if (gunClip == EGBusGunClip::Fire)
			{
				gunClip = EGBusGunClip::SpinDown;
				gunTime = 0.0f;
			}
			else if (gunClip == EGBusGunClip::SpinDown)
			{
				gunTime += deltaSeconds;
				if (gunTime >= spinDown.length)
				{
					gunClip = EGBusGunClip::None;
				}
			}

			if (gunClip != EGBusGunClip::None)
			{
				samples.Add({ gunClip == EGBusGunClip::Fire ? &fire : &spinDown, gunTime });
			}
		}

		// share is how far along the way out the part is, 0..1. The way back in plays its own clip when there is one.
		void AddSample(FGBusClip& outClip, FGBusClip& inClip, bool bGoesOut, float share)
		{
			if (!bGoesOut && inClip.sequence)
			{
				samples.Add({ &inClip, (1.0f - share) * inClip.length });
			}
			else if (outClip.sequence)
			{
				samples.Add({ &outClip, share * outClip.length });
			}
		}

		void ReadWheels(const AGBusCar& bus, const USkeletalMeshComponent& mesh)
		{
			UChaosWheeledVehicleMovementComponent* movement = Cast<UChaosWheeledVehicleMovementComponent>(bus.GetVehicleMovementComponent());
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

				FGBusWheelPose& pose = wheels.AddDefaulted_GetRef();
				pose.bone = bone;
				pose.rotation = FQuat(FRotator(wheel->GetRotationAngle(), wheel->GetSteerAngle(), 0.0f));
				pose.offset = -wheel->GetSuspensionAxis() * wheel->GetSuspensionOffset();
			}
		}

		// Finds the bones the clip takes away from the reference pose, so that clips for different parts can be laid over each other.
		static void MeasureClip(FGBusClip& clip, const FPoseContext& restPose)
		{
			clip.bMeasured = true;
			const FBoneContainer& bones = restPose.Pose.GetBoneContainer();
			TBitArray<> moved(false, bones.GetCompactPoseNumBones());
			for (int32 step = 0; step <= busClipSamples; ++step)
			{
				FPoseContext sampled(restPose);
				FAnimationPoseData poseData(sampled);
				const double time = static_cast<double>(clip.length) * step / busClipSamples;
				clip.sequence->GetAnimationPose(poseData, FAnimExtractContext(time, false));
				for (const FCompactPoseBoneIndex index : sampled.Pose.ForEachBoneIndex())
				{
					if (IsBusBoneMoved(sampled.Pose[index], restPose.Pose[index]))
					{
						moved[index.GetInt()] = true;
					}
				}
			}

			FString names;
			for (TConstSetBitIterator<> bone(moved); bone; ++bone)
			{
				const int32 meshBone = bones.MakeMeshPoseIndex(FCompactPoseBoneIndex(bone.GetIndex())).GetInt();
				clip.movedBones.Add(meshBone);
				names += FString::Printf(TEXT(" %s"), *bones.GetReferenceSkeleton().GetBoneName(meshBone).ToString());
			}

			UE_LOG(LogBusAnim, Verbose, TEXT("%s (%.2f s) moves:%s"), *clip.sequence->GetName(), clip.length, *names);
		}

		// Lays the clip's pose at that moment over the bones the clip moves.
		static void ApplyClip(FPoseContext& output, FGBusClip& clip, float time)
		{
			if (!clip.sequence)
			{
				return;
			}

			if (!clip.bMeasured)
			{
				FPoseContext restPose(output);
				restPose.ResetToRefPose();
				MeasureClip(clip, restPose);
			}

			if (clip.movedBones.IsEmpty())
			{
				return;
			}

			FPoseContext sampled(output);
			FAnimationPoseData poseData(sampled);
			clip.sequence->GetAnimationPose(poseData, FAnimExtractContext(static_cast<double>(FMath::Clamp(time, 0.0f, clip.length)), false));

			const FBoneContainer& bones = output.Pose.GetBoneContainer();
			for (const int32 bone : clip.movedBones)
			{
				const FCompactPoseBoneIndex index = bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(bone));
				if (index.IsValid())
				{
					output.Pose[index] = sampled.Pose[index];
				}
			}
		}

		// Spins, steers and lifts the wheel bones the way the vehicle simulation has them.
		void ApplyWheels(FPoseContext& output) const
		{
			const FBoneContainer& bones = output.Pose.GetBoneContainer();
			for (const FGBusWheelPose& wheel : wheels)
			{
				const FCompactPoseBoneIndex index = bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(wheel.bone));
				if (!index.IsValid())
				{
					continue;
				}

				// The wheel is turned in the space of the chassis, whatever its bone and the bones above it are turned like.
				FTransform parentToChassis = FTransform::Identity;
				for (FCompactPoseBoneIndex parent = bones.GetParentBoneIndex(index); parent.IsValid(); parent = bones.GetParentBoneIndex(parent))
				{
					parentToChassis = parentToChassis * output.Pose[parent];
				}

				FTransform wheelToChassis = output.Pose[index] * parentToChassis;
				wheelToChassis.SetRotation((wheel.rotation * wheelToChassis.GetRotation()).GetNormalized());
				wheelToChassis.AddToTranslation(wheel.offset);
				output.Pose[index] = wheelToChassis.GetRelativeTransform(parentToChassis);
			}
		}

		FGBusClip doorOpen[busSides];
		FGBusClip doorClose[busSides];
		FGBusClip turretDeploy[busSides];
		FGBusClip turretRetract[busSides];
		FGBusClip fire;
		FGBusClip spinDown;
		bool bHasClips = false;

		// Seconds of the way out a door or the gun has behind it.
		float doorTime[busSides] = { 0.0f, 0.0f };
		float turretTime = 0.0f;

		// The side the gun is on or was last on: 0 left, 1 right.
		int32 turretSide = 0;

		EGBusGunClip gunClip = EGBusGunClip::None;
		float gunTime = 0.0f;

		// What this frame's pose is made of; written on the game thread before the pose is evaluated.
		TArray<FGBusClipSample, TInlineAllocator<4>> samples;
		TArray<FGBusWheelPose, TInlineAllocator<6>> wheels;
	};
}

FAnimInstanceProxy* UGBusAnimInstance::CreateAnimInstanceProxy()
{
	return new FGBusAnimProxy(this);
}

void UGBusAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* proxy)
{
	delete proxy;
}
