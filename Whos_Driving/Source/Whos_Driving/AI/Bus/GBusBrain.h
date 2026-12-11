#pragma once

#include "CoreMinimal.h"
#include "AI/Bus/GBusTypes.h"
#include "AI/Chase/GChaseBrainInterface.h"

// Decides where BUS-IK wants to be next to the player car. It never rams: it takes a turn beside the player car like the
// ramming cars do, opens its side door there, shoots for a while, pulls away and comes back for the next turn.
// Works on road-space numbers only, so the same code runs in the game and in tests.
//
// The gap it keeps beside the player car is the profile's SideClearance and the speed it closes in with is its CatchUpSpeed.
class WHOS_DRIVING_API FGBusBrain final : public IGChaseBrain
{
public:
	// Kept through Reset.
	void SetCycle(const FGBusCycle& newCycle)
	{
		cycle = newCycle;
	}

	const FGBusCycle& GetCycle() const
	{
		return cycle;
	}

	void Reset() override;

	FGChaseCommand Update(const FGChaseSituation& situation, const FGChaseProfile& profile, float deltaTime, FRandomStream& random) override;

	// BUS-IK never means to touch the player car.
	bool IsAttacking() const override
	{
		return false;
	}

	bool IsCommitted() const override
	{
		return false;
	}

	bool IsOnTurn() const override
	{
		return bOnTurn;
	}

	// The whole retreat counts: the pack keeps the bus out of the queue for a side and lets the cars behind it go first.
	bool IsFallingBack() const override
	{
		return state == EGBusState::Retreat || bGivesPlaceUp;
	}

	bool IsBlocking() const override
	{
		return false;
	}

	bool TakesTurns(const FGChaseProfile& profile) const override
	{
		return bTakesTurns;
	}

	bool WantsBlock(const FGChaseProfile& profile) const override
	{
		return false;
	}

	float GetBraceSpeed(const FGChaseProfile& profile) const override
	{
		return 0.0f;
	}

	FString GetStateName() const override;

	EGBusState GetState() const
	{
		return state;
	}

	// 1 while the bus works on the right side of the player car, -1 on the left, 0 when it has no side.
	float GetAttackSide() const
	{
		return attackSide;
	}

	// True while the side door is to be open.
	bool IsGunOut() const
	{
		return state == EGBusState::Attack;
	}

	// True while the bus is to shoot: the gun is out and the bus is level with the player car.
	bool IsFiring() const
	{
		return bFiring;
	}

private:
	void EnterState(EGBusState newState);
	void StartRetreat(float duration);
	void UpdateState(const FGChaseSituation& situation, const FGChaseProfile& profile, float deltaTime);

	FGBusCycle cycle;

	EGBusState state = EGBusState::Approach;

	// Seconds spent in the current state; for a car that is pulling alongside, since it got its turn.
	float stateTime = 0.0f;

	// How long the current retreat lasts.
	float retreatDuration = 0.0f;

	float attackSide = 0.0f;

	// Out of its column for a turn beside the player car.
	bool bOnTurn = false;

	// Seconds the bus has been in its place beside the player car, matching its speed.
	float settledTime = 0.0f;

	// Seconds the bus has been out of that place during an attack.
	float lostTime = 0.0f;

	// The pack has put the bus ahead of the player car, in its way; the bus does not do that.
	bool bGivesPlaceUp = false;

	// Ready for a turn beside the player car. Not before the first update: the bus has to know where it is first.
	bool bTakesTurns = false;
	bool bFiring = false;
};
