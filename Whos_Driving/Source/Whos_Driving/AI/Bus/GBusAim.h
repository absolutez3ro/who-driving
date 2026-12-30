#pragma once

#include "CoreMinimal.h"

namespace GBusAim
{
	// BUS-1K Gun_Pitch in chassis space once the carriage reaches its stop (cm).
	inline FVector Pivot(bool bLeft)
	{
		return FVector(-25.0, bLeft ? -50.0 : 50.0, 131.55);
	}

	// Angles relative to the open door. The rear pillar limits travel towards the back.
	inline bool Solve(const FVector& target, bool bLeft, FRotator& aim)
	{
		const FVector offset = target - Pivot(bLeft);
		const double outward = bLeft ? -offset.Y : offset.Y;
		const double forwardAngle = FMath::RadiansToDegrees(FMath::Atan2(offset.X, outward));
		const double elevation = FMath::RadiansToDegrees(FMath::Atan2(offset.Z, offset.Size2D()));
		const double traverse = FMath::Clamp(forwardAngle, -25.0, 70.0);
		aim = FRotator(FMath::Clamp(elevation, -20.0, 20.0), bLeft ? traverse : -traverse, 0.0);
		// Allow round-off when a target lies exactly on a stop.
		return outward > 0.0 && FMath::IsNearlyEqual(forwardAngle, traverse, 0.001)
			&& FMath::IsNearlyEqual(elevation, aim.Pitch, 0.001);
	}

	// Rotate in chassis space using the two original bone frames. The fork carries the pitch axis with it.
	inline void Apply(const FRotator& aim, bool bLeft, const FQuat& fork, FTransform& yaw, FTransform& pitch)
	{
		const FQuat turn(FVector::UpVector, FMath::DegreesToRadians(aim.Yaw));
		const FQuat tilt(FVector::ForwardVector, FMath::DegreesToRadians(bLeft ? -aim.Pitch : aim.Pitch));
		const FQuat localTurn = fork.Inverse() * turn * fork;
		const FQuat localTilt = fork.Inverse() * tilt * fork;
		yaw.SetRotation((yaw.GetRotation() * localTurn).GetNormalized());
		pitch.SetRotation((localTilt * pitch.GetRotation()).GetNormalized());
	}
}
