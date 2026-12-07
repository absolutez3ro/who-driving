// Development aid, compiled out of shipping builds.
//
// "wd.AI.ChaseProbe 90 140 60 time=20 spawn" makes the player car drive itself along the road at 90, then 140,
// then 60 km/h for 20 seconds each and writes what every enemy car is doing to the log, so the chase can be
// watched and measured without anyone at the wheel. "wd.AI.ChaseProbe" without speeds stops it.
//
//   time=<seconds>  how long every speed is held (default 20)
//   weave=<metres>  the player car swings this far to both sides of the road centre (default 0)
//   grip=<cm/s²>    sideways grip the player car slows down to in a bend (default 900; a bold human driver is nearer 1500)
//   spawn           spawns the first enemy wave at once instead of waiting for a checkpoint
//   quit            closes the game when the run is over

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AI/AGSplineActor.h"
#include "AI/Chase/GChaseVehicleDriver.h"
#include "AI/GAIControllerCommonCar.h"
#include "AI/GEnemySpawner.h"
#include "AI/GNewCommoncar.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GPlayerCar.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogChaseProbe, Log, All);

namespace
{
	constexpr ESplineCoordinateSpace::Type probeSpace = ESplineCoordinateSpace::World;
	constexpr float probeKmhToSpeed = 100000.0f / 3600.0f;
	constexpr float probeSpeedToKmh = 0.036f;
	constexpr float probeLogInterval = 0.25f;
	constexpr float probeSpawnDelay = 1.0f;

	// The player car aims at a point this far ahead on the road.
	constexpr float probeLookAheadTime = 0.6f;
	constexpr float probeLookAheadMinimum = 1200.0f;

	// Heading error that gives full steering.
	constexpr float probeFullSteerAngle = 0.4f;

	// Pedal response to a speed error, cm/s.
	constexpr float probeThrottleFullError = 300.0f;
	constexpr float probeBrakeDeadZone = 150.0f;
	constexpr float probeBrakeFullError = 600.0f;

	// Seconds one swing from side to side takes.
	constexpr float probeWeavePeriod = 9.0f;

	struct FGChaseProbe
	{
		TWeakObjectPtr<UWorld> world;
		TArray<float> speeds;
		float timePerSpeed = 20.0f;
		float weave = 0.0f;

		// Sideways grip assumed when slowing down for a bend, cm/s².
		float cornerGrip = 900.0f;
		float time = 0.0f;
		float nextLogTime = 0.0f;
		bool bSpawnWave = false;
		bool bQuitWhenDone = false;

		bool Tick();
		void Log(const AGPlayerCar& player, const USplineComponent& road, float playerDistance, float targetSpeed) const;
	};

	FGChaseProbe probe;
	FTSTicker::FDelegateHandle probeTicker;

	float WrapProbeDistance(const USplineComponent& road, float distance)
	{
		const float roadLength = road.GetSplineLength();
		if (!road.IsClosedLoop())
		{
			return FMath::Clamp(distance, 0.0f, roadLength);
		}

		const float wrapped = FMath::Fmod(distance, roadLength);
		return wrapped < 0.0f ? wrapped + roadLength : wrapped;
	}

	FVector GetProbeRoadRight(const USplineComponent& road, float distance)
	{
		const FVector direction = road.GetDirectionAtDistanceAlongSpline(distance, probeSpace).GetSafeNormal2D();
		return FVector::CrossProduct(FVector::UpVector, direction).GetSafeNormal();
	}

	float GetProbeRoadOffset(const USplineComponent& road, const FVector& location, float distance)
	{
		return static_cast<float>(FVector::DotProduct(
			location - road.GetLocationAtDistanceAlongSpline(distance, probeSpace), GetProbeRoadRight(road, distance)));
	}

