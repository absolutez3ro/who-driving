#include "G_Robot_Animation.h"

#include "Animation/AnimationPoseData.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GPlayerCar.h"
#include "GVehicleCombatAnimInstance.h"
#include "GVehicleCombatComponent.h"
#include "GVehicleWeapon.h"
#include "GVehicleSeatingComponent.h"
#include "TwoBoneIK.h"
#include "Whos_DrivingCharacter.h"
#include "UObject/ConstructorHelpers.h"

UGRobotAnimationSet::UGRobotAnimationSet()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> body(
		TEXT("/Game/Assets/Characters/Robot/Meshes/SKM_RobotFirstPerson.SKM_RobotFirstPerson"));
	firstPersonBody = body.Object;
}

bool UGRobotAnimationSet::CanDrive(const USkeleton* skeleton) const
{
	for (const auto* clip : {driveSteer.Get(), driveThrottle.Get(), driveBrake.Get(), driveLookYaw.Get(), driveLookPitch.Get()})
	{
		if (!clip || clip->GetSkeleton() != skeleton)
		{
			return false;
		}
	}
	return true;
}

const FGRobotSeatClips* UGRobotAnimationSet::FindSeat(int32 seatIndex) const
{
	if (seatIndex < 0 || seatIndex > static_cast<int32>(EGVehicleSeat::RearRight))
	{
		return nullptr;
	}
	return seats.Find(static_cast<EGVehicleSeat>(seatIndex));
}

UAnimSequence* UGRobotAnimationSet::FindClip(int32 sourceSeat, int32 targetSeat) const
{
	const FGRobotSeatClips* row = FindSeat(sourceSeat);
	if (!row)
	{
		return nullptr;
	}
	if (targetSeat != sourceSeat && FindSeat(targetSeat))
	{
		if (UAnimSequence* clip = row->transfers.FindRef(static_cast<EGVehicleSeat>(targetSeat)))
		{
			return clip;
		}
	}
	return row->window;
}

namespace
{
struct FGRobotArm
{
	FVector elbow = FVector::ZeroVector;
	FVector hand = FVector::ZeroVector;
	FQuat rotation = FQuat::Identity;
	float weight = 0.0f;
	bool robotSpace = false;
};

FCompactPoseBoneIndex FindBone(const FBoneContainer& bones, FName name)
{
	const int32 index = bones.GetPoseBoneIndexForBoneName(name);
	return index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(index));
}

// The hidden gameplay meshes still evaluate locomotion, weapon montages and notifies.
// Capture their transforms on the game thread before evaluating the visible robot.
struct FGRobotAnimationProxy final : public FAnimInstanceProxy
{
	explicit FGRobotAnimationProxy(UAnimInstance* instance)
		: FAnimInstanceProxy(instance)
	{
	}

	void PreUpdate(UAnimInstance* instance, float deltaSeconds) override;
	bool Evaluate(FPoseContext& output) override;

private:
	void CapturePose(USkeletalMeshComponent* source, USkeletalMeshComponent* robot);
	void UpdateSeat(AWhos_DrivingCharacter* character, USkeletalMeshComponent* robot, UGVehicleCombatAnimInstance* combatPose);
	void ApplyArm(FCSPose<FCompactPose>& pose, const FGRobotArm& target, FName handName) const;
	void ApplyAim(FCSPose<FCompactPose>& pose) const;
	void BlendDriving(FPoseContext& output) const;
	void AnimateWeapon(FCSPose<FCompactPose>& pose) const;

	const UGRobotAnimationSet* driving = nullptr;
	float driveWeight = 0.0f;
	float steer = 0.0f;
	float throttle = 0.0f;
	float brake = 0.0f;
	FRotator view = FRotator::ZeroRotator;
	float kick = 0.0f;
	float reload = 0.0f;
	bool leftGrip = false;
	FTransform magazineInHand = FTransform::Identity;

	TArray<FTransform> sourcePose;
	TArray<int32> sourceIndices;
	TArray<FQuat> basisOffsets;
	TWeakObjectPtr<USkeletalMesh> cachedSource;
	TWeakObjectPtr<USkeletalMesh> cachedRobot;
	TWeakObjectPtr<UAnimSequence> cachedTransfer;
	FVector clipTravel = FVector::ZeroVector;
	FVector origin = FVector::ZeroVector;
	FRotator aim = FRotator::ZeroRotator;
	FGRobotArm leftArm;
	FGRobotArm rightArm;
	UAnimSequence* sequence = nullptr;
	float time = 0.0f;
};

