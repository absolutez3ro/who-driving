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
	const float outside = FMath::SmoothStep(0.91f, 1.0f, window);
	if (combatPose)
	{
		// Ease the hands off the weapon targets while the transfer clip takes over.
		const float ready = target != INDEX_NONE
			? 1.0f - FMath::SmoothStep(0.0f, 0.18f, FMath::Min(progress, 1.0f - progress))
			: 1.0f - FMath::SmoothStep(0.0f, 0.12f, window) + outside;
		leftArm = {combatPose->leftElbowLocation, combatPose->leftHandLocation, combatPose->leftHandRotation.Quaternion(),
			ready * combatPose->leftHandIkAlpha};
		rightArm = {combatPose->rightElbowLocation, combatPose->rightHandLocation, combatPose->rightHandRotation.Quaternion(),
			ready * combatPose->handIkAlpha};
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
		return;
	}

	time = window * clip->GetPlayLength();
	const FVector direction = character->GetActorTransform().InverseTransformVectorNoScale(combat->GetAimDirection());
	aim = direction.Rotation() * outside;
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
	wrist.SetRotation(FQuat::Slerp(wrist.GetRotation(), target.rotation * basisOffsets[index], target.weight));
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

bool FGRobotAnimationProxy::Evaluate(FPoseContext& output)
{
	output.ResetToRefPose();
	if (sequence)
	{
		FAnimationPoseData data(output);
		sequence->GetAnimationPose(data, FAnimExtractContext(double(time), false));
		output.Pose[FCompactPoseBoneIndex(0)].AddToTranslation(origin);
		FCSPose<FCompactPose> pose;
		pose.InitPose(output.Pose);
		ApplyAim(pose);
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(pose, output.Pose);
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
