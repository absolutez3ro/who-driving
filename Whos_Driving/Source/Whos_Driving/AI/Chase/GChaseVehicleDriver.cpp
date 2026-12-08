#include "AI/Chase/GChaseVehicleDriver.h"

#include "AI/Chase/GChaseCoordinator.h"
#include "Vehicle/Collision/GCarContactSubsystem.h"
#include "AI/GNewCommoncar.h"
#include "ChaosVehicleMovementComponent.h"
#include "ChaosVehicleWheel.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "CollisionQueryParams.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"
#include "WheeledVehiclePawn.h"

DEFINE_LOG_CATEGORY_STATIC(LogChase, Log, All);

namespace
{
	constexpr ESplineCoordinateSpace::Type worldSpace = ESplineCoordinateSpace::World;

	// How far ahead the road is read, in seconds of travel and clamped in centimetres.
	constexpr float previewTime = 0.9f;
	constexpr float previewMinimum = 1000.0f;
	constexpr float previewMaximum = 5500.0f;

	// A hit is only started on a road this straight (radians of turn over the preview) with both cars pointing along it.
	constexpr float attackMaximumBend = 0.38f;
	constexpr float attackOwnAlignment = 0.88f;
	constexpr float attackPlayerAlignment = 0.75f;

	// The speed for the bends ahead is planned over this many seconds of travel, clamped in centimetres, in this many pieces.
	// Each bend is taken with a share of the grip, the rest is kept for steering, and braked for at cornerBraking cm/s².
	constexpr float cornerPlanTime = 3.0f;
	constexpr float cornerPlanMinimum = 3000.0f;
	constexpr float cornerPlanMaximum = 24000.0f;
	constexpr int32 cornerPlanSteps = 10;
	constexpr float cornerGripShare = 0.65f;

	// A bend the player car has driven may be taken this much faster than it did, to make up ground. The tyres have to allow it.
	constexpr float trailSpeedGain = 1.04f;
	constexpr float cornerBraking = 1400.0f;
	constexpr float cornerMinimumTurn = 0.002f;

	// Steering aims at a point this far ahead; a swerve looks closer and may cross more road per metre travelled.
	constexpr float lookAheadBase = 550.0f;
	constexpr float lookAheadMaximum = 6000.0f;
	constexpr float lookAheadTimeCalm = 0.7f;
	constexpr float lookAheadTimeSwerve = 0.45f;
	constexpr float lateralShiftCalm = 0.24f;
	constexpr float lateralShiftSwerve = 0.45f;

	// However fast the car goes, it crosses the road no faster than this, cm/s: a lane change at speed must not become a dive for the wall.
	constexpr float lateralSpeedCalm = 450.0f;
	constexpr float lateralSpeedSwerve = 900.0f;

	// Seconds a car wants in hand, on top of what the swerve takes, when it has to get clear of something standing in its way.
	constexpr float dodgeSpareTime = 0.3f;

	// A car that cannot swerve because a pack car is beside it slows down as if to stop this far short of what is in its way,
	// braking this hard, which drops it behind that car. It counts as hemmed in when the room it has is this much short.
	constexpr float hemmedInGap = 300.0f;
	constexpr float hemmedInBraking = 1000.0f;
	constexpr float hemmedInSlack = 30.0f;

	// The car follows the arc through the aim point, turning no harder than the tyres hold at its speed.
	constexpr float steeringMinimumSpeed = 300.0f;

	// How strongly a yaw rate that differs from the one the arc needs is steered against: catches slides and late turns.
	constexpr float yawFeedback = 0.8f;
	constexpr float steeringResponse = 10.0f;

	// The vehicle's steering curve is keyed by miles per hour.
	constexpr float centimetersPerSecondToMph = 0.0223694f;
	constexpr int32 steeringCurveSearchSteps = 10;

	// A car pointing this far off its line (radians) slows down to turn; one standing across the road turns at walking pace
	// so that the turn fits between the road edges.
	constexpr float largeHeadingError = 0.7f;
	constexpr float largeHeadingErrorSpeed = 1850.0f;
	constexpr float acrossRoadHeadingError = 1.2f;
	constexpr float acrossRoadSpeed = 900.0f;

	// A car this close to level with the player car, cm beyond the contact length, goes into a bend as fast as the player car does.
	constexpr float levelMargin = 300.0f;

	// So does a car in front of the player car while it is no further from its place there than this many rows.
	constexpr float blockTrustRows = 2.0f;

	// The wheels are given a new grip once it has changed by this share.
	constexpr float gripShareStep = 0.02f;

	// A car pointing off the road has to be able to straighten up in the room left before the road edge, which lies edgeMargin
	// outside the widest lane. It gets a share of the grip for that. Below edgeMinimumAngle (a sine) the car is just driving along.
	constexpr float edgeMargin = 300.0f;
	constexpr float edgeMinimumRoom = 100.0f;
	constexpr float edgeGripShare = 0.35f;
	constexpr float edgeMinimumAngle = 0.1f;

	// Deceleration, cm/s², assumed when stopping before the end of an open road, and the room left there.
	constexpr float roadEndBraking = 850.0f;
	constexpr float roadEndMargin = 400.0f;

	// Pedal response to a speed error, cm/s.
	constexpr float throttleFullError = 350.0f;
	constexpr float brakeDeadZone = 25.0f;
	constexpr float brakeFullError = 450.0f;

	// Chaos reads the brake as reverse near rest, so the car coasts to a stop and then holds the handbrake.
	constexpr float brakeMinimumSpeed = 110.0f;
	constexpr float holdTargetSpeed = 30.0f;
	constexpr float holdOwnSpeed = 120.0f;