void FGRobotAnimationProxy::CapturePose(USkeletalMeshComponent* source, USkeletalMeshComponent* robot)
{
	USkeletalMesh* driver = source->GetSkeletalMeshAsset();
	USkeletalMesh* mesh = robot->GetSkeletalMeshAsset();
	if (cachedSource != driver || cachedRobot != mesh)
	{
		cachedSource = driver;
		cachedRobot = mesh;
		const FReferenceSkeleton& skeleton = mesh->GetRefSkeleton();
		sourceIndices.SetNum(skeleton.GetNum());
		basisOffsets.SetNum(skeleton.GetNum());
		for (int32 index = 0; index < skeleton.GetNum(); ++index)
		{
			const int32 match = source->GetBoneIndex(skeleton.GetBoneName(index));
			sourceIndices[index] = match;
			basisOffsets[index] = FQuat::Identity;
			if (match != INDEX_NONE)
			{
				const FQuat sourceInverse(driver->GetRefBasesInvMatrix()[match].ToQuat());
				const FQuat robotInverse(mesh->GetRefBasesInvMatrix()[index].ToQuat());
				basisOffsets[index] = (sourceInverse * robotInverse.Inverse()).GetNormalized();
			}
		}
	}
	sourcePose = source->GetComponentSpaceTransforms();
}

void FGRobotAnimationProxy::PreUpdate(UAnimInstance* instance, float deltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(instance, deltaSeconds);
	sequence = nullptr;
	driving = nullptr;
	driveWeight = kick = reload = 0.0f;
	leftGrip = false;
	aim = FRotator::ZeroRotator;
	leftArm.weight = 0.0f;
	rightArm.weight = 0.0f;
	sourcePose.Reset();
	USkeletalMeshComponent* robot = instance->GetSkelMeshComponent();
	USkeletalMeshComponent* source = Cast<USkeletalMeshComponent>(robot->GetAttachParent());
	if (!source || !source->GetSkeletalMeshAsset() || !robot->GetSkeletalMeshAsset())
	{
		return;
	}
	CapturePose(source, robot);
	AWhos_DrivingCharacter* character = Cast<AWhos_DrivingCharacter>(robot->GetOwner());
	if (character && source == character->GetMesh())
	{
		UpdateSeat(character, robot, Cast<UGVehicleCombatAnimInstance>(source->GetAnimInstance()));
	}
}

