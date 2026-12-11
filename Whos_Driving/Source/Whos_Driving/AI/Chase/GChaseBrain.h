#pragma once

#include "CoreMinimal.h"
#include "AI/Chase/GChaseBrainInterface.h"
#include "AI/Chase/GChaseTypes.h"

// Decides where a chasing car that rams wants to be next to the player car and how fast it should go there.
// Works on road-space numbers only, so the same code runs in the game and in tests.
class WHOS_DRIVING_API FGChaseBrain final : public IGChaseBrain
{
public:
	void Reset() override;

	FGChaseCommand Update(const FGChaseSituation& situation, const FGChaseProfile& profile, float deltaTime, FRandomStream& random) override;

	EGChaseState GetState() const
	{
		return state;
	}

	bool IsAttacking() const override;

	bool IsCommitted() const override
	{
		return state == EGChaseState::AttackSlam || state == EGChaseState::AttackShunt
			|| state == EGChaseState::Veer || state == EGChaseState::VeerExtreme;
	}

	bool IsOnTurn() const override
	{
		return bOnTurn;
	}

	bool IsFallingBack() const override
	{
		return state == EGChaseState::FallBack;
	}

	bool IsBlocking() const override
	{
		return state == EGChaseState::Block || state == EGChaseState::BrakeCheck;
	}

	// A car that only hits from behind stays in its column.
	bool TakesTurns(const FGChaseProfile& profile) const override
	{
		return profile.AttackStyle != EGChaseAttackStyle::RearShunt;
	}

	bool WantsBlock(const FGChaseProfile& profile) const override;

	// A car leaning back on the player car has braced for the touch.
	float GetBraceSpeed(const FGChaseProfile& profile) const override
	{
		return state == EGChaseState::BrakeCheck ? profile.BrakeCheckSpeed : 0.0f;
	}

	FString GetStateName() const override;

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