	// The push starts once the pedals are this far from the wanted speed and grows with the error.
	constexpr float assistDeadZone = 100.0f;
	constexpr float assistGain = 2.0f;
	constexpr float assistAlignment = 0.9f;

	// A car that is turning onto its line gets less of a push forward, none past the second angle (radians).
	constexpr float assistFullHeadingError = 0.15f;
	constexpr float assistNoHeadingError = 0.35f;
	constexpr float assistUprightness = 0.85f;
	constexpr int32 assistMinimumWheels = 2;

	// Keeps a fast lane change from tipping the car over. Angular acceleration about the roll axis, rad/s².
	constexpr float rollGuardMinimumSpeed = 1500.0f;
	constexpr float rollGuardStiffness = 95.0f;
	constexpr float rollGuardDamping = 14.0f;
	constexpr float rollGuardLimit = 40.0f;

	// A new car joins a chase that is already at speed instead of starting from rest.
	constexpr float rollingStartMaximumAge = 0.5f;
	constexpr float rollingStartMinimumPlayerSpeed = 1500.0f;
	constexpr float rollingStartSpeedShare = 0.9f;

	// A crash shows as a jump in speed from one frame to the next; this much acceleration, cm/s², is ordinary driving.
	// A car on its roof or in the air for this long has crashed as well.
	constexpr float crashFreeAcceleration = 3000.0f;
	constexpr float crashFlippedDelay = 0.6f;
	constexpr float crashAirborneDelay = 1.5f;

	// When a car counts as lost.
	constexpr float leftBehindDelay = 2.0f;
	constexpr float stuckOwnSpeed = 150.0f;
	constexpr float stuckWantedSpeed = 600.0f;
	constexpr float flippedUprightness = 0.2f;
	constexpr float flippedDelay = 2.5f;

	// Where a returning car may be put down.
	constexpr float rejoinClearance = 700.0f;
	constexpr float rejoinRowStep = 900.0f;
	constexpr int32 rejoinRowAttempts = 5;
	constexpr float rejoinTraceUp = 500.0f;
	constexpr float rejoinTraceDown = 1500.0f;
	constexpr float defaultRideHeight = 60.0f;

	FVector GetRoadDirection(const USplineComponent& road, float distance)
	{
		return road.GetDirectionAtDistanceAlongSpline(distance, worldSpace).GetSafeNormal2D();
	}

	FVector GetRightOf(const FVector& direction)
	{
		return FVector::CrossProduct(FVector::UpVector, direction).GetSafeNormal();
	}

	float WrapRoadDistance(float distance, float roadLength, bool bClosedLoop)
	{
		if (!bClosedLoop)
		{
			return FMath::Clamp(distance, 0.0f, roadLength);
		}

		const float wrapped = FMath::Fmod(distance, roadLength);
		return wrapped < 0.0f ? wrapped + roadLength : wrapped;
	}

	int32 CountWheelsOnGround(const UChaosVehicleMovementComponent& movement)
	{
		const UChaosWheeledVehicleMovementComponent* wheels = Cast<UChaosWheeledVehicleMovementComponent>(&movement);
		if (!wheels)
		{
			return 0;
		}

		int32 count = 0;
		for (int32 index = 0; index < wheels->GetNumWheels(); ++index)
		{
			count += wheels->GetWheelState(index).bInContact ? 1 : 0;
		}

		return count;
	}

	bool FindGround(const AActor& car, const FVector& location, float& outHeight)
	{
		FHitResult hit;
		const FCollisionQueryParams params(SCENE_QUERY_STAT(ChaseGround), false, &car);
		const FVector start = location + FVector(0.0, 0.0, rejoinTraceUp);
		const FVector end = location - FVector(0.0, 0.0, rejoinTraceDown);
		if (!car.GetWorld()->LineTraceSingleByObjectType(hit, start, end, FCollisionObjectQueryParams(ECC_WorldStatic), params))
		{
			return false;
		}

		outHeight = static_cast<float>(hit.ImpactPoint.Z);
		return true;
	}
}

const TCHAR* LexToString(EGChaseSpeedLimit speedLimit)
{
	switch (speedLimit)
	{
	case EGChaseSpeedLimit::Traffic:
		return TEXT("traffic");
	case EGChaseSpeedLimit::Corner:
		return TEXT("corner");
	case EGChaseSpeedLimit::RoadEnd:
		return TEXT("road end");
	case EGChaseSpeedLimit::Turning:
		return TEXT("turning");
	default:
		return TEXT("");
	}
}

float FGChaseVehicleDriver::GetRoadGap(float fromDistance, float toDistance, float roadLength, bool bClosedLoop)
{
	const float gap = toDistance - fromDistance;
	if (bClosedLoop && FMath::Abs(gap) > roadLength * 0.5f)
	{
		return gap - FMath::Sign(gap) * roadLength;
	}

	return gap;
}

void FGChaseVehicleDriver::Reset()
{
	IGChaseBrain* keptBrain = customBrain;
	*this = FGChaseVehicleDriver();
	customBrain = keptBrain;
	if (customBrain)
	{
		customBrain->Reset();
	}
}

void FGChaseVehicleDriver::SetBrain(IGChaseBrain* newBrain)
{
	customBrain = newBrain;
}