void FGRobotAnimationProxy::UpdateSeat(AWhos_DrivingCharacter* character, USkeletalMeshComponent* robot,
	UGVehicleCombatAnimInstance* combatPose)
{
	UGVehicleCombatComponent* combat = character->GetCombatComponent();
	const UGRobotAnimationSet* clips = combat->robotAnimations;
	AGPlayerCar* vehicle = combat->GetVehicle();
	const int32 seat = combat->GetSeatIndex();
	const FGRobotSeatClips* row = clips ? clips->FindSeat(seat) : nullptr;
	if (!vehicle || !row)
	{
		return;
	}

	UGVehicleSeatingComponent* seating = vehicle->GetSeatingComponent();
	float progress = 0.0f;
	const int32 target = seating->GetTransferTarget(seat, combat->GetServerTime(), progress);
	UAnimSequence* clip = clips->FindClip(seat, target);
	if (!clip || clip->GetSkeleton() != robot->GetSkeletalMeshAsset()->GetSkeleton())
	{
		return;
	}

	sequence = clip;
	origin = row->poseOffset;
	const float window = combat->GetWindowAlpha();
	view = character->GetActorTransform().InverseTransformVectorNoScale(combat->GetAimDirection()).Rotation();
	if ((seat == 0 || target == 0) && clips->CanDrive(clip->GetSkeleton()))
	{
		driving = clips;
		steer = 0.5f + 0.5f * vehicle->GetSteeringWheelAngle() / AGPlayerCar::MaxWheelTravel;
		throttle = vehicle->GetAcceleratorTravel();
		brake = vehicle->GetBrakeTravel();
		driveWeight = target == INDEX_NONE ? 1.0f - FMath::SmoothStep(0.0f, 0.30f, window)
			: 1.0f - FMath::SmoothStep(0.0f, 0.22f, seat == 0 ? progress : 1.0f - progress);
	}
	const float outside = FMath::SmoothStep(0.91f, 1.0f, window);
	AGVehicleWeapon* weapon = combat->GetCurrentWeapon();
	if (weapon && weapon->GetDefinition() && target == INDEX_NONE)
	{
		const float now = combat->GetServerTime();
		const auto* gun = weapon->GetThirdPersonMesh();
		leftGrip = driving && seat == 0 && window < UGRobotAnimationSet::GripChangeAlpha &&
			weapon->GetDefinition()->bUsableByDriverInCabin;
		const float elapsed = now - combat->GetCosmeticShotTime();
		const float ready = 1.0f - FMath::SmoothStep(0.0f, 0.12f, window) + outside;
		if (elapsed >= 0.0f && elapsed < 0.19f)
		{
			kick = ready * FMath::SmoothStep(0.0f, 0.032f, elapsed) * (1.0f - FMath::SmoothStep(0.032f, 0.19f, elapsed));
		}
		if (weapon->IsReloading())
		{
			const float phase = (now - weapon->GetActionStartTime()) /
				FMath::Max(0.1f, weapon->GetReloadEndTime() - weapon->GetActionStartTime());
			reload = ready * FMath::SmoothStep(0.0f, 0.22f, phase) * (1.0f - FMath::SmoothStep(0.74f, 1.0f, phase));
			const auto* definition = weapon->GetDefinition();
			magazineInHand = gun->GetSocketTransform(definition->MagazineSocket, RTS_Component)
				* definition->GripOffset * robot->GetSocketTransform(definition->GripSocket, RTS_ParentBoneSpace);
		}
	}
	if (combatPose)
	{
		// Ease the hands off the weapon targets while the transfer clip takes over.
		const float ready = target != INDEX_NONE
			? 1.0f - FMath::SmoothStep(0.0f, 0.18f, FMath::Min(progress, 1.0f - progress))
			: 1.0f - FMath::SmoothStep(0.0f, 0.12f, window) + outside;
		leftArm = {combatPose->leftElbowLocation, combatPose->leftHandLocation, combatPose->leftHandRotation.Quaternion(),
			ready * FMath::Lerp(combatPose->leftHandIkAlpha, 1.0f, reload)};
		rightArm = {combatPose->rightElbowLocation, combatPose->rightHandLocation, combatPose->rightHandRotation.Quaternion(),
			ready * FMath::Lerp(combatPose->handIkAlpha, 1.0f, reload)};
		if (weapon && weapon->GetDefinition() && rightArm.weight > 0.0f)
		{
			// Solve against the visible skeleton's own socket, not the hidden donor wrist.
			const auto* definition = weapon->GetDefinition();
			const FQuat socket = robot->GetSocketTransform(definition->GripSocket, RTS_ParentBoneSpace).GetRotation();
			const FQuat grip = socket * definition->GripOffset.GetRotation();
			rightArm.rotation = robot->GetComponentQuat().Inverse() * combat->GetAimRotation().Quaternion() *
				definition->MeshForwardRotation.Quaternion() * grip.Inverse();
			rightArm.robotSpace = true;
		}
	}
	if (target != INDEX_NONE)
	{
		time = clip == row->window ? 0.0f : progress * clip->GetPlayLength();
		const FGRobotSeatClips* destination = clips->FindSeat(target);
		const UGVehicleSeatComponent* anchor = seating->GetSeatComponent(target);
		if (!destination || !anchor)
		{
			return;
		}
		// Fit authored pelvis travel to the actual distance between the two seat anchors.
		if (cachedTransfer != clip)
		{
			cachedTransfer = clip;
			clipTravel = FVector::ZeroVector;
			const int32 pelvis = clip->GetSkeleton()->GetReferenceSkeleton().FindBoneIndex(TEXT("pelvis"));
			if (pelvis != INDEX_NONE && clip != row->window)
			{
				const auto pelvisAt = [clip, pelvis](double sampleTime)
				{
					const FAnimExtractContext context(sampleTime, false);
					FTransform root;
					FTransform local;
					clip->GetBoneTransform(root, FSkeletonPoseBoneIndex(0), context, false);
					clip->GetBoneTransform(local, FSkeletonPoseBoneIndex(pelvis), context, false);
					return root.TransformPosition(local.GetLocation());
				};
				clipTravel = pelvisAt(clip->GetPlayLength()) - pelvisAt(0.0);
				// The front and rear cushions intentionally have different heights.
				clipTravel.Z = 0.0;
			}
		}
		const FVector endPoint = anchor->GetComponentTransform().TransformPosition(anchor->characterOffset.GetLocation());
		const FVector travel = robot->GetComponentTransform().InverseTransformVectorNoScale(endPoint - character->GetActorLocation());
		origin += (travel + destination->poseOffset - origin - clipTravel) * FMath::SmoothStep(0.0f, 1.0f, progress);
		if (target == 0)
		{
			// The drive clip has no baked travel. Move its root to the destination as it takes over.
			origin = FMath::Lerp(origin, travel + destination->poseOffset, driveWeight);
		}
		return;
	}

	time = window * clip->GetPlayLength();
	aim = view * outside;
}

