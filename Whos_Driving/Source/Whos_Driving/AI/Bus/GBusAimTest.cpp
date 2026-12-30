#include "AI/Bus/GBusAim.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGBusGunAimTest, "WhosDriving.AI.Bus.GunAim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGBusGunAimTest::RunTest(const FString& parameters)
{
	for (bool bLeft : { true, false })
	{
		const FString path = FString(TEXT("/Game/Assets/Vehicle/BUS1K/Animations/A_BUS1K_Turret_Deploy_")) + (bLeft ? TEXT("L") : TEXT("R"));
		const UAnimSequence* clip = LoadObject<UAnimSequence>(nullptr, *path);
		if (!TestNotNull(*path, clip) || !clip->GetSkeleton())
		{
			return false;
		}
		const FReferenceSkeleton& bones = clip->GetSkeleton()->GetReferenceSkeleton();
		const int32 yaw = bones.FindBoneIndex(TEXT("Gun_Yaw"));
		const int32 pitch = bones.FindBoneIndex(TEXT("Gun_Pitch"));
		const int32 muzzle = bones.FindBoneIndex(TEXT("Muzzle"));
		if (yaw == INDEX_NONE || pitch == INDEX_NONE || muzzle == INDEX_NONE || bones.GetParentIndex(pitch) != yaw)
		{
			AddError(TEXT("Missing BUS-1K gun chain"));
			return false;
		}

		TArray<FTransform> pose = bones.GetRefBonePose();
		const FAnimExtractContext end(double(clip->GetPlayLength()), false);
		for (int32 i = 0; i < pose.Num(); ++i)
		{
			clip->GetBoneTransform(pose[i], FSkeletonPoseBoneIndex(i), end, false);
		}
		auto component = [&](int32 index)
		{
			FTransform result = FTransform::Identity;
			for (; index != INDEX_NONE; index = bones.GetParentIndex(index))
			{
				result *= pose[index];
			}
			return result;
		};

		const FVector origin = component(pitch).GetLocation();
		AddInfo(path + TEXT(" pivot ") + origin.ToString() + TEXT(" muzzle ") + component(muzzle).GetLocation().ToString());
		TestTrue(TEXT("Deployed pivot matches server"), origin.Equals(GBusAim::Pivot(bLeft), 0.25));
		const FTransform neutralYaw = pose[yaw];
		const FTransform neutralPitch = pose[pitch];
		const FQuat fork = component(yaw).GetRotation();
		for (double forward : { -45.0, -25.0, -20.0, 0.0, 45.0, 70.0, 85.0 })
		{
			for (double elevation : { -30.0, -20.0, -12.0, 0.0, 18.0, 20.0, 35.0 })
			{
				const double side = bLeft ? -1.0 : 1.0;
				auto direction = [side](double angle, double height)
				{
					return FRotator(height, side * (90.0 - angle), 0.0).Vector();
				};
				FRotator aim;
				const bool allowed = GBusAim::Solve(GBusAim::Pivot(bLeft) + 400.0 * direction(forward, elevation), bLeft, aim);
				TestEqual(TEXT("Hold fire outside sector"), allowed, forward >= -25 && forward <= 70 && FMath::Abs(elevation) <= 20);
				pose[yaw] = neutralYaw;
				pose[pitch] = neutralPitch;
				GBusAim::Apply(aim, bLeft, fork, pose[yaw], pose[pitch]);
				const FVector barrel = (component(muzzle).GetLocation() - origin).GetSafeNormal();
				const FVector expected = direction(FMath::Clamp(forward, -25.0, 70.0), FMath::Clamp(elevation, -20.0, 20.0));
				TestTrue(TEXT("Muzzle follows target or mechanical stop"), barrel.Equals(expected, 0.002));
			}
		}
	}
	return true;
}

#endif
