#pragma once

#include "CoreMinimal.h"

struct FGArcadeHandlingSettings;
struct FGArcadeDriftSettings;

// Ground-plane velocities are in chassis coordinates (forward, right), m/s. Positive yaw turns right.
struct FGArcadeHandlingInput
{
	FVector2D velocity = FVector2D::ZeroVector;
	float yawRate = 0.0f;
	float steering = 0.0f;
	float drive = 0.0f;
	float brake = 0.0f;
	bool bHandbrake = false;
	bool bReverse = false;
	float torqueScale = 1.0f;
	float speedScale = 1.0f;
	float damagedSpeedLimitKmh = MAX_flt;
	float grip = 1.0f;
	float driveShare = 1.0f;
	float brakeShare = 1.0f;
	float impactGrip = 1.0f;
};

struct FGArcadeHandlingOutput
{
	FVector2D acceleration = FVector2D::ZeroVector;
	float yawAcceleration = 0.0f;
};

struct FGArcadeHandling
{
	FGArcadeHandlingOutput Update(const FGArcadeHandlingInput& input, const FGArcadeHandlingSettings& settings,
		const FGArcadeDriftSettings& drift, float deltaTime);

	bool IsDrifting() const { return bDrifting; }

private:
	bool bDrifting = false;
	bool bRecovering = false;
	float driftBlend = 0.0f;
};