void FGRobotAnimationProxy::ApplyArm(FCSPose<FCompactPose>& pose, const FGRobotArm& target, FName handName) const
{
	if (target.weight <= 0.0f)
	{
		return;
	}
	const FBoneContainer& bones = GetRequiredBones();
	const FCompactPoseBoneIndex hand = FindBone(bones, handName);
	if (!hand.IsValid())
	{
		return;
	}
	const FCompactPoseBoneIndex elbow = bones.GetParentBoneIndex(hand);
	const FCompactPoseBoneIndex shoulder = bones.GetParentBoneIndex(elbow);
	FTransform upper = pose.GetComponentSpaceTransform(shoulder);
	FTransform lower = pose.GetComponentSpaceTransform(elbow);
	FTransform wrist = pose.GetComponentSpaceTransform(hand);
	const FVector goal = FMath::Lerp(wrist.GetLocation(), target.hand, target.weight);
	AnimationCore::SolveTwoBoneIK(upper, lower, wrist, target.elbow, goal, false, 1.0, 1.0);
	const int32 index = bones.MakeMeshPoseIndex(hand).GetInt();
	if (!basisOffsets.IsValidIndex(index))
	{
		return;
	}
	wrist.SetRotation(FQuat::Slerp(wrist.GetRotation(), target.robotSpace ? target.rotation : target.rotation * basisOffsets[index], target.weight));
	pose.SetComponentSpaceTransform(shoulder, upper);
	pose.SetComponentSpaceTransform(elbow, lower);
	pose.SetComponentSpaceTransform(hand, wrist);
}

void FGRobotAnimationProxy::ApplyAim(FCSPose<FCompactPose>& pose) const
{
	const FCompactPoseBoneIndex chest = FindBone(GetRequiredBones(), TEXT("spine_03"));
	const FCompactPoseBoneIndex head = FindBone(GetRequiredBones(), TEXT("head"));
	if (!chest.IsValid() || !head.IsValid())
	{
		return;
	}
	// waist_tip is a sibling of spine_03, so rotating the chest leaves the spring fixed.
	FTransform torso = pose.GetComponentSpaceTransform(chest);
	const FQuat yaw(FVector::UpVector, FMath::DegreesToRadians(aim.Yaw));
	torso.SetRotation(yaw * torso.GetRotation());
	pose.SetComponentSpaceTransform(chest, torso);
	FTransform display = pose.GetComponentSpaceTransform(head);
	const FVector right = yaw.RotateVector(-FVector::ForwardVector);
	const double pitch = FMath::Clamp(double(aim.Pitch), -35.0, 45.0);
	display.SetRotation(FQuat(right, FMath::DegreesToRadians(-pitch)) * display.GetRotation());
	pose.SetComponentSpaceTransform(head, display);
	ApplyArm(pose, leftArm, TEXT("hand_l"));
	ApplyArm(pose, rightArm, TEXT("hand_r"));
}

