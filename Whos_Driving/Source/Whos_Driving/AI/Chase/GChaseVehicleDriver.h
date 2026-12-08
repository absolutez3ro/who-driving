#pragma once

#include "CoreMinimal.h"
#include "AI/Chase/GChaseBrain.h"
#include "Vehicle/Collision/GCarImpactSlip.h"

class AWheeledVehiclePawn;
class FGChaseTrail;
class UChaosVehicleMovementComponent;
class UGChaseCoordinator;
class USplineComponent;

// What holds a chasing car below the speed its brain asked for.
enum class EGChaseSpeedLimit : uint8
{
	None,
	Traffic,
	Corner,
	RoadEnd,
	Turning
};

WHOS_DRIVING_API const TCHAR* LexToString(EGChaseSpeedLimit speedLimit);

// Drives one enemy Chaos vehicle along the road spline: measures the chase, lets the brain decide
// and turns the answer into steering, pedals and a push when the engine alone is not enough.
class WHOS_DRIVING_API FGChaseVehicleDriver
{
public:
	// Runs one frame. Server only. healthShare is the car's health, 0..1 of its full health.
	void Drive(AWheeledVehiclePawn& car, const AActor& player, const USplineComponent& road, const FGChaseProfile& profile,
		float healthShare, float deltaTime);

	void Reset();

	// Hands the decisions to another brain, for an enemy that does not ram. The driver does not own it:
	// it has to outlive the driver or be taken back with SetBrain(nullptr). Without one the car rams.
	void SetBrain(IGChaseBrain* newBrain);

	// The brain that decides for this car.
	const IGChaseBrain& GetBrain() const
	{
		if (customBrain)
		{
			return *customBrain;
		}

		return brain;
	}

	bool HasCustomBrain() const
	{
		return customBrain != nullptr;
	}

	// What the ramming brain is doing; Approach for a car that another brain decides for.
	EGChaseState GetState() const
	{
		return brain.GetState();
	}

	// Last frame's numbers, for the debug overlay.
	const FGChaseSituation& GetSituation() const
	{
		return lastSituation;
	}

	const FGChaseCommand& GetCommand() const
	{
		return lastCommand;
	}

	const FVector& GetAimPoint() const
	{
		return aimPoint;
	}

	// Speed the car is actually driven at, cm/s, and what keeps it below the brain's command.
	float GetTargetSpeed() const
	{
		return targetSpeed;
	}

	EGChaseSpeedLimit GetSpeedLimit() const
	{
		return speedLimit;
	}

	// False while a car placed on the map is still parked, waiting for the player car to come near.
	bool IsAwake() const
	{
		return bAwake;
	}

	// True once the car has crashed; nobody drives it any more. GetWreckTime is how long ago that was, seconds.
	bool IsWrecked() const
	{
		return bWrecked;
	}

	float GetWreckTime() const
	{
		return wreckTime;
	}

	// Share of their grip the tyres have right now: 1, or less for a moment after a knock.
	float GetGripShare() const
	{
		return slip.GetGripShare();
	}

	// Centimetres along a road from one distance to another; the short way round on a closed loop.
	static float GetRoadGap(float fromDistance, float toDistance, float roadLength, bool bClosedLoop);

private:
	bool Rejoin(AWheeledVehiclePawn& car, const AActor& player, const USplineComponent& road, const FGChaseProfile& profile,
		const UGChaseCoordinator* coordinator, const FGChaseSituation& situation, float carDistance, float playerDistance);
	void MeasureRideHeight(const AWheeledVehiclePawn& car);
	void MeasureSteering(const AWheeledVehiclePawn& car);
	static void ApplyTyreGrip(const AWheeledVehiclePawn& car, const FGChaseProfile& profile, float gripShare);

	// Highest speed, cm/s, from which the car can still slow down for every bend it will reach soon. grip is in cm/s².
	// A bend the player car has just driven is taken at the speed the player car had there, when that is the higher one.
	static float GetCornerSpeedLimit(const USplineComponent& road, float carDistance, float speed, float grip, const FGChaseTrail* playerTrail);

	// Largest angle, in radians, the front wheels turn to at this speed.
	float GetSteerAngle(const UChaosVehicleMovementComponent& movement, float speed) const;

	// Steering input, -1..1, that turns the wheels to lockShare of that angle.
	static float GetSteeringInput(const UChaosVehicleMovementComponent& movement, float lockShare);

	FGChaseBrain brain;
	IGChaseBrain* customBrain = nullptr;
	FRandomStream random;
	FGChaseSituation lastSituation;
	FGChaseCommand lastCommand;
	FVector aimPoint = FVector::ZeroVector;

	float targetSpeed = 0.0f;
	EGChaseSpeedLimit speedLimit = EGChaseSpeedLimit::None;

	// Smoothed steering input, -1 (left) .. 1 (right).
	float steering = 0.0f;

	// Seconds the car has been left behind, unable to move, off its wheels, or with no wheel on the ground.
	float leftBehindTime = 0.0f;
	float stuckTime = 0.0f;
	float flippedTime = 0.0f;
	float airborneTime = 0.0f;

	// Velocity one frame ago; a crash shows as a jump in it.
	FVector lastVelocity = FVector::ZeroVector;
	bool bHasLastVelocity = false;

	// Crashed, and for how long.
	bool bWrecked = false;
	float wreckTime = 0.0f;

	// Seconds the car stays out of control after the player car drove into it.
	float staggerLeft = 0.0f;

	// What a knock has done to the tyres, and the share of their grip the wheels were last set to.
	FGCarImpactSlip slip;
	float appliedGripShare = 1.0f;

	// Health at the moment the car left its column for a turn beside the player car.
	float turnStartHealth = 1.0f;
	bool bWasOnTurn = false;

	// Height of the car origin over the ground while it stands on its wheels; negative until measured.
	float rideHeight = -1.0f;

	// Distance between the axles, cm, and the largest steering angle of the front wheels, radians.
	float wheelbase = 290.0f;
	float maxSteerAngle = 0.7f;

	bool bStarted = false;
	bool bAwake = false;
};