	void FGChaseProbe::Log(const AGPlayerCar& player, const USplineComponent& road, float playerDistance, float targetSpeed) const
	{
		UE_LOG(LogChaseProbe, Display, TEXT("PLAYER t=%.2f v=%.0f target=%.0f road=%.0f side=%.1f up=%.2f"),
			time,
			player.GetVelocity().Size2D() * probeSpeedToKmh,
			targetSpeed * probeSpeedToKmh,
			playerDistance * 0.01f,
			GetProbeRoadOffset(road, player.GetActorLocation(), playerDistance) * 0.01f,
			player.GetActorUpVector().Z);

		for (TActorIterator<AGNewCommoncar> carIterator(world.Get()); carIterator; ++carIterator)
		{
			const AGNewCommoncar* car = *carIterator;
			const AGAIControllerCommonCar* controller = Cast<AGAIControllerCommonCar>(car->GetController());
			UChaosVehicleMovementComponent* movement = car->GetVehicleMovementComponent();
			if (!controller || !movement)
			{
				continue;
			}

			const bool bChase = controller->UsesChaseDriver();
			const FGChaseVehicleDriver& driver = controller->GetChaseDriver();
			const float carDistance = road.GetDistanceAlongSplineAtLocation(car->GetActorLocation(), probeSpace);
			const float lead = FGChaseVehicleDriver::GetRoadGap(playerDistance, carDistance, road.GetSplineLength(), road.IsClosedLoop());
			const FString state = !bChase
				? FString(TEXT("Legacy"))
				: (driver.IsWrecked() ? FString(TEXT("Wrecked"))
					: (driver.IsAwake() ? StaticEnum<EGChaseState>()->GetNameStringByValue(static_cast<int64>(driver.GetState())) : FString(TEXT("Parked"))));

			// Heading against the road (degrees, right is positive), yaw rate (degrees a second) and speed across the road (m/s).
			const FVector roadDirection = road.GetDirectionAtDistanceAlongSpline(carDistance, probeSpace).GetSafeNormal2D();
			const FVector carForward = car->GetActorForwardVector().GetSafeNormal2D();
			const float heading = FMath::RadiansToDegrees(static_cast<float>(FMath::Atan2(
				FVector::CrossProduct(roadDirection, carForward).Z, FVector::DotProduct(roadDirection, carForward))));
			const float yawRate = car->GetMesh() ? static_cast<float>(car->GetMesh()->GetPhysicsAngularVelocityInDegrees().Z) : 0.0f;
			const float sideSpeed = static_cast<float>(FVector::DotProduct(car->GetVelocity(), GetProbeRoadRight(road, carDistance))) * 0.01f;

			UE_LOG(LogChaseProbe, Display,
				TEXT("CAR t=%.2f state=%s lead=%.1f side=%.1f v=%.0f want=%.0f go=%.0f lim=%s wantside=%.1f steer=%.2f thr=%.2f brk=%.2f up=%.2f touch=%d slot=%d head=%.1f yaw=%.1f vy=%.1f name=%s"),
				time,
				*state,
				lead * 0.01f,
				GetProbeRoadOffset(road, car->GetActorLocation(), carDistance) * 0.01f,
				car->GetVelocity().Size2D() * probeSpeedToKmh,
				bChase ? driver.GetCommand().speed * probeSpeedToKmh : 0.0f,
				bChase ? driver.GetTargetSpeed() * probeSpeedToKmh : 0.0f,
				bChase && driver.GetSpeedLimit() != EGChaseSpeedLimit::None ? LexToString(driver.GetSpeedLimit()) : TEXT("-"),
				bChase ? driver.GetCommand().offset * 0.01f : 0.0f,
				movement->GetSteeringInput(),
				movement->GetThrottleInput(),
				movement->GetBrakeInput(),
				car->GetActorUpVector().Z,
				driver.GetSituation().bTouchingPlayer ? 1 : 0,
				driver.GetSituation().bHasAttackSlot ? 1 : 0,
				heading,
				yawRate,
				sideSpeed,
				*car->GetName());
		}
	}

