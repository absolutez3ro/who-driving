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

FTransform UGRobotAnimationSet::RightWristInGun()
{
	// Measured from the closed right glove on A_DriveSteer at its midpoint.
	const FQuat orientation = FRotationMatrix::MakeFromXZ(FVector(-0.4583, -0.1338, 0.8787),
		FVector(0.8851, 0.0211, 0.4649)).ToQuat();
	return FTransform(orientation, FVector(-3.0, -9.1, -9.0));
}

FVector UGRobotAnimationSet::EyePosition(const FVector& head, const FVector& chest, const FRotator& aim, float passengerWeight) const
{
	const FRotator facing(0, aim.Yaw, 0);
	FVector eye = head + facing.RotateVector(eyeOffset);
	const double aboveChest = 1.0 - FMath::SmoothStep(24.0, 39.0, FVector::Dist2D(eye, chest));
	eye.Z += aboveChest * FMath::Clamp(chest.Z + chestClearance - eye.Z, 0.0, 8.0);
	// Keep the normal eye height and use the same origin for the camera and weapon IK.
	return eye + facing.Vector() * (passengerLookDownOffset * passengerWeight * FMath::SmoothStep(12.0, 55.0, -aim.Pitch));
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
	void HoldWeapon(FPoseContext& output) const;
	const UGRobotAnimationSet* gripSet = nullptr;
	float ads = 0.0f;
	float gripWeight = 0.0f;
	bool pistol = false;
	FTransform bodyToActor = FTransform::Identity;
	FVector lens = FVector::ZeroVector;
	FQuat meshForward = FQuat::Identity;
	void AnimateWeapon(FCSPose<FCompactPose>& pose) const;

	const UGRobotAnimationSet* driving = nullptr;
	float driveWeight = 0.0f;
	float steer = 0.0f;
	float throttle = 0.0f;
	float brake = 0.0f;
	FRotator view = FRotator::ZeroRotator;
	float passengerWeight = 0.f;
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
	gripSet = nullptr;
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
	passengerWeight = seat > 0 ? 1.f - window : 0.f;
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
		const auto* gunData = weapon->GetDefinition();
		if (clips->CanDrive(clip->GetSkeleton()) && gun->DoesSocketExist(TEXT("OpticSocket")))
		{
			for (const auto& attachment : gunData->Attachments)
			{
				if (attachment.Socket == TEXT("OpticSocket") && attachment.Mesh)
				{
					gripSet = clips;
					ads = combat->GetAimAlpha();
					pistol = gunData->bUsableByDriverInCabin;
					bodyToActor = robot->GetComponentTransform().GetRelativeTransform(character->GetActorTransform());
					meshForward = gunData->MeshForwardRotation.Quaternion();
					const FTransform optic = attachment.Offset * gun->GetSocketTransform(attachment.Socket, RTS_Component);
					// Centre of the transparent aperture of SM_Sight, in attachment space.
					lens = optic.TransformPosition(FVector(0.0, 5.85, 4.48));
					break;
				}
			}
		}
		const float elapsed = now - combat->GetCosmeticShotTime();
		const float ready = 1.0f - FMath::SmoothStep(0.0f, 0.12f, window) + outside;
		gripWeight = ready;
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
				* (gripSet ? UGRobotAnimationSet::RightWristInGun().Inverse() :
					definition->GripOffset * robot->GetSocketTransform(definition->GripSocket, RTS_ParentBoneSpace));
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
	if (gripSet && !leftGrip)
	{
		// Turning in the seat keeps the shoulders within reach when aiming to either side.
		aim.Yaw = view.Yaw * gripWeight;
	}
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
	if (!gripSet)
	{
		ApplyArm(pose, leftArm, TEXT("hand_l"));
		ApplyArm(pose, rightArm, TEXT("hand_r"));
	}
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
	using Limits = UGRobotAnimationSet;
	const float horizontal = FMath::Clamp(float(view.Yaw), Limits::MinYaw, Limits::MaxYaw);
	const float vertical = FMath::Clamp(float(view.Pitch), Limits::MinPitch, Limits::MaxPitch);
	sample(yaw, driving->driveLookYaw, 0.5f - 0.5f * horizontal / (horizontal > 0 ? Limits::MaxYaw : -Limits::MinYaw));
	sample(pitch, driving->driveLookPitch, 0.5f + 0.5f * vertical / (vertical > 0 ? Limits::MaxPitch : -Limits::MinPitch));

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
	// after combining the arm, head and steering motion.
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
		if (name == TEXT("hand_l"))
		{
			// Roll the wrist and the socket together. The Blender proxy was canted
			// 53 degrees. Keep 15 degrees with the taller M8 optic.
			const FQuat roll(FVector::YAxisVector, FMath::DegreesToRadians(38.0));
			joint.SetRotation((look * roll * neutral.GetComponentSpaceTransform(bone).GetRotation()).GetNormalized());
			// Clear the steering hand as it crosses the top of the rim on a left turn.
			const float reach = FMath::Square(FMath::Max(0.0f, 1.0f - 2.0f * steer)) * FMath::SmoothStep(-26.0f, 10.0f, horizontal);
			// Lower the optic below the road sightline only in the forward lane.
			const float lower = (1.0f - FMath::SmoothStep(5.0f, 32.0f, FMath::Abs(horizontal))) * (1.0f - reach);
			const FVector clearance(0.0, 3.2 * reach, -5.0 * lower + 11.0 * reach * (1.0f - FMath::SmoothStep(33.0f, 70.0f, horizontal)));
			const FVector pole = combined.GetComponentSpaceTransform(bones.GetParentBoneIndex(bone)).GetLocation();
			ApplyArm(combined, {pole, joint.GetLocation() + clearance, joint.GetRotation(), 1.0f, true}, name);

			// Open the thumb around the backstrap and the index around the wider trigger guard.
			const FVector gripUp = (joint.GetRotation() * driving->driverGrip.GetRotation()).GetAxisZ();
			const auto adjustFinger = [&](FName finger, double degrees)
			{
				const auto base = FindBone(bones, finger);
				if (base.IsValid())
				{
					FTransform knuckle = combined.GetComponentSpaceTransform(base);
					knuckle.SetRotation(FQuat(gripUp, FMath::DegreesToRadians(degrees)) * knuckle.GetRotation());
					combined.SetComponentSpaceTransform(base, knuckle);
				}
			};
			adjustFinger(TEXT("thumb_01_l"), 20.0);
			adjustFinger(TEXT("thumb_02_l"), -5.0);
			adjustFinger(TEXT("thumb_03_l"), -18.0);
			adjustFinger(TEXT("index_01_l"), -17.0);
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

void FGRobotAnimationProxy::HoldWeapon(FPoseContext& output) const
{
	const FBoneContainer& bones = GetRequiredBones();
	const auto head = FindBone(bones, TEXT("head"));
	const auto chest = FindBone(bones, TEXT("spine_03"));
	const auto left = FindBone(bones, TEXT("hand_l"));
	const auto right = FindBone(bones, TEXT("hand_r"));
	if (!head.IsValid() || !chest.IsValid() || !left.IsValid() || !right.IsValid())
	{
		return;
	}

	if (!leftGrip)
	{
		// The seat clips leave the fingers open. Copy just the curled digits from the
		// neutral steering/pistol pose and keep both wrists free for the grip solve.
		FPoseContext grasp(output);
		grasp.ResetToRefPose();
		FAnimationPoseData data(grasp);
		gripSet->driveSteer->GetAnimationPose(data, FAnimExtractContext(double(gripSet->driveSteer->GetPlayLength() * 0.5f), false));
		for (const auto bone : output.Pose.ForEachBoneIndex())
		{
			if (bones.BoneIsChildOf(bone, right) || bones.BoneIsChildOf(bone, left))
			{
				output.Pose[bone].BlendWith(grasp.Pose[bone], gripWeight);
			}
		}
	}

	FCSPose<FCompactPose> pose;
	pose.InitPose(output.Pose);
	// Read this frame's head, including steering and window motion. Last frame's
	// camera would leave the sight lagging behind the car on every turn.
	const auto inActor = [&](FCompactPoseBoneIndex bone)
	{
		return bodyToActor.TransformPosition(pose.GetComponentSpaceTransform(bone).GetLocation());
	};
	const FVector eye = bodyToActor.InverseTransformPosition(gripSet->EyePosition(inActor(head), inActor(chest), view, passengerWeight));
	const FQuat look = bodyToActor.GetRotation().Inverse() * view.Quaternion();
	const FVector low = pistol ? FVector(43, 12, -8) : FVector(37, 12, -6);
	const FVector raised(pistol ? 41 : 36, 0, 0);
	const FQuat gunRotation = look * meshForward;
	const FTransform wrist = leftGrip ? gripSet->driverGrip.Inverse() : UGRobotAnimationSet::RightWristInGun();
	// Turn the open side of the curled fingers inward toward the pistol grip or fore-end.
	const FQuat palm = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(pistol ? 25.0 : 39.0)) *
		FQuat(FVector::YAxisVector, FMath::DegreesToRadians(pistol ? 12.0 : 65.0));
	const FTransform support(palm * gripSet->driverGrip.GetRotation().Inverse(),
		pistol ? FVector(3.6, -11.2, -11.5) : FVector(5.6, 7.0, 0.5));
	const FVector axis = look.GetAxisX();
	FVector center = eye + look.RotateVector(FMath::Lerp(low, raised, ads));

	// Pull the gun along the sight line until both wrists are within reach.
	// Independent IK clamping would separate the support hand from the gun.
	const auto fitArm = [&](FCompactPoseBoneIndex hand, const FTransform& target)
	{
		const auto elbow = bones.GetParentBoneIndex(hand);
		const auto shoulder = bones.GetParentBoneIndex(elbow);
		const FVector upper = pose.GetComponentSpaceTransform(shoulder).GetLocation();
		const FVector lower = pose.GetComponentSpaceTransform(elbow).GetLocation();
		const double reach = FVector::Distance(upper, lower) +
			FVector::Distance(lower, pose.GetComponentSpaceTransform(hand).GetLocation()) - 0.25;
		const FVector toGrip = center + gunRotation.RotateVector(target.GetLocation() - lens) - upper;
		const double along = toGrip.Dot(axis);
		const double limit = FMath::Sqrt(FMath::Max(0.0, reach * reach - (toGrip - along * axis).SizeSquared()));
		const double clearance = FMath::Max(0.0, (center - eye).Dot(axis) - 28.0);
		center -= axis * FMath::Clamp(along - limit, 0.0, clearance);
	};
	fitArm(leftGrip ? left : right, wrist);
	if (!leftGrip)
	{
		fitArm(left, support);
	}
	const FTransform gun(gunRotation, center - gunRotation.RotateVector(lens));
	auto place = [&](FName name, FTransform inGun, float alpha, double side)
	{
		const FTransform target = inGun * gun;
		const FVector pole = eye + look.RotateVector(FVector(0, side * 32, -42));
		ApplyArm(pose, {pole, target.GetLocation(), target.GetRotation(), alpha, true}, name);
	};
	if (leftGrip)
	{
		// Preserve the authored wheel clearance outside ADS.
		place(TEXT("hand_l"), wrist, ads * gripWeight, -1);
	}
	else
	{
		place(TEXT("hand_r"), wrist, gripWeight, 1);
		place(TEXT("hand_l"), support, gripWeight, -1);
		// Bring the right thumb alongside the backstrap.
		const auto thumb = FindBone(bones, TEXT("thumb_01_r"));
		if (thumb.IsValid())
		{
			FTransform knuckle = pose.GetComponentSpaceTransform(thumb);
			knuckle.SetRotation(FQuat(gunRotation.GetAxisZ(), FMath::DegreesToRadians(19.0 * gripWeight)) * knuckle.GetRotation());
			pose.SetComponentSpaceTransform(thumb, knuckle);
		}
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(pose, output.Pose);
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
	// Keep the aperture on the sight line in ADS. The actual aim already recoils on firing.
	const float sightKick = gripSet ? kick * ads : 0.f;
	const float hipKick = kick - sightKick;
	FVector pull = sight.RotateVector(FVector(-3.0 * hipKick - 12.0 * reload, (leftGrip ? 5.0 : -5.0) * reload,
		hipKick - 6.0 * reload));
	if (sightKick > 0.f)
	{
		pull -= bodyToActor.InverseTransformVectorNoScale(view.Vector()) * (1.25 * sightKick);
	}
	const FQuat turn = FRotator(8.0 * hipKick + 18.0 * reload, 0.0, (leftGrip ? -32.0 : 32.0) * reload).Quaternion();
	const FVector pole = pose.GetComponentSpaceTransform(bones.GetParentBoneIndex(hand)).GetLocation();
	const FQuat orientation = (sight * turn * sight.Inverse() * grip.GetRotation()).GetNormalized();
	ApplyArm(pose, {pole, grip.GetLocation() + pull, orientation, 1.0f, true}, name);
	if (gripSet && !leftGrip && kick > 0.0f)
	{
		// Keep the support glove on the fore-end through the recoil arc.
		const auto support = FindBone(bones, TEXT("hand_l"));
		if (support.IsValid())
		{
			const auto target = pose.GetComponentSpaceTransform(support).GetRelativeTransform(grip) *
				pose.GetComponentSpaceTransform(hand);
			const FVector supportPole = pose.GetComponentSpaceTransform(bones.GetParentBoneIndex(support)).GetLocation();
			ApplyArm(pose, {supportPole, target.GetLocation(), target.GetRotation(), 1.0f - reload, true}, TEXT("hand_l"));
		}
	}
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
		if (gripSet && gripWeight > 0.0f)
		{
			HoldWeapon(output);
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