void FGChaseVehicleDriver::MeasureSteering(const AWheeledVehiclePawn& car)
{
	const UChaosWheeledVehicleMovementComponent* wheels = Cast<UChaosWheeledVehicleMovementComponent>(car.GetVehicleMovementComponent());
	const USkeletalMeshComponent* body = car.GetMesh();
	if (!wheels || !body)
	{
		return;
	}

	float frontAxle = -MAX_flt;
	float rearAxle = MAX_flt;
	float steerAngle = 0.0f;
	for (int32 index = 0; index < wheels->Wheels.Num() && index < wheels->WheelSetups.Num(); ++index)
	{
		const UChaosVehicleWheel* wheel = wheels->Wheels[index];
		if (!wheel)
		{
			continue;
		}

		const FChaosWheelSetup& setup = wheels->WheelSetups[index];
		const float along = static_cast<float>(body->GetSocketTransform(setup.BoneName, RTS_Component).GetLocation().X + setup.AdditionalOffset.X);
		frontAxle = FMath::Max(frontAxle, along);
		rearAxle = FMath::Min(rearAxle, along);
		if (wheel->bAffectedBySteering)
		{
			steerAngle = FMath::Max(steerAngle, wheel->MaxSteerAngle);
		}
	}

	if (frontAxle - rearAxle > 100.0f)
	{
		wheelbase = frontAxle - rearAxle;
	}

	if (steerAngle > 5.0f)
	{
		maxSteerAngle = FMath::DegreesToRadians(steerAngle);
	}

	UE_LOG(LogChase, Verbose, TEXT("%s steering measured: wheelbase %.0f cm, lock %.1f deg, at 50 mph %.2f, at 90 mph %.2f, input function %d"),
		*car.GetName(), wheelbase, FMath::RadiansToDegrees(maxSteerAngle),
		GetSteerAngle(*wheels, 2235.0f) / maxSteerAngle, GetSteerAngle(*wheels, 4023.0f) / maxSteerAngle,
		static_cast<int32>(wheels->SteeringInputRate.InputCurveFunction));
}

void FGChaseVehicleDriver::ApplyTyreGrip(const AWheeledVehiclePawn& car, const FGChaseProfile& profile, float gripShare)
{
	UChaosWheeledVehicleMovementComponent* wheels = Cast<UChaosWheeledVehicleMovementComponent>(car.GetVehicleMovementComponent());
	if (!wheels)
	{
		return;
	}

	// Loosened tyres lose the extra grip of the profile along with their own: a car that grips like a racing car
	// would shrug a knock off otherwise.
	const float grip = FMath::Lerp(FMath::Min(profile.TyreGrip, 1.0f), profile.TyreGrip, gripShare) * gripShare;

	// The wheel objects keep the vehicle's own friction, so the scale always applies to the stock value.
	for (int32 index = 0; index < wheels->Wheels.Num(); ++index)
	{
		if (const UChaosVehicleWheel* wheel = wheels->Wheels[index])
		{
			wheels->SetWheelFrictionMultiplier(index, wheel->FrictionForceMultiplier * grip);
		}
	}
}

float FGChaseVehicleDriver::GetCornerSpeedLimit(const USplineComponent& road, float carDistance, float speed, float grip, const FGChaseTrail* playerTrail)
{
	const float roadLength = road.GetSplineLength();
	const bool bClosedLoop = road.IsClosedLoop();
	const float horizon = FMath::Clamp(speed * cornerPlanTime, cornerPlanMinimum, cornerPlanMaximum);
	const float stepLength = horizon / static_cast<float>(cornerPlanSteps);

	float limit = MAX_flt;
	float previousDistance = carDistance;
	FVector previousDirection = GetRoadDirection(road, carDistance);
	for (int32 step = 1; step <= cornerPlanSteps; ++step)
	{
		const float ahead = stepLength * static_cast<float>(step);
		const float distance = WrapRoadDistance(carDistance + ahead, roadLength, bClosedLoop);
		const FVector direction = GetRoadDirection(road, distance);
		const float turn = FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(previousDirection, direction)), -1.0f, 1.0f));
		const float pieceStart = previousDistance;
		previousDistance = distance;
		previousDirection = direction;
		if (turn < cornerMinimumTurn)
		{
			continue;
		}

		// The speed this piece of road can be driven at: what the grip allows along the middle of the road,
		// or what the player car has shown along its own line.
		float cornerSpeedSquared = grip * stepLength / turn;
		if (playerTrail)
		{
			const float shownAtStart = playerTrail->GetSpeedAt(pieceStart, roadLength, bClosedLoop);
			const float shownAtEnd = playerTrail->GetSpeedAt(distance, roadLength, bClosedLoop);
			if (shownAtStart >= 0.0f && shownAtEnd >= 0.0f)
			{
				cornerSpeedSquared = FMath::Max(cornerSpeedSquared, FMath::Square(FMath::Min(shownAtStart, shownAtEnd) * trailSpeedGain));
			}
		}

		// The speed now from which the car can still brake down to it.
		const float brakingRoom = ahead - stepLength;
		limit = FMath::Min(limit, FMath::Sqrt(cornerSpeedSquared + 2.0f * cornerBraking * brakingRoom));
	}

	return limit;
}

float FGChaseVehicleDriver::GetSteerAngle(const UChaosVehicleMovementComponent& movement, float speed) const
{
	// Chaos turns the wheels less at speed, by the vehicle's own steering curve.
	float share = 1.0f;
	if (const UChaosWheeledVehicleMovementComponent* wheels = Cast<UChaosWheeledVehicleMovementComponent>(&movement))
	{
		const FRichCurve* curve = wheels->SteeringSetup.SteeringCurve.GetRichCurveConst();
		if (curve && curve->GetNumKeys() > 0)
		{
			share = FMath::Clamp(curve->Eval(FMath::Abs(speed) * centimetersPerSecondToMph), 0.1f, 1.0f);
		}
	}

	return maxSteerAngle * share;
}

