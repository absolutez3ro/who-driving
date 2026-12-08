#include "AI/Chase/GChaseCoordinator.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<int32> maxAttackersVariable(
		TEXT("wd.AI.MaxAttackers"), 3,
		TEXT("How many chasing cars may ram the player car at the same time."));

	TAutoConsoleVariable<int32> maxFlankersVariable(
		TEXT("wd.AI.MaxFlankers"), 2,
		TEXT("How many chasing cars may run beside the player car at the same time: 0, 1 or 2 (one on each side)."));

	TAutoConsoleVariable<int32> maxBlockersVariable(
		TEXT("wd.AI.MaxBlockers"), 1,
		TEXT("How many chasing cars may run right ahead of the player car, in its way, at the same time. 0: they stay behind and beside it."));

	TAutoConsoleVariable<int32> maxChasersVariable(
		TEXT("wd.AI.MaxChasers"), 6,
		TEXT("Cars placed on the map stay parked while this many cars are chasing already. 0: no limit. Spawned cars always join."));
}

bool UGChaseCoordinator::DoesSupportWorldType(const EWorldType::Type worldType) const
{
	return worldType == EWorldType::Game || worldType == EWorldType::PIE;
}

FGChasePackSlot UGChaseCoordinator::Report(const AActor& car, const FGChasePackReport& report, const FGChaseProfile& profile)
{
	return pack.Report(car.GetUniqueID(), report, profile, GetWorld()->GetTimeSeconds(),
		maxAttackersVariable.GetValueOnGameThread(), maxFlankersVariable.GetValueOnGameThread(), maxBlockersVariable.GetValueOnGameThread());
}

FGChaseDodge UGChaseCoordinator::SteerAround(const AActor& car, float wantedAcross, float playerSpeed, float leftEdge, float rightEdge,
	const FGChaseProfile& profile, bool bObstaclesOnly) const
{
	return pack.SteerAround(car.GetUniqueID(), wantedAcross, playerSpeed, leftEdge, rightEdge, profile, bObstaclesOnly);
}

bool UGChaseCoordinator::HasRoom(const AActor& car) const
{
	return pack.HasRoom(car.GetUniqueID(), maxChasersVariable.GetValueOnGameThread(), GetWorld()->GetTimeSeconds());
}

float UGChaseCoordinator::LimitSideways(const AActor& car, float wantedAcross, const FGChaseProfile& profile) const
{
	return pack.LimitSideways(car.GetUniqueID(), wantedAcross, profile);
}

float UGChaseCoordinator::GetFollowingSpeedLimit(const AActor& car) const
{
	return pack.GetFollowingSpeedLimit(car.GetUniqueID());
}

bool UGChaseCoordinator::IsSpotFree(const AActor& car, float lead, float across, float clearance) const
{
	return pack.IsSpotFree(car.GetUniqueID(), lead, across, clearance);
}