	bool FGChaseProbe::Tick()
	{
		UWorld* liveWorld = world.Get();
		if (!liveWorld)
		{
			return false;
		}

		TActorIterator<AGPlayerCar> playerIterator(liveWorld);
		TActorIterator<AAGSplineActor> roadIterator(liveWorld);
		if (!playerIterator || !roadIterator)
		{
			return true;
		}

		AGPlayerCar* player = *playerIterator;
		UChaosVehicleMovementComponent* movement = player->GetVehicleMovementComponent();
		const USplineComponent* road = roadIterator->FindComponentByClass<USplineComponent>();
		if (!movement || !road || road->GetSplineLength() < 1.0f)
		{
			return true;
		}

		const float previousTime = time;
		time += liveWorld->GetDeltaSeconds();

		const int32 speedIndex = FMath::FloorToInt32(time / timePerSpeed);
		if (!speeds.IsValidIndex(speedIndex))
		{
			movement->SetThrottleInput(0.0f);
			movement->SetSteeringInput(0.0f);
			movement->SetBrakeInput(0.0f);
			UE_LOG(LogChaseProbe, Display, TEXT("Chase probe finished after %.0f s"), time);
			if (bQuitWhenDone)
			{
				FPlatformMisc::RequestExit(false);
			}

			return false;
		}

		if (bSpawnWave && previousTime < probeSpawnDelay && time >= probeSpawnDelay)
		{
			if (TActorIterator<AGEnemySpawner> spawnerIterator(liveWorld); spawnerIterator)
			{
				spawnerIterator->SpawnWave(0);
			}
		}

		const FVector location = player->GetActorLocation();
		const FVector forward = player->GetActorForwardVector().GetSafeNormal2D();
		const float speed = static_cast<float>(player->GetVelocity().Size2D());
		const float playerDistance = road->GetDistanceAlongSplineAtLocation(location, probeSpace);

		// Steering: a point ahead on the road, swinging from side to side when asked to.
		const float lookAhead = FMath::Max(probeLookAheadMinimum, speed * probeLookAheadTime);
		const float aimDistance = WrapProbeDistance(*road, playerDistance + lookAhead);
		const float aimOffset = weave * FMath::Sin(time * UE_TWO_PI / probeWeavePeriod);
		const FVector aimPoint = road->GetLocationAtDistanceAlongSpline(aimDistance, probeSpace) + GetProbeRoadRight(*road, aimDistance) * aimOffset;
		const FVector wantedDirection = (aimPoint - location).GetSafeNormal2D();
		const float headingError = static_cast<float>(FMath::Atan2(
			FVector::CrossProduct(forward, wantedDirection).Z, FVector::DotProduct(forward, wantedDirection)));

		// Speed: the asked one, less in a bend.
		const FVector directionHere = road->GetDirectionAtDistanceAlongSpline(playerDistance, probeSpace).GetSafeNormal2D();
		const FVector directionAhead = road->GetDirectionAtDistanceAlongSpline(aimDistance, probeSpace).GetSafeNormal2D();
		const float bend = FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(directionHere, directionAhead)), -1.0f, 1.0f));
		float targetSpeed = speeds[speedIndex] * probeKmhToSpeed;
		if (bend > 0.05f)
		{
			targetSpeed = FMath::Min(targetSpeed, FMath::Sqrt(cornerGrip * lookAhead / bend));
		}

		const float speedError = targetSpeed - speed;
		movement->SetSteeringInput(FMath::Clamp(headingError / probeFullSteerAngle, -1.0f, 1.0f));
		movement->SetThrottleInput(FMath::Clamp(speedError / probeThrottleFullError, 0.0f, 1.0f));
		movement->SetBrakeInput(FMath::Clamp((-speedError - probeBrakeDeadZone) / probeBrakeFullError, 0.0f, 1.0f));
		movement->SetHandbrakeInput(false);

		if (time >= nextLogTime)
		{
			nextLogTime = time + probeLogInterval;
			Log(*player, *road, playerDistance, targetSpeed);
		}

		return true;
	}

	void RunChaseProbe(const TArray<FString>& arguments, UWorld* world)
	{
		FTSTicker::RemoveTicker(probeTicker);
		probeTicker.Reset();
		probe = FGChaseProbe();
		probe.world = world;

		for (const FString& argument : arguments)
		{
			if (FParse::Value(*argument, TEXT("time="), probe.timePerSpeed))
			{
				probe.timePerSpeed = FMath::Max(probe.timePerSpeed, 1.0f);
			}
			else if (FParse::Value(*argument, TEXT("weave="), probe.weave))
			{
				probe.weave *= 100.0f;
			}
			else if (FParse::Value(*argument, TEXT("grip="), probe.cornerGrip))
			{
				probe.cornerGrip = FMath::Max(probe.cornerGrip, 100.0f);
			}
			else if (argument.Equals(TEXT("spawn"), ESearchCase::IgnoreCase))
			{
				probe.bSpawnWave = true;
			}
			else if (argument.Equals(TEXT("quit"), ESearchCase::IgnoreCase))
			{
				probe.bQuitWhenDone = true;
			}
			else if (argument.IsNumeric())
			{
				probe.speeds.Add(FMath::Max(0.0f, FCString::Atof(*argument)));
			}
		}

		if (!world || probe.speeds.IsEmpty())
		{
			UE_LOG(LogChaseProbe, Display, TEXT("Chase probe stopped"));
			return;
		}

		UE_LOG(LogChaseProbe, Display, TEXT("Chase probe started: %d speed(s), %.0f s each"), probe.speeds.Num(), probe.timePerSpeed);
		probeTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
		{
			return probe.Tick();
		}));
	}

	FAutoConsoleCommandWithWorldAndArgs chaseProbeCommand(
		TEXT("wd.AI.ChaseProbe"),
		TEXT("Development: the player car drives itself along the road and every enemy car is logged. ")
		TEXT("Usage: wd.AI.ChaseProbe <km/h> [<km/h> ...] [time=<seconds>] [weave=<metres>] [grip=<cm/s2>] [spawn] [quit]. No speeds: stop."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunChaseProbe));
}

#endif
