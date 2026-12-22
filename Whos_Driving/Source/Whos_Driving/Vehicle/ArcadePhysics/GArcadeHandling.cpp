#include "GArcadeHandling.h"
#include "GArcadeVehicleSettings.h"
#include "GArcadeVehicleTypes.h"

FGArcadeHandlingOutput FGArcadeHandling::Update(const FGArcadeHandlingInput& input, const FGArcadeHandlingSettings& settings,
	const FGArcadeDriftSettings& drift, float deltaTime)
{
	FGArcadeHandlingOutput result;
	if (input.grip <= 0.0f || deltaTime <= UE_SMALL_NUMBER)
	{
		*this = {};
		return result;
	}

	constexpr float kmh = GArcadeVehicleUnits::kilometersPerHourPerMeterPerSecond;
	const float speed = input.velocity.Size();
	const float forward = input.velocity.X;
	const float steer = input.steering;
	const float entrySpeed = drift.HandbrakeDriftMinimumSpeed / kmh;
	const float threshold = bDrifting ? entrySpeed * drift.ExitSpeedRatio : entrySpeed;
	bDrifting = drift.bEnableHandbrakeDrift && input.bHandbrake && !input.bReverse && forward > threshold
		&& FMath::Abs(steer) >= (bDrifting ? 0.1f : drift.EntrySteering);
	driftBlend = FMath::FInterpConstantTo(driftBlend, bDrifting ? 1.0f : 0.0f, deltaTime, 1.0f / FMath::Max(0.05f, drift.BlendTime));

	// A tight turning circle at parking speeds, then a lateral acceleration budget at road speeds.
	const float fullRate = FMath::DegreesToRadians(settings.TurnRateDegreesPerSecond);
	const float turnLimit = FMath::Min(fullRate, settings.CornerAcceleration / FMath::Max(speed, 1.0f));
	const float pathRate = steer * turnLimit * FMath::Clamp(forward / 7.0f, -1.0f, 1.0f)
		* FMath::Lerp(1.0f, settings.DriftTurnMultiplier, driftBlend) * input.grip;
	const float slip = FMath::Atan2(static_cast<float>(input.velocity.Y), FMath::Max(0.1f, FMath::Abs(forward)));

	// During a drift the player steers the trajectory. Turn the nose into the bend independently,
	// then bring it back to the trajectory on release, without a sudden change of travel direction.
	const float angle = FMath::DegreesToRadians(settings.DriftAngle) * steer * driftBlend;
	const float correction = FMath::Clamp((angle + slip) * 5.5f, -2.2f, 2.2f);
	const float driftWeight = FMath::Max(driftBlend, FMath::SmoothStep(0.02f, 0.18f, FMath::Abs(slip)) * (bRecovering ? 1.0f : 0.0f));
	bRecovering = bDrifting || (driftWeight > 0.0f && forward > 1.0f);
	const float targetYaw = pathRate + correction * driftWeight;
	const float response = (1.0f - FMath::Exp(-16.0f * deltaTime)) / deltaTime;
	result.yawAcceleration = (targetYaw - input.yawRate) * response * FMath::Min(input.grip, 1.0f)
		* FMath::Lerp(0.6f, 1.0f, input.impactGrip);

	// Rotate the velocity vector without adding speed in a turn. Corrections for external shoves
	// are bounded and fade out after a hit. Never write directly to the rigid body's velocity.
	const float yawStep = input.yawRate + result.yawAcceleration * deltaTime;
	const float travelRate = FMath::Lerp(FMath::Clamp(yawStep, -fullRate, fullRate), pathRate, driftWeight);
	const float step = travelRate * deltaTime * input.impactGrip;
	const FVector2D rotated = input.velocity.GetRotated(FMath::RadiansToDegrees(step));
	result.acceleration = (rotated - input.velocity) / deltaTime;
	const float catchRate = (1.0f - FMath::Exp(-12.0f * deltaTime)) / deltaTime;
	const float lateral = FMath::Clamp(-static_cast<float>(input.velocity.Y) * catchRate, -30.0f, 30.0f);
	result.acceleration.Y += lateral * (1.0f - driftWeight) * input.impactGrip * input.grip;

	// The brake pedal retains priority. A straight handbrake press stops the car; in a drift
	// the same button controls the slide and the driver can still modulate the throttle.
	const float handbrake = input.bHandbrake && !bDrifting ? 1.0f : 0.0f;
	const float brake = FMath::Max(handbrake, input.brake);
	const float drive = input.drive * (1.0f - brake);
	const float gearLimit = input.bReverse ? settings.ReverseSpeedKmh : settings.TopSpeedKmh * input.speedScale;
	const float limit = FMath::Min(gearLimit, input.damagedSpeedLimitKmh) / kmh;
	const float speedFraction = FMath::Clamp(speed / FMath::Max(limit, 0.1f), 0.0f, 1.0f);
	const float power = settings.Acceleration * input.torqueScale * input.driveShare * (input.bReverse ? 0.65f : 1.0f);
	const float thrust = FMath::Min(power * (1.0f - 0.45f * speedFraction), FMath::Max(0.0f, limit - speed) * 3.0f);
	float resistance = settings.Braking * brake * input.brakeShare + settings.Coasting * (1.0f - drive) * (1.0f - brake);
	// A held throttle suppresses coasting even when the broken engine produces no thrust.
	// Bleed off excess road speed without snapping the body or weakening manual braking.
	if (speed * kmh > input.damagedSpeedLimitKmh)
	{
		const float drag = FMath::Max(settings.Coasting, 0.35f * settings.Braking);
		resistance = FMath::Max(resistance, FMath::Min(drag, (speed - input.damagedSpeedLimitKmh / kmh) / deltaTime));
	}
	const FVector2D travel = input.velocity.GetSafeNormal();
	const FVector2D engineDirection = FMath::Lerp(FVector2D(input.bReverse ? -1.0 : 1.0, 0.0), travel, driftWeight);
	result.acceleration += engineDirection * (drive * thrust) - travel * FMath::Min(resistance, speed / deltaTime);
	return result;
}
