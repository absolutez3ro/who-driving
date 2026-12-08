#pragma once

#include "CoreMinimal.h"
#include "AI/Chase/GChaseTypes.h"

// What the driver of a chasing car needs from the logic that decides where the car wants to be.
// One brain per kind of enemy. A brain works on road-space numbers only, so it runs the same in the game and in tests.
class WHOS_DRIVING_API IGChaseBrain
{
public:
	virtual ~IGChaseBrain() = default;

	virtual void Reset() = 0;

	virtual FGChaseCommand Update(const FGChaseSituation& situation, const FGChaseProfile& profile, float deltaTime, FRandomStream& random) = 0;

	// True from the moment the car commits to a hit on the player car until it lets go of it.
	virtual bool IsAttacking() const = 0;

	// True while a hit is under way: the car goes through with it even with a pack car beside it.
	virtual bool IsCommitted() const = 0;

	// True from the moment the car leaves its column for the player car's side until it starts for the back.
	virtual bool IsOnTurn() const = 0;

	virtual bool IsFallingBack() const = 0;

	// True while the car is ahead of the player car to be in its way, or on its way there.
	virtual bool IsBlocking() const = 0;

	// True while the pack may give this car a turn beside the player car.
	virtual bool TakesTurns(const FGChaseProfile& profile) const = 0;

	// True once the car has been beside the player car long enough to move ahead of it.
	virtual bool WantsBlock(const FGChaseProfile& profile) const = 0;

	// Extra speed, cm/s, of a ram by the player car that the car takes right now without losing control.
	virtual float GetBraceSpeed(const FGChaseProfile& profile) const = 0;

	// What the car is doing, for the debug overlay.
	virtual FString GetStateName() const = 0;
};