void FGRobotAnimationProxy::BlendDriving(FPoseContext& output) const
{
	const auto sample = [](FPoseContext& context, UAnimSequence* clip, float position)
	{
		context.ResetToRefPose();
		FAnimationPoseData data(context);
		clip->GetAnimationPose(data, FAnimExtractContext(double(clip->GetPlayLength() * position), false));
	};
	FPoseContext wheel(output), gas(output), stop(output), yaw(output), pitch(output);
	sample(wheel, driving->driveSteer, steer);
	sample(gas, driving->driveThrottle, throttle);
	sample(stop, driving->driveBrake, brake);
	const float horizontal = FMath::Clamp(float(view.Yaw), -112.0f, 92.0f);
	const float vertical = FMath::Clamp(float(view.Pitch), -11.0f, 12.0f);
	sample(yaw, driving->driveLookYaw, 0.5f - 0.5f * horizontal / (horizontal > 0 ? 92.0f : 112.0f));
	sample(pitch, driving->driveLookPitch, 0.5f + 0.5f * vertical / (vertical > 0 ? 12.0f : 11.0f));

	const FBoneContainer& bones = GetRequiredBones();
	const auto rightLeg = FindBone(bones, TEXT("thigh_r"));
	const auto leftLeg = FindBone(bones, TEXT("thigh_l"));
	const auto arm = FindBone(bones, TEXT("upperarm_l"));
	const auto neck = FindBone(bones, TEXT("neck_01"));
	for (const auto bone : output.Pose.ForEachBoneIndex())
	{
		const auto under = [&](FCompactPoseBoneIndex parent)
		{
			return parent.IsValid() && (bone == parent || bones.BoneIsChildOf(bone, parent));
		};
		FTransform joint = wheel.Pose[bone];
		if (under(rightLeg))
		{
			joint = gas.Pose[bone];
		}
		else if (under(leftLeg))
		{
			joint = stop.Pose[bone];
		}
		else if (under(arm) || under(neck))
		{
			// Pedal clips keep the upper body at the neutral aim. Apply only the pitch delta.
			joint = yaw.Pose[bone];
			const FQuat delta = stop.Pose[bone].GetRotation().Inverse() * pitch.Pose[bone].GetRotation();
			joint.SetRotation((joint.GetRotation() * delta).GetNormalized());
			joint.AddToTranslation(pitch.Pose[bone].GetLocation() - stop.Pose[bone].GetLocation());
		}
		wheel.Pose[bone] = joint;
	}

	// Local-space pitch and yaw do not commute. Restore the common sight line
	// after combining the arm, head and steering motion, preserving the baked cant.
	FCSPose<FCompactPose> combined, neutral;
	combined.InitPose(wheel.Pose);
	neutral.InitPose(stop.Pose);
	const FQuat look = FRotator(vertical, horizontal + 90.0, 0.0).Quaternion() *
		FQuat(FVector::UpVector, -HALF_PI);
	for (FName name : {FName(TEXT("hand_l")), FName(TEXT("head"))})
	{
		const auto bone = FindBone(bones, name);
		if (!bone.IsValid())
		{
			continue;
		}
		FTransform joint = combined.GetComponentSpaceTransform(bone);
		joint.SetRotation((look * neutral.GetComponentSpaceTransform(bone).GetRotation()).GetNormalized());
		if (name == TEXT("hand_l") && steer < 0.5f)
		{
			// Clear the steering hand as it crosses the top of the rim on a left turn.
			const float reach = FMath::Square(1.0f - 2.0f * steer) * FMath::SmoothStep(-26.0f, 10.0f, horizontal);
			const FVector clearance(0.0, 3.2 * reach, 11.0 * reach * (1.0f - FMath::SmoothStep(33.0f, 70.0f, horizontal)));
			const FVector pole = combined.GetComponentSpaceTransform(bones.GetParentBoneIndex(bone)).GetLocation();
			ApplyArm(combined, {pole, joint.GetLocation() + clearance, joint.GetRotation(), 1.0f, true}, name);
		}
		else
		{
			combined.SetComponentSpaceTransform(bone, joint);
		}
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(combined, wheel.Pose);
	for (const auto bone : output.Pose.ForEachBoneIndex())
	{
		output.Pose[bone].BlendWith(wheel.Pose[bone], driveWeight);
	}
}

void FGRobotAnimationProxy::AnimateWeapon(FCSPose<FCompactPose>& pose) const
{
	const FBoneContainer& bones = GetRequiredBones();
	const FName name = leftGrip ? TEXT("hand_l") : TEXT("hand_r");
	const auto hand = FindBone(bones, name);
	if (!hand.IsValid())
	{
		return;
	}
	const FTransform grip = pose.GetComponentSpaceTransform(hand);
	const FQuat sight = FRotator(view.Pitch, view.Yaw + 90.0, 0.0).Quaternion();
	const FVector pull = sight.RotateVector(FVector(-3.0 * kick - 12.0 * reload, (leftGrip ? 5.0 : -5.0) * reload,
		1.0 * kick - 6.0 * reload));
	const FQuat turn = FRotator(8.0 * kick + 18.0 * reload, 0.0, (leftGrip ? -32.0 : 32.0) * reload).Quaternion();
	const FVector pole = pose.GetComponentSpaceTransform(bones.GetParentBoneIndex(hand)).GetLocation();
	const FQuat orientation = (sight * turn * sight.Inverse() * grip.GetRotation()).GetNormalized();
	ApplyArm(pose, {pole, grip.GetLocation() + pull, orientation, 1.0f, true}, name);
	if (!leftGrip && reload > 0.0f)
	{
		// Follow the animated magazine without moving the steering hand on driver reloads.
		const FTransform mag = magazineInHand * pose.GetComponentSpaceTransform(hand);
		ApplyArm(pose, {leftArm.elbow, mag.TransformPosition(FVector(5.0, -6.0, -4.0)), leftArm.rotation, reload},
			TEXT("hand_l"));
	}
}

bool FGRobotAnimationProxy::Evaluate(FPoseContext& output)
{
	output.ResetToRefPose();
	if (sequence)
	{
		FAnimationPoseData data(output);
		sequence->GetAnimationPose(data, FAnimExtractContext(double(time), false));
		FCSPose<FCompactPose> pose;
		output.Pose[FCompactPoseBoneIndex(0)].AddToTranslation(origin);
		pose.InitPose(output.Pose);
		ApplyAim(pose);
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(pose, output.Pose);
		if (driving && driveWeight > 0.0f)
		{
			output.Pose[FCompactPoseBoneIndex(0)].AddToTranslation(-origin);
			BlendDriving(output);
			output.Pose[FCompactPoseBoneIndex(0)].AddToTranslation(origin);
		}
		if (kick > 0.0f || reload > 0.0f)
		{
			pose.InitPose(output.Pose);
			AnimateWeapon(pose);
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(pose, output.Pose);
		}
	}
	else if (!sourcePose.IsEmpty())
	{
		FCSPose<FCompactPose> pose;
		pose.InitPose(output.Pose);
		const FBoneContainer& bones = GetRequiredBones();
		const FCompactPoseBoneIndex pelvis = FindBone(bones, TEXT("pelvis"));
		for (FCompactPoseBoneIndex bone : pose.GetPose().ForEachBoneIndex())
		{
			const int32 index = GetRequiredBones().MakeMeshPoseIndex(bone).GetInt();
			if (!sourceIndices.IsValidIndex(index) || !sourcePose.IsValidIndex(sourceIndices[index]))
			{
				continue;
			}
			const FTransform& source = sourcePose[sourceIndices[index]];
			FTransform transform = pose.GetComponentSpaceTransform(bone);
			transform.SetRotation(source.GetRotation() * basisOffsets[index]);
			if (bone.GetInt() == 0 || bone == pelvis)
			{
				transform.SetLocation(source.GetLocation());
			}
			pose.SetComponentSpaceTransform(bone, transform);
		}
		// Match the driver wrists even when the two reference arm poses differ.
		for (FName name : {FName(TEXT("hand_l")), FName(TEXT("hand_r"))})
		{
			const FCompactPoseBoneIndex hand = FindBone(bones, name);
			if (!hand.IsValid())
			{
				continue;
			}
			const FCompactPoseBoneIndex elbow = bones.GetParentBoneIndex(hand);
			const int32 wristIndex = sourceIndices[bones.MakeMeshPoseIndex(hand).GetInt()];
			const int32 elbowIndex = sourceIndices[bones.MakeMeshPoseIndex(elbow).GetInt()];
			if (sourcePose.IsValidIndex(wristIndex) && sourcePose.IsValidIndex(elbowIndex))
			{
				const FTransform& wrist = sourcePose[wristIndex];
				ApplyArm(pose, {sourcePose[elbowIndex].GetLocation(), wrist.GetLocation(), wrist.GetRotation(), 1.0f}, name);
			}
		}
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(pose, output.Pose);
	}
	return true;
}
}

FAnimInstanceProxy* UGRobotAnimInstance::CreateAnimInstanceProxy()
{
	return new FGRobotAnimationProxy(this);
}

void UGRobotAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* proxy)
{
	delete static_cast<FGRobotAnimationProxy*>(proxy);
}