float FGChaseVehicleDriver::GetSteeringInput(const UChaosVehicleMovementComponent& movement, float lockShare)
{
	// Chaos shapes the steering input before it reaches the wheels; ask for the input that ends up as the wanted share of the lock.
	const FVehicleInputRateConfig& shaping = movement.SteeringInputRate;
	const float wanted = FMath::Abs(lockShare);
	float input = wanted;

	if (shaping.InputCurveFunction == EInputFunctionType::SquaredFunction)
	{
		input = FMath::Sqrt(wanted);
	}
	else if (shaping.InputCurveFunction == EInputFunctionType::CustomCurve)
	{
		const FRichCurve* curve = shaping.UserCurve.GetRichCurveConst();
		if (curve && !curve->IsEmpty())
		{
			// The curve rises from 0 to 1; close in on the input that gives the wanted value.
			float low = 0.0f;
			float high = 1.0f;
			for (int32 step = 0; step < steeringCurveSearchSteps; ++step)
			{
				input = (low + high) * 0.5f;
				if (curve->Eval(input) < wanted)
				{
					low = input;
				}
				else
				{
					high = input;
				}
			}
		}
	}

	return lockShare < 0.0f ? -input : input;
}

void FGChaseVehicleDriver::MeasureRideHeight(const AWheeledVehiclePawn& car)
{
	float groundHeight = 0.0f;
	if (FindGround(car, car.GetActorLocation(), groundHeight))
	{
		rideHeight = FMath::Clamp(static_cast<float>(car.GetActorLocation().Z) - groundHeight, 0.0f, 200.0f);
	}
}

