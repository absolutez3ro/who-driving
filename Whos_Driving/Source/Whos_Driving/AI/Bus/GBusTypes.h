#pragma once

#include "CoreMinimal.h"
#include "GBusTypes.generated.h"

// What BUS-IK is doing in its cycle.
UENUM(BlueprintType)
enum class EGBusState : uint8
{
	// Catches up with the player car, waits for a free side and pulls up level with it.
	Approach,

	// Runs beside the player car with its side door open and shoots.
	Attack,

	// Door shut: pulls away to the side, drops behind the player car and stays there.
	Retreat
};

// What the turret behind the side door is doing.
UENUM(BlueprintType)
enum class EGBusGunState : uint8
{
	// Inside, door shut.
	Stowed,

	// Door open, turret out, not shooting.
	Deployed,

	// Out and shooting.
	Firing
};

// Timing of one BUS-IK cycle, seconds.
struct FGBusCycle
{
	// How long the bus shoots once its gun is out.
	float attackDuration = 6.0f;

	// How long it stays away from the player car after an attack.
	float cooldownDuration = 5.0f;

	// How long the door and the turret take to come out. No shot is fired before that.
	float deployTime = 1.85f;
};
