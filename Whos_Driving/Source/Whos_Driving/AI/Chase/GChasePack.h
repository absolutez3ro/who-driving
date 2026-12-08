#pragma once

#include "CoreMinimal.h"
#include "AI/Chase/GChaseTypes.h"

// What one chasing car tells the pack every frame. Road space, cm, relative to the player car.
struct FGChasePackReport
{
	// Along the road, positive ahead of the player car, and across it, positive to the right.
	float lead = 0.0f;
	float across = 0.0f;

	// Along the road, cm/s.
	float speed = 0.0f;

	// Room the car takes up across the road, cm; more than a car's width when it stands at an angle. 0: a car's width.
	float width = 0.0f;

	// Lining up or delivering a hit.
	bool bAttacking = false;

	// On its way to the back of the pack after a turn beside the player car.
	bool bFallingBack = false;

	// Not chasing: still parked, or crashed and out of control. Something to drive around, not a member of the pack.
	bool bObstacle = false;

	// This kind of car takes turns beside the player car.
	bool bTakesTurns = true;

	// Has been beside the player car long enough to move ahead of it.
	bool bWantsBlock = false;
};

// What the pack hands back to that car.
struct FGChasePackSlot
{
	// Place in the pack: column 1 runs behind the player car's right side and -1 behind its left, row 0 is the front of a column.
	int32 lane = 1;
	int32 row = 0;

	// 1 or -1 while this car has the turn beside the player car on its right or left side, 0 otherwise.
	float flankSide = 0.0f;

	// This car has the turn ahead of the player car, in its way. row is then its place in the queue there, 0 nearest to the player car.
	bool bBlocks = false;

	// Another car is waiting in the columns to take a turn.
	bool bReliefWaiting = false;

	// The car may start a ram.
	bool bHasAttackSlot = false;

	// Other pack cars are in the way of a hit from that direction.
	bool bLeftBlocked = false;
	bool bRightBlocked = false;
	bool bRearBlocked = false;
};

// What a car does about the parked cars, wrecks and slow cars on the road ahead of it.
struct FGChaseDodge
{
	// Place across the road to steer for, relative to the player car.
	float across = 0.0f;

	// Centimetres the car still has to move sideways to get clear of the nearest of them it would run into; 0 when it is clear.
	float sideways = 0.0f;

	// How far ahead that one is, cm, and how fast it moves along the road, cm/s.
	float ahead = 0.0f;
	float speed = 0.0f;
};

// Keeps the chasing cars from acting as one and from driving into each other. The pack runs in two columns behind the player car.
// The front car of a column takes a turn beside the player car, then drops to the back along the outside and the next one moves up.
// A car that has been beside the player car for a while, or is ahead of it already, may take a turn right in front of it instead.
// Only a few cars ram at a time. Knows nothing about the world, only the numbers the cars report.
class WHOS_DRIVING_API FGChasePack
{
public:
	// Records where car is and returns its place. time is in seconds and only has to keep increasing.
	// maxBlockers is how many cars may be ahead of the player car, in its way, at the same time.
	FGChasePackSlot Report(uint32 car, const FGChasePackReport& report, const FGChaseProfile& profile, double time, int32 maxAttackers, int32 maxFlankers,
		int32 maxBlockers = 0);

	// True when car is chasing already or fewer than maxChasers cars are. maxChasers <= 0: no limit.
	bool HasRoom(uint32 car, int32 maxChasers, double time) const;

	// The place across the road, relative to the player car, that car may steer for without driving into a pack car beside it.
	float LimitSideways(uint32 car, float wantedAcross, const FGChaseProfile& profile) const;

	// Moves the wanted place aside when parked cars, wrecks or cars much slower than the chase (playerSpeed, cm/s) are in the way
	// ahead: to the nearest stretch of road between them that is wide enough. leftEdge and rightEdge are the road edges,
	// relative to the player car. bObstaclesOnly leaves the slow cars out, for a car that is busy hitting the player car.
	FGChaseDodge SteerAround(uint32 car, float wantedAcross, float playerSpeed, float leftEdge, float rightEdge,
		const FGChaseProfile& profile, bool bObstaclesOnly = false) const;

	// Highest speed, cm/s, that keeps car from running into a pack car ahead of it in its lane.
	float GetFollowingSpeedLimit(uint32 car) const;

	// True when no pack car other than car is within clearance cm of that place.
	bool IsSpotFree(uint32 car, float lead, float across, float clearance) const;

	int32 Num() const
	{
		return members.Num();
	}

private:
	struct FGChasePackMember
	{
		uint32 car = 0;
		int32 lane = 1;
		int32 row = 0;
		float lead = 0.0f;
		float across = 0.0f;
		float speed = 0.0f;
		float width = 0.0f;
		float flankSide = 0.0f;
		double lastReportTime = 0.0;

		// When the car last finished a turn beside the player car.
		double restStartTime = -1.0e9;

		bool bAttacking = false;
		bool bFallingBack = false;
		bool bObstacle = false;
		bool bTakesTurns = true;
		bool bWantsBlock = false;

		// Has the turn ahead of the player car, and since when.
		bool bBlocks = false;
		double blockStartTime = 0.0;

		// Holds a place ahead of the player car rather than behind it; the two groups queue separately.
		bool bHoldsAhead = false;
	};

	// True for a car that has a row in a column: not on a turn, not on its way back, not an obstacle, and on its own side of the player car.
	static bool HoldsRow(const FGChasePackMember& member);

	const FGChasePackMember* Find(uint32 car) const;
	int32 CountLane(const FGChasePackMember& self, int32 lane) const;
	int32 PickLane(const FGChasePackMember& self) const;
	int32 RankInLane(const FGChasePackMember& self) const;
	void UpdateTurns(double time, int32 maxFlankers, int32 maxBlockers, const FGChaseProfile& profile);

	TArray<FGChasePackMember> members;

	// Side the next free turn goes to first, so that a single turn alternates between the sides.
	float nextTurnSide = 1.0f;
};