bool FGChaseVehicleDriver::Rejoin(AWheeledVehiclePawn& car, const AActor& player, const USplineComponent& road, const FGChaseProfile& profile,
	const UGChaseCoordinator* coordinator, const FGChaseSituation& situation, float carDistance, float playerDistance)
{
	const float roadLength = road.GetSplineLength();
	const bool bClosedLoop = road.IsClosedLoop();

	// A car far behind returns to the back of the chase; a car near the player is put back where it stands.
	const bool bFarBehind = situation.lead < -profile.RejoinDistance;
	const float baseDistance = bFarBehind ? playerDistance - profile.RejoinDistance : carDistance;
	const float baseOffset = FMath::Clamp(situation.ownOffset, -profile.MaxLaneOffset, profile.MaxLaneOffset);
	const float laneOffsets[] = { baseOffset, 0.0f, profile.LaneSpacing, -profile.LaneSpacing };

	for (int32 row = 0; row < rejoinRowAttempts; ++row)
	{
		const float distance = WrapRoadDistance(baseDistance - static_cast<float>(row) * rejoinRowStep, roadLength, bClosedLoop);
		const FVector direction = GetRoadDirection(road, distance);

		for (const float offset : laneOffsets)
		{
			FVector location = road.GetLocationAtDistanceAlongSpline(distance, worldSpace) + GetRightOf(direction) * offset;
			const bool bClearOfPlayer = FVector::DistSquared2D(location, player.GetActorLocation()) > FMath::Square(rejoinClearance);
			const bool bClearOfPack = !coordinator || coordinator->IsSpotFree(
				car, GetRoadGap(playerDistance, distance, roadLength, bClosedLoop), offset - situation.playerOffset, rejoinClearance);
			if (!bClearOfPlayer || !bClearOfPack)
			{
				continue;
			}

			float groundHeight = static_cast<float>(location.Z);
			FindGround(car, location, groundHeight);
			location.Z = groundHeight + (rideHeight >= 0.0f ? rideHeight : defaultRideHeight);

			car.SetActorLocationAndRotation(location, direction.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
			if (USkeletalMeshComponent* body = car.GetMesh())
			{
				body->SetPhysicsLinearVelocity(direction * FMath::Min(situation.playerSpeed, profile.MaxSpeed));
				body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
			}

			// The jump in speed is ours, not a crash.
			bHasLastVelocity = false;
			return true;
		}
	}

	return false;
}

void FGChaseVehicleDriver::Drive(AWheeledVehiclePawn& car, const AActor& player, const USplineComponent& road, const FGChaseProfile& profile,
	float healthShare, float deltaTime)
{
	UChaosVehicleMovementComponent* movement = car.GetVehicleMovementComponent();
	USkeletalMeshComponent* body = car.GetMesh();
	UWorld* world = car.GetWorld();
	const float roadLength = road.GetSplineLength();
	if (!movement || !body || !world || roadLength < 1.0f)
	{
		return;
	}

	const bool bClosedLoop = road.IsClosedLoop();
	const FVector carLocation = car.GetActorLocation();
	const FVector playerLocation = player.GetActorLocation();
	const float carDistance = road.GetDistanceAlongSplineAtLocation(carLocation, worldSpace);
	const float playerDistance = road.GetDistanceAlongSplineAtLocation(playerLocation, worldSpace);

	const FVector roadDirection = GetRoadDirection(road, carDistance);
	const FVector playerRoadDirection = GetRoadDirection(road, playerDistance);
	const FVector carForward = car.GetActorForwardVector().GetSafeNormal2D();
	const FVector bodyForward = car.GetActorForwardVector();
	const FVector bodyUp = car.GetActorUpVector();
	const float speed = movement->GetForwardSpeed();
	const int32 wheelsOnGround = CountWheelsOnGround(*movement);
	IGChaseBrain& activeBrain = customBrain ? *customBrain : static_cast<IGChaseBrain&>(brain);

	// Road ahead: how much it turns, and whether an open road is about to end.
	const float preview = FMath::Clamp(speed * previewTime, previewMinimum, previewMaximum);
	const FVector aheadDirection = GetRoadDirection(road, WrapRoadDistance(carDistance + preview, roadLength, bClosedLoop));
	const float bend = FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(roadDirection, aheadDirection)), -1.0f, 1.0f));
	const float roadLeft = bClosedLoop ? MAX_flt : roadLength - carDistance;

	// Measure the chase.
	FGChaseSituation situation;
	situation.lead = GetRoadGap(playerDistance, carDistance, roadLength, bClosedLoop);
	situation.playerOffset = static_cast<float>(FVector::DotProduct(
		playerLocation - road.GetLocationAtDistanceAlongSpline(playerDistance, worldSpace), GetRightOf(playerRoadDirection)));
	situation.ownOffset = static_cast<float>(FVector::DotProduct(
		carLocation - road.GetLocationAtDistanceAlongSpline(carDistance, worldSpace), GetRightOf(roadDirection)));
	situation.playerSpeed = FMath::Max(0.0f, static_cast<float>(FVector::DotProduct(player.GetVelocity(), playerRoadDirection)));
	situation.ownSpeed = static_cast<float>(FVector::DotProduct(car.GetVelocity(), roadDirection));

	// A knock from another car or a wall loosens the tyres for a moment, so the car goes where the knock sends it.
	UGCarContactSubsystem* contacts = world->GetSubsystem<UGCarContactSubsystem>();
	if (contacts)
	{
		slip.Hit(contacts->TakeKnock(*body), UGCarContactSubsystem::GetImpactSlipRules());
	}

	slip.Tick(deltaTime);

	staggerLeft = FMath::Max(staggerLeft - deltaTime, 0.0f);
	if (auto* enemy = Cast<AGNewCommoncar>(&car))
	{
		situation.bTouchingPlayer = enemy->HasRecentPlayerContact(player);
		situation.bRamLanded = enemy->HasLandedRam(player);

		// A car leaning back on the player car has braced for the touch: it takes one that is harder by the speed it comes back at.
		const float ramSpeed = enemy->TakePlayerRam();
		const float staggerSpeed = profile.StaggerSpeed + activeBrain.GetBraceSpeed(profile);
		if (profile.StaggerTime > 0.0f && ramSpeed >= staggerSpeed && !bWrecked)
		{
			UE_LOG(LogChase, Log, TEXT("%s is knocked out of control: rammed at %.0f cm/s"), *car.GetName(), ramSpeed);
			staggerLeft = profile.StaggerTime;
		}
	}

	situation.bRoadAllowsAttack = bend < attackMaximumBend
		&& roadLeft > preview + roadEndMargin
		&& FVector::DotProduct(carForward, roadDirection) > attackOwnAlignment
		&& FVector::DotProduct(player.GetActorForwardVector().GetSafeNormal2D(), playerRoadDirection) > attackPlayerAlignment;

	UGChaseCoordinator* coordinator = world->GetSubsystem<UGChaseCoordinator>();
	if (coordinator)
	{
		coordinator->RecordPlayer(playerDistance, situation.playerSpeed, roadLength, bClosedLoop);
	}

	// When two cars meet, the road tells which of them swerved into the other.
	if (contacts)
	{
		contacts->SetTravelDirection(*body, roadDirection);
		if (const UPrimitiveComponent* playerBody = Cast<UPrimitiveComponent>(player.GetRootComponent()))
		{
			contacts->SetTravelDirection(*playerBody, playerRoadDirection);
		}
	}

	FGChasePackReport report;
	report.lead = situation.lead;
	report.across = situation.ownOffset - situation.playerOffset;
	report.speed = situation.ownSpeed;

	// How much of the road a car that is in the way takes up: its width when it stands along the road, its length when across it.
	const float alongRoad = FMath::Abs(static_cast<float>(FVector::DotProduct(carForward, roadDirection)));
	const float widthAcross = alongRoad * profile.ContactWidth + FMath::Sqrt(FMath::Max(0.0f, 1.0f - FMath::Square(alongRoad))) * profile.ContactLength;

	// A hit that throws the car off its speed, a roll onto the roof or a long flight ends the chase for it.
	// A car still parked on the map can be wrecked like any other; only a car that is being driven can be in flight.
	const FVector velocity = body->GetPhysicsLinearVelocity();
	const float jolt = bHasLastVelocity ? static_cast<float>(FVector::Dist2D(velocity, lastVelocity)) - crashFreeAcceleration * deltaTime : 0.0f;
	lastVelocity = velocity;
	bHasLastVelocity = true;
	flippedTime = bodyUp.Z < flippedUprightness ? flippedTime + deltaTime : 0.0f;
	airborneTime = bAwake && wheelsOnGround == 0 ? airborneTime + deltaTime : 0.0f;

	// A car the player car has just knocked out of control is wrecked by a lighter hit.
	const float crashSpeedChange = profile.CrashSpeedChange * (staggerLeft > 0.0f ? profile.StaggerCrashShare : 1.0f);
	const bool bCrashed = jolt > crashSpeedChange || flippedTime > crashFlippedDelay || airborneTime > crashAirborneDelay;
	if (!bWrecked && profile.CrashSpeedChange > 0.0f && bCrashed)
	{
		UE_LOG(LogChase, Log, TEXT("%s is wrecked: %s"), *car.GetName(),
			jolt > crashSpeedChange
				? (staggerLeft > 0.0f ? TEXT("crashed out of control") : TEXT("crashed"))
				: (flippedTime > crashFlippedDelay ? TEXT("rolled over") : TEXT("thrown into the air")));
		bWrecked = true;
		wreckTime = 0.0f;
		activeBrain.Reset();

		// The weight of the body is kept low while the car is driven so that a shove does not roll it. A wreck is to tumble.
		if (auto* enemy = Cast<AGNewCommoncar>(&car))
		{
			enemy->RestoreCenterOfMass();
		}
	}

	// A wrecked car is out of the chase: nobody drives it, and the pack only knows it as something in the way.
	if (bWrecked)
	{
		wreckTime += deltaTime;
		lastSituation = situation;
		lastCommand = FGChaseCommand();
		targetSpeed = 0.0f;
		speedLimit = EGChaseSpeedLimit::None;
		aimPoint = carLocation;

		if (coordinator)
		{
			report.bObstacle = true;
			report.width = widthAcross;
			coordinator->Report(car, report, profile);
		}

		movement->SetThrottleInput(0.0f);
		movement->SetBrakeInput(0.0f);
		movement->SetHandbrakeInput(true);
		return;
	}

	// A car placed on the map waits for the player car to come to it and for room in the chase.
	if (!bAwake)
	{
		const bool bWaits = profile.WakeDistance > 0.0f && car.IsNetStartupActor();
		const bool bPlayerNear = FMath::Abs(situation.lead) < profile.WakeDistance;
		bAwake = !bWaits || (bPlayerNear && (!coordinator || coordinator->HasRoom(car)));
		if (!bAwake)
		{
			// Until then it is one more thing on the road for the chase to drive around.
			if (coordinator)
			{
				report.bObstacle = true;
				report.width = widthAcross;
				coordinator->Report(car, report, profile);
			}

			lastSituation = situation;
			lastCommand = FGChaseCommand();
			targetSpeed = 0.0f;
			speedLimit = EGChaseSpeedLimit::None;
			aimPoint = carLocation;
			movement->SetThrottleInput(0.0f);
			movement->SetBrakeInput(0.0f);
			movement->SetSteeringInput(0.0f);
			movement->SetHandbrakeInput(true);
			return;
		}
	}

	float followingLimit = MAX_flt;
	if (coordinator)
	{
		report.bAttacking = activeBrain.IsAttacking();
		report.bFallingBack = activeBrain.IsFallingBack();
		report.bTakesTurns = activeBrain.TakesTurns(profile);
		report.bWantsBlock = activeBrain.WantsBlock(profile);

		const FGChasePackSlot slot = coordinator->Report(car, report, profile);
		situation.formationLane = slot.lane;
		situation.formationRow = slot.row;
		situation.flankSide = slot.flankSide;
		situation.bBlocks = slot.bBlocks;
		situation.bReliefWaiting = slot.bReliefWaiting;
		situation.bHasAttackSlot = slot.bHasAttackSlot;
		situation.bLeftBlocked = slot.bLeftBlocked;
		situation.bRightBlocked = slot.bRightBlocked;
		situation.bRearBlocked = slot.bRearBlocked;
		followingLimit = coordinator->GetFollowingSpeedLimit(car);
	}
	else
	{
		situation.bHasAttackSlot = true;
	}

	if (!bStarted)
	{
		bStarted = true;
		random.Initialize(static_cast<int32>(GetTypeHash(car.GetFName())) ^ FMath::Rand());
		MeasureSteering(car);
		ApplyTyreGrip(car, profile, 1.0f);
		appliedGripShare = 1.0f;

		const bool bJustSpawned = car.GetGameTimeSinceCreation() < rollingStartMaximumAge && FMath::Abs(speed) < stuckOwnSpeed;

		// The spawner does not look where it puts a car. One that appeared among the chasing cars moves to a free place behind them.
		const bool bSpawnedIntoPack = bJustSpawned && coordinator
			&& !coordinator->IsSpotFree(car, situation.lead, situation.ownOffset - situation.playerOffset, rejoinClearance);
		if (bSpawnedIntoPack && Rejoin(car, player, road, profile, coordinator, situation, carDistance, playerDistance))
		{
			return;
		}

		if (bJustSpawned && situation.lead < 0.0f && situation.playerSpeed > rollingStartMinimumPlayerSpeed)
		{
			body->SetPhysicsLinearVelocity(bodyForward * FMath::Min(situation.playerSpeed * rollingStartSpeedShare, profile.MaxSpeed));
			bHasLastVelocity = false;
		}
	}

	if (rideHeight < 0.0f && wheelsOnGround >= 3 && bodyUp.Z > assistUprightness)
	{
		MeasureRideHeight(car);
	}

	// Loosened tyres hold less; the wheels are told whenever that changes.
	const float gripShare = slip.GetGripShare();
	if (!FMath::IsNearlyEqual(gripShare, appliedGripShare, gripShareStep) || (gripShare >= 1.0f && appliedGripShare < 1.0f))
	{
		ApplyTyreGrip(car, profile, gripShare);
		appliedGripShare = gripShare;
	}

	// Damage taken beside the player car sends the car to the back.
	const bool bOnTurn = activeBrain.IsOnTurn();
	if (bOnTurn && !bWasOnTurn)
	{
		turnStartHealth = healthShare;
	}

	bWasOnTurn = bOnTurn;
	situation.bHurt = bOnTurn && profile.RetreatDamage > 0.0f && turnStartHealth - healthShare >= profile.RetreatDamage;

	FGChaseCommand command = activeBrain.Update(situation, profile, deltaTime, random);

	// A parked car or a wreck ahead is driven around whatever the car is doing. A slow pack car ahead is driven around and
	// a pack car beside this one is not driven into, unless the hit on the player car is already under way.
	const bool bCommitted = activeBrain.IsCommitted();
	FGChaseDodge dodge;
	bool bHemmedIn = false;
	if (coordinator)
	{
		const float across = command.offset - situation.playerOffset;
		dodge = coordinator->SteerAround(car, across, situation.playerSpeed,
			-profile.MaxLaneOffset - situation.playerOffset, profile.MaxLaneOffset - situation.playerOffset, profile, bCommitted);
		if (bCommitted)
		{
			command.offset = dodge.across != across ? situation.playerOffset + dodge.across : command.offset;
		}
		else
		{
			const float allowed = coordinator->LimitSideways(car, dodge.across, profile);
			const float ownAcross = situation.ownOffset - situation.playerOffset;
			bHemmedIn = dodge.sideways > 0.0f && FMath::Abs(allowed - ownAcross) < dodge.sideways - hemmedInSlack;
			command.offset = situation.playerOffset + allowed;
		}

		if (dodge.sideways > 0.0f)
		{
			command.steerUrgency = 1.0f;
		}
	}

	lastSituation = situation;
	lastCommand = command;

	// Speed the road and the cars ahead allow.
	targetSpeed = command.speed;
	speedLimit = EGChaseSpeedLimit::None;
	const auto limitSpeed = [this](float limit, EGChaseSpeedLimit reason)
	{
		if (limit < targetSpeed)
		{
			targetSpeed = limit;
			speedLimit = reason;
		}
	};

	limitSpeed(followingLimit, EGChaseSpeedLimit::Traffic);

	// Heading into something that stands in the way: no faster than leaves the time to swerve clear of it.
	if (dodge.sideways > 0.0f)
	{
		const float room = FMath::Max(dodge.ahead - profile.ContactLength, 0.0f);
		const float swerveTime = dodge.sideways / lateralSpeedSwerve + dodgeSpareTime;
		limitSpeed(dodge.speed + room / swerveTime, EGChaseSpeedLimit::Traffic);
		if (bHemmedIn)
		{
			limitSpeed(FMath::Sqrt(FMath::Square(FMath::Max(dodge.speed, 0.0f)) + 2.0f * hemmedInBraking * FMath::Max(room - hemmedInGap, 0.0f)),
				EGChaseSpeedLimit::Traffic);
		}
	}
	// The road ahead of the player car is not on its trail yet; a car level with it trusts the speed it is doing now.
	float cornerLimit = GetCornerSpeedLimit(road, carDistance, FMath::Max(speed, 0.0f), profile.CornerGrip * cornerGripShare,
		coordinator ? &coordinator->GetPlayerTrail() : nullptr);
	// So does the car in front of it: it is there to be in the way, not to get away or to stop for every bend.
	const bool bLeadsPlayer = activeBrain.IsBlocking() && situation.lead > 0.0f && situation.lead < profile.BlockLead + profile.RowSpacing * blockTrustRows;
	if (FMath::Abs(situation.lead) < profile.ContactLength + levelMargin || bLeadsPlayer)
	{
		cornerLimit = FMath::Max(cornerLimit, situation.playerSpeed);
	}

	limitSpeed(cornerLimit, EGChaseSpeedLimit::Corner);

	if (!bClosedLoop)
	{
		const float brakingRoom = FMath::Max(0.0f, roadLeft - roadEndMargin);
		limitSpeed(FMath::Sqrt(2.0f * roadEndBraking * brakingRoom), EGChaseSpeedLimit::RoadEnd);
	}

	// Lost cars come back instead of sitting out the chase.
	leftBehindTime = situation.lead < -profile.LeashDistance ? leftBehindTime + deltaTime : 0.0f;
	stuckTime = targetSpeed > stuckWantedSpeed && FMath::Abs(speed) < stuckOwnSpeed ? stuckTime + deltaTime : 0.0f;
	const bool bLost = leftBehindTime > leftBehindDelay || stuckTime > profile.StuckTime || flippedTime > flippedDelay;
	if (bLost && profile.bRejoinWhenLost && Rejoin(car, player, road, profile, coordinator, situation, carDistance, playerDistance))
	{
		UE_LOG(LogChase, Log, TEXT("%s was put back on the road: %s"), *car.GetName(),
			leftBehindTime > leftBehindDelay ? TEXT("left behind") : (flippedTime > flippedDelay ? TEXT("off its wheels") : TEXT("stuck")));
		activeBrain.Reset();
		steering = 0.0f;
		leftBehindTime = 0.0f;
		stuckTime = 0.0f;
		flippedTime = 0.0f;
		return;
	}

	// Steer at a point ahead on the road, moved sideways towards the wanted lane.
	const float urgency = FMath::Clamp(command.steerUrgency, 0.0f, 1.0f);
	const float lookAhead = FMath::Clamp(
		lookAheadBase + FMath::Max(speed, 0.0f) * FMath::Lerp(lookAheadTimeCalm, lookAheadTimeSwerve, urgency), lookAheadBase, lookAheadMaximum);
	const float aimDistance = WrapRoadDistance(carDistance + lookAhead, roadLength, bClosedLoop);

	// The aim point moves aside by a share of the look-ahead, and by no more than the car may cross in the time it takes to get there.
	const float timeToAim = lookAhead / FMath::Max(speed, steeringMinimumSpeed);
	const float maximumShift = FMath::Min(
		lookAhead * FMath::Lerp(lateralShiftCalm, lateralShiftSwerve, urgency),
		timeToAim * FMath::Lerp(lateralSpeedCalm, lateralSpeedSwerve, urgency));
	const float aimOffset = FMath::Clamp(command.offset, situation.ownOffset - maximumShift, situation.ownOffset + maximumShift);
	aimPoint = road.GetLocationAtDistanceAlongSpline(aimDistance, worldSpace) + GetRightOf(GetRoadDirection(road, aimDistance)) * aimOffset;

	const FVector wantedDirection = (aimPoint - carLocation).GetSafeNormal2D();
	const float headingError = static_cast<float>(FMath::Atan2(
		FVector::CrossProduct(carForward, wantedDirection).Z, FVector::DotProduct(carForward, wantedDirection)));
	if (FMath::Abs(headingError) > largeHeadingError)
	{
		limitSpeed(FMath::GetMappedRangeValueClamped(FVector2f(largeHeadingError, acrossRoadHeadingError),
			FVector2f(largeHeadingErrorSpeed, acrossRoadSpeed), FMath::Abs(headingError)), EGChaseSpeedLimit::Turning);
	}

	// Pointing at a road edge: no faster than lets the car straighten up before it gets there.
	const float towardsEdge = static_cast<float>(FVector::DotProduct(carForward, GetRightOf(roadDirection)));
	if (FMath::Abs(towardsEdge) > edgeMinimumAngle)
	{
		const float room = FMath::Max(profile.MaxLaneOffset + edgeMargin - FMath::Sign(towardsEdge) * situation.ownOffset, edgeMinimumRoom);
		const float edgeLimit = FMath::Sqrt(2.0f * profile.CornerGrip * edgeGripShare * room) / FMath::Abs(towardsEdge);
		limitSpeed(FMath::Max(edgeLimit, acrossRoadSpeed), EGChaseSpeedLimit::Turning);
	}

	// The arc through the aim point, no tighter than the tyres hold at this speed.
	const float steeringSpeed = FMath::Max(speed, steeringMinimumSpeed);
	const float maximumCurvature = profile.CornerGrip / FMath::Square(steeringSpeed);
	const float aimRange = FMath::Max(static_cast<float>(FVector::Dist2D(aimPoint, carLocation)), lookAheadBase);
	const float curvature = FMath::Clamp(2.0f * FMath::Sin(headingError) / aimRange, -maximumCurvature, maximumCurvature);

	// Steer for that arc, and against the difference between the yaw rate it needs and the one the car has.
	const FVector angularVelocity = body->GetPhysicsAngularVelocityInRadians();
	const float yawCurvature = static_cast<float>(angularVelocity.Z) / steeringSpeed;
	const float steeringCurvature = curvature + yawFeedback * (curvature - yawCurvature);
	const float lockShare = FMath::Clamp(FMath::Atan(wheelbase * steeringCurvature) / GetSteerAngle(*movement, speed), -1.0f, 1.0f);
	steering = FMath::FInterpTo(steering, GetSteeringInput(*movement, lockShare), deltaTime, steeringResponse);

	const bool bUpright = bodyUp.Z > assistUprightness;
	if (speed > rollGuardMinimumSpeed && bodyUp.Z > 0.3)
	{
		const float rollError = static_cast<float>(FVector::DotProduct(FVector::CrossProduct(bodyUp, FVector::UpVector), bodyForward));
		const float rollRate = static_cast<float>(FVector::DotProduct(angularVelocity, bodyForward));
		const float rollAcceleration = FMath::Clamp(rollGuardStiffness * rollError - rollGuardDamping * rollRate, -rollGuardLimit, rollGuardLimit);
		body->AddTorqueInRadians(bodyForward * rollAcceleration, NAME_None, true);
	}

	// Pedals first; the push only covers what the engine and the brakes cannot.
	const float speedError = targetSpeed - speed;
	const bool bAssistAllowed = profile.AssistAcceleration > 0.0f
		&& staggerLeft <= 0.0f
		&& bUpright
		&& wheelsOnGround >= assistMinimumWheels
		&& FVector::DotProduct(carForward, roadDirection) > assistAlignment;
	if (bAssistAllowed && FMath::Abs(speedError) > assistDeadZone)
	{
		const float push = FMath::Min((FMath::Abs(speedError) - assistDeadZone) * assistGain, profile.AssistAcceleration);
		if (speedError > 0.0f)
		{
			const float onLine = FMath::GetMappedRangeValueClamped(
				FVector2f(assistFullHeadingError, assistNoHeadingError), FVector2f(1.0f, 0.0f), FMath::Abs(headingError));
			body->AddForce(bodyForward * (push * onLine), NAME_None, true);
		}
		else if (speed > brakeMinimumSpeed)
		{
			body->AddForce(bodyForward * -push, NAME_None, true);
		}
	}

	const bool bHold = targetSpeed < holdTargetSpeed && FMath::Abs(speed) < holdOwnSpeed;
	movement->SetHandbrakeInput(bHold);
	// A car knocked out of control has little of its steering and throttle; they come back as it gathers itself.
	const float control = staggerLeft > 0.0f && profile.StaggerTime > 0.0f
		? FMath::Lerp(1.0f, profile.StaggerControl, FMath::Min(staggerLeft / profile.StaggerTime, 1.0f))
		: 1.0f;
	movement->SetSteeringInput(bHold ? 0.0f : steering * control);
	movement->SetThrottleInput(bHold ? 0.0f : FMath::Clamp(speedError / throttleFullError, 0.0f, 1.0f) * control);
	movement->SetBrakeInput(speed > brakeMinimumSpeed ? FMath::Clamp((-speedError - brakeDeadZone) / brakeFullError, 0.0f, 1.0f) : 0.0f);
}
