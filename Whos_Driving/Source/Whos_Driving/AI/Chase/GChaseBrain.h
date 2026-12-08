#pragma once

#include "CoreMinimal.h"
#include "AI/Chase/GChaseTypes.h"

// Decides where a chasing car wants to be next to the player car and how fast it should go there.
// Works on road-space numbers only, so the same code runs in the game and in tests.
class WHOS_DRIVING_API FGChaseBrain
{
public:
	void Reset();

	FGChaseCommand Update(const FGChaseSituation& situation, const FGChaseProfile& profile, float deltaTime, FRandomStream& random);

	EGChaseState GetState() const
	{
		return state;
	}

	// True from the moment the car commits to a hit until it lets go of the player car.
	bool IsAttacking() const;

	// True from the moment the car leaves its column for the player car's side until it starts for the back.
	bool IsOnTurn() const
	{
		return bOnTurn;
	}

	bool IsFallingBack() const
	{
		return state == EGChaseState::FallBack;
	}

	// True while the car is ahead of the player car to be in its way, or on its way there.
	bool IsBlocking() const
	{
		return state == EGChaseState::Block || state == EGChaseState::BrakeCheck;
	}

	// True once the car has been beside the player car long enough to move ahead of it.
	bool WantsBlock(const FGChaseProfile& profile) const;

	// 1 when the car works on the right side of the player car, -1 on the left, 0 when it has no side.
	float GetAttackSide() const
	{
		return attackSide;
	}

private:
	void EnterState(EGChaseState newState, float duration);
	bool HasTimedOut() const;
	void UpdateContact(const FGChaseSituation& situation, const FGChaseProfile& profile, float deltaTime);
	void UpdateState(const FGChaseSituation& situation, const FGChaseProfile& profile, float slotLead, float deltaTime, FRandomStream& random);
	void EndTurn();
	void RestAfterAttack(const FGChaseSituation& situation, const FGChaseProfile& profile);
	bool CanSlam(const FGChaseSituation& situation, const FGChaseProfile& profile) const;
	float MatchSpeed(const FGChaseSituation& situation, const FGChaseProfile& profile, float wantedLead, bool bTight) const;
	float GetCooldown(const FGChaseProfile& profile) const;

	EGChaseState state = EGChaseState::Approach;

	// Seconds spent in the current state, and how long it may last; a negative limit never runs out.
	float stateTime = 0.0f;
	float stateDuration = -1.0f;

	float attackSide = 0.0f;

	// Seconds until the next decision to attack.
	float decisionTimer = 0.0f;

	// The car is out of its column for a turn beside the player car, and for how long.
	bool bOnTurn = false;
	float turnTime = 0.0f;

	// Seconds spent ahead of the player car during a turn in front of it.
	float aheadTime = 0.0f;

	// Contact flickers from frame to frame, so a touch is remembered for a moment.
	float recentContactTimer = 0.0f;

	// Seconds of unbroken contact with the player car.
	float contactTime = 0.0f;
};
