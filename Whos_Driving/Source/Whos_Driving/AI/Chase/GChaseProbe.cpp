// Development aid, compiled out of shipping builds.
//
// "wd.AI.ChaseProbe 90 140 60 time=20 spawn" makes the player car drive itself along the road at 90, then 140,
// then 60 km/h for 20 seconds each and writes what every enemy car is doing to the log, so the chase can be
// watched and measured without anyone at the wheel. "wd.AI.ChaseProbe" without speeds stops it.
//
//   time=<seconds>  how long every speed is held (default 20)
//   weave=<metres>  the player car swings this far to both sides of the road centre (default 0)
//   surge=<km/h>    the player car speeds up and slows down by this much around every speed, like a driver who is not a robot (default 0)
//   grip=<cm/s²>    sideways grip the player car slows down to in a bend (default 900; a bold human driver is nearer 1500)
//   spawn           spawns the first enemy wave at once instead of waiting for a checkpoint
//   bus=<count>     puts that many BUS-IK on the road at once
//   nofail          the player car is kept in one piece and a lost race does not park the enemies; without it a run
//                   ends when the enemies have shot the player car to pieces, as nobody repairs it here
//   contacts        also logs every sudden change of a car's speed or spin (JOLT), and once what the car bodies are made of (BODY)
//   quit            closes the game when the run is over

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AI/AGSplineActor.h"
#include "AI/Chase/GChaseVehicleDriver.h"
#include "AI/GAIControllerCommonCar.h"
#include "AI/GEnemySpawner.h"
#include "AI/GNewCommoncar.h"
#include "ChaosVehicleMovementComponent.h"
#include "ChaosVehicleWheel.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GGameState.h"
#include "GPlayerCar.h"
#include "GVehicleModuleComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Parse.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "Vehicle/ArcadePhysics/GArcadeVehicleComponent.h"
#include "Vehicle/ArcadePhysics/GArcadeVehicleTuning.h"
#include "WheeledVehiclePawn.h"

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
	constexpr float probeSurgePeriod = 7.0f;

	// A change of speed (cm/s) or spin (degrees a second) within one frame that no engine, brake or tyre produces.
	constexpr float probeJoltSpeed = 100.0f;
	constexpr float probeJoltSpin = 12.0f;

	// The car bodies are described once the first enemies are on the road.
	constexpr float probeBodiesTime = 3.0f;

	struct FGChaseProbeMotion
	{
		FVector velocity = FVector::ZeroVector;

		// Degrees a second.
		FVector spin = FVector::ZeroVector;
	};

	struct FGChaseProbe
	{
		TWeakObjectPtr<UWorld> world;
		TArray<float> speeds;
		float timePerSpeed = 20.0f;
		float weave = 0.0f;
		float surge = 0.0f;

		// Sideways grip assumed when slowing down for a bend, cm/s².
		float cornerGrip = 900.0f;
		float time = 0.0f;
		float nextLogTime = 0.0f;
		bool bSpawnWave = false;
		int32 busCount = 0;
		bool bKeepRacing = false;
		bool bQuitWhenDone = false;
		bool bLogContacts = false;
		bool bBodiesLogged = false;
		TMap<TWeakObjectPtr<const AWheeledVehiclePawn>, FGChaseProbeMotion> motions;

		bool Tick();
		void LogJolts(UWorld& liveWorld);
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
		// Heading against the road (degrees, right is positive), yaw rate (degrees a second) and speed across the road (m/s).
		const FVector playerRoadDirection = road.GetDirectionAtDistanceAlongSpline(playerDistance, probeSpace).GetSafeNormal2D();
		const FVector playerForward = player.GetActorForwardVector().GetSafeNormal2D();
		const UPrimitiveComponent* playerBody = Cast<UPrimitiveComponent>(player.GetRootComponent());
		const auto* playerArcade = player.FindComponentByClass<UGArcadeVehicleComponent>();
		UE_LOG(LogChaseProbe, Display, TEXT("PLAYER t=%.2f v=%.0f target=%.0f road=%.0f side=%.1f up=%.2f head=%.1f yaw=%.1f vy=%.1f grip=%.2f"),
			time,
			player.GetVelocity().Size2D() * probeSpeedToKmh,
			targetSpeed * probeSpeedToKmh,
			playerDistance * 0.01f,
			GetProbeRoadOffset(road, player.GetActorLocation(), playerDistance) * 0.01f,
			player.GetActorUpVector().Z,
			FMath::RadiansToDegrees(static_cast<float>(FMath::Atan2(
				FVector::CrossProduct(playerRoadDirection, playerForward).Z, FVector::DotProduct(playerRoadDirection, playerForward)))),
			playerBody ? static_cast<float>(playerBody->GetPhysicsAngularVelocityInDegrees().Z) : 0.0f,
			static_cast<float>(FVector::DotProduct(player.GetVelocity(), GetProbeRoadRight(road, playerDistance))) * 0.01f,
			playerArcade ? playerArcade->GetImpactGripShare() : 1.0f);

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
					: (driver.IsAwake() ? driver.GetBrain().GetStateName() : FString(TEXT("Parked"))));

			// Heading against the road (degrees, right is positive), yaw rate (degrees a second) and speed across the road (m/s).
			const FVector roadDirection = road.GetDirectionAtDistanceAlongSpline(carDistance, probeSpace).GetSafeNormal2D();
			const FVector carForward = car->GetActorForwardVector().GetSafeNormal2D();
			const float heading = FMath::RadiansToDegrees(static_cast<float>(FMath::Atan2(
				FVector::CrossProduct(roadDirection, carForward).Z, FVector::DotProduct(roadDirection, carForward))));
			const float yawRate = car->GetMesh() ? static_cast<float>(car->GetMesh()->GetPhysicsAngularVelocityInDegrees().Z) : 0.0f;
			const float sideSpeed = static_cast<float>(FVector::DotProduct(car->GetVelocity(), GetProbeRoadRight(road, carDistance))) * 0.01f;

			UE_LOG(LogChaseProbe, Display,
				TEXT("CAR t=%.2f state=%s lead=%.1f side=%.1f v=%.0f want=%.0f go=%.0f lim=%s wantside=%.1f steer=%.2f thr=%.2f brk=%.2f up=%.2f touch=%d slot=%d head=%.1f yaw=%.1f vy=%.1f grip=%.2f name=%s"),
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
				bChase ? driver.GetGripShare() : 1.0f,
				*car->GetName());
		}
	}

	const TCHAR* GetProbeResponseName(ECollisionResponse response)
	{
		return response == ECR_Block ? TEXT("block") : (response == ECR_Overlap ? TEXT("overlap") : TEXT("ignore"));
	}

	// What a car's body is to the physics: mass, shapes, surface, and what its wheels stand on.
	void LogProbeBody(const AWheeledVehiclePawn& car)
	{
		const USkeletalMeshComponent* mesh = car.GetMesh();
		const FBodyInstance* body = mesh ? mesh->GetBodyInstance() : nullptr;
		if (!body)
		{
			return;
		}

		const FVector inertia = body->GetBodyInertiaTensor();
		const FVector centerOfMass = car.GetActorTransform().InverseTransformPosition(body->GetCOMPosition());
		const UPhysicalMaterial* surface = body->GetSimplePhysicalMaterial();
		UE_LOG(LogChaseProbe, Display,
			TEXT("BODY %s class=%s mass=%.0f inertia=(%.3g,%.3g,%.3g) com=(%.0f,%.0f,%.0f) damping=(%.2f,%.2f) ccd=%d bodies=%d type=%d vsVehicle=%s vsVisibility=%s vsDynamic=%s surface=%s friction=%.2f restitution=%.2f"),
			*car.GetName(), *car.GetClass()->GetName(), body->GetBodyMass(), inertia.X, inertia.Y, inertia.Z,
			centerOfMass.X, centerOfMass.Y, centerOfMass.Z, body->LinearDamping, body->AngularDamping, body->bUseCCD ? 1 : 0,
			mesh->Bodies.Num(), static_cast<int32>(mesh->GetCollisionObjectType()),
			GetProbeResponseName(mesh->GetCollisionResponseToChannel(ECC_Vehicle)),
			GetProbeResponseName(mesh->GetCollisionResponseToChannel(ECC_Visibility)),
			GetProbeResponseName(mesh->GetCollisionResponseToChannel(ECC_WorldDynamic)),
			surface ? *surface->GetName() : TEXT("none"), surface ? surface->Friction : 0.0f, surface ? surface->Restitution : 0.0f);

		FHitResult ground;
		const FCollisionQueryParams groundParams(SCENE_QUERY_STAT(ChaseProbeGround), false, &car);
		const FVector worldCenter = body->GetCOMPosition();
		if (car.GetWorld()->LineTraceSingleByChannel(ground, worldCenter, worldCenter - FVector(0.0, 0.0, 500.0), ECC_WorldStatic, groundParams))
		{
			UE_LOG(LogChaseProbe, Display, TEXT("BODY   centre of mass %.0f cm above the ground, origin %.0f cm, speed %.0f km/h"),
				ground.Distance, car.GetActorLocation().Z - ground.ImpactPoint.Z, car.GetVelocity().Size() * 0.036);
		}

		if (const UPhysicsAsset* asset = mesh->GetPhysicsAsset())
		{
			for (const USkeletalBodySetup* setup : asset->SkeletalBodySetups)
			{
				if (!setup)
				{
					continue;
				}

				for (const FKBoxElem& box : setup->AggGeom.BoxElems)
				{
					UE_LOG(LogChaseProbe, Display, TEXT("BODY   %s box size=(%.0f,%.0f,%.0f) at=(%.0f,%.0f,%.0f) turned=(%.0f,%.0f,%.0f)"),
						*setup->BoneName.ToString(), box.X, box.Y, box.Z, box.Center.X, box.Center.Y, box.Center.Z,
						box.Rotation.Pitch, box.Rotation.Yaw, box.Rotation.Roll);
				}

				for (const FKSphylElem& capsule : setup->AggGeom.SphylElems)
				{
					UE_LOG(LogChaseProbe, Display, TEXT("BODY   %s capsule radius=%.0f length=%.0f at=(%.0f,%.0f,%.0f) turned=(%.0f,%.0f,%.0f)"),
						*setup->BoneName.ToString(), capsule.Radius, capsule.Length, capsule.Center.X, capsule.Center.Y, capsule.Center.Z,
						capsule.Rotation.Pitch, capsule.Rotation.Yaw, capsule.Rotation.Roll);
				}

				for (const FKSphereElem& sphere : setup->AggGeom.SphereElems)
				{
					UE_LOG(LogChaseProbe, Display, TEXT("BODY   %s sphere radius=%.0f at=(%.0f,%.0f,%.0f)"),
						*setup->BoneName.ToString(), sphere.Radius, sphere.Center.X, sphere.Center.Y, sphere.Center.Z);
				}

				for (const FKConvexElem& convex : setup->AggGeom.ConvexElems)
				{
					const FVector size = convex.ElemBox.GetSize();
					const FVector center = convex.GetTransform().TransformPosition(convex.ElemBox.GetCenter());
					UE_LOG(LogChaseProbe, Display, TEXT("BODY   %s convex size=(%.0f,%.0f,%.0f) at=(%.0f,%.0f,%.0f) points=%d"),
						*setup->BoneName.ToString(), size.X, size.Y, size.Z, center.X, center.Y, center.Z, convex.VertexData.Num());

					FString points;
					for (const FVector& vertex : convex.VertexData)
					{
						const FVector point = convex.GetTransform().TransformPosition(vertex);
						points += FString::Printf(TEXT(" (%.0f,%.0f,%.0f)"), point.X, point.Y, point.Z);
					}

					UE_LOG(LogChaseProbe, Display, TEXT("BODY   points:%s"), *points);
				}
			}
		}

		if (const auto* arcade = car.FindComponentByClass<UGArcadeVehicleComponent>())
		{
			const UGArcadeVehicleTuning& tuning = arcade->GetTuningData();
			UE_LOG(LogChaseProbe, Display, TEXT("BODY   arcade wheels: trace=%s channel=%d travel=%.2f inertiaScale=(%.2f,%.2f,%.2f)"),
				tuning.Suspension.TraceType == EGArcadeSuspensionTrace::Sphere ? TEXT("sphere") : TEXT("line"),
				static_cast<int32>(tuning.Suspension.TraceChannel.GetValue()), tuning.Suspension.Travel,
				tuning.Chassis.InertiaTensorScale.X, tuning.Chassis.InertiaTensorScale.Y, tuning.Chassis.InertiaTensorScale.Z);
		}
		else if (const auto* wheeled = Cast<UChaosWheeledVehicleMovementComponent>(car.GetVehicleMovementComponent()))
		{
			const UChaosVehicleWheel* wheel = wheeled->Wheels.IsEmpty() ? nullptr : wheeled->Wheels[0].Get();
			UE_LOG(LogChaseProbe, Display,
				TEXT("BODY   chaos wheels: count=%d radius=%.0f sweep=%d raise=%.0f drop=%.0f tracesVehicle=%s tracesDynamic=%s inertiaScale=(%.2f,%.2f,%.2f)"),
				wheeled->Wheels.Num(), wheel ? wheel->WheelRadius : 0.0f, wheel ? static_cast<int32>(wheel->SweepShape) : -1,
				wheel ? wheel->SuspensionMaxRaise : 0.0f, wheel ? wheel->SuspensionMaxDrop : 0.0f,
				GetProbeResponseName(wheeled->WheelTraceCollisionResponses.GetResponse(ECC_Vehicle)),
				GetProbeResponseName(wheeled->WheelTraceCollisionResponses.GetResponse(ECC_WorldDynamic)),
				wheeled->InertiaTensorScale.X, wheeled->InertiaTensorScale.Y, wheeled->InertiaTensorScale.Z);
		}
	}

	// A line for every car whose speed or spin has just changed more than driving alone explains: what changed, in the car's
	// own frame (forward, right, up; roll, pitch, yaw), and where the nearest other car is and how fast it closes.
	void FGChaseProbe::LogJolts(UWorld& liveWorld)
	{
		TArray<const AWheeledVehiclePawn*, TInlineAllocator<32>> cars;
		for (TActorIterator<AWheeledVehiclePawn> carIterator(&liveWorld); carIterator; ++carIterator)
		{
			if (carIterator->GetMesh())
			{
				cars.Add(*carIterator);
			}
		}

		for (const AWheeledVehiclePawn* car : cars)
		{
			const FVector velocity = car->GetMesh()->GetPhysicsLinearVelocity();
			const FVector spin = car->GetMesh()->GetPhysicsAngularVelocityInDegrees();
			const FGChaseProbeMotion* known = motions.Find(car);
			const FVector speedChange = known ? velocity - known->velocity : FVector::ZeroVector;
			const FVector spinChange = known ? spin - known->spin : FVector::ZeroVector;
			motions.Add(car, { velocity, spin });
			if (speedChange.Size() < probeJoltSpeed && spinChange.Size() < probeJoltSpin)
			{
				continue;
			}

			const AWheeledVehiclePawn* nearest = nullptr;
			for (const AWheeledVehiclePawn* other : cars)
			{
				if (other != car && (!nearest || FVector::DistSquared(other->GetActorLocation(), car->GetActorLocation())
					< FVector::DistSquared(nearest->GetActorLocation(), car->GetActorLocation())))
				{
					nearest = other;
				}
			}

			const FTransform frame = car->GetActorTransform();
			const FVector localSpeedChange = frame.InverseTransformVectorNoScale(speedChange);
			const FVector localSpinChange = frame.InverseTransformVectorNoScale(spinChange);
			const FVector toNearest = nearest ? frame.InverseTransformPositionNoScale(nearest->GetActorLocation()) : FVector::ZeroVector;
			const FVector closing = nearest
				? frame.InverseTransformVectorNoScale(nearest->GetMesh()->GetPhysicsLinearVelocity() - velocity) : FVector::ZeroVector;
			UE_LOG(LogChaseProbe, Display,
				TEXT("JOLT t=%.3f dv=(%.0f,%.0f,%.0f) dw=(%.0f,%.0f,%.0f) v=%.0f tilt=%.1f near=(%.0f,%.0f,%.0f) relv=(%.0f,%.0f) other=%s name=%s"),
				time, localSpeedChange.X, localSpeedChange.Y, localSpeedChange.Z, localSpinChange.X, localSpinChange.Y, localSpinChange.Z,
				velocity.Size2D() * probeSpeedToKmh, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(car->GetActorUpVector().Z), -1.0f, 1.0f))),
				toNearest.X, toNearest.Y, toNearest.Z, closing.X, closing.Y,
				nearest ? *nearest->GetName() : TEXT("none"), *car->GetName());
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

		if (bKeepRacing)
		{
			if (AGGameState* gameState = liveWorld->GetGameState<AGGameState>())
			{
				gameState->RaceFinished = false;
			}

			if (const UGVehicleModuleComponent* modules = player->GetModuleComponent())
			{
				for (UGVehicleModule* module : modules->GetModules())
				{
					if (module && !module->IsFull())
					{
						module->ApplyRepairInShop();
					}
				}
			}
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

		if ((bSpawnWave || busCount > 0) && previousTime < probeSpawnDelay && time >= probeSpawnDelay)
		{
			if (TActorIterator<AGEnemySpawner> spawnerIterator(liveWorld); spawnerIterator)
			{
				if (bSpawnWave)
				{
					spawnerIterator->SpawnWave(0);
				}

				if (busCount > 0)
				{
					spawnerIterator->SpawnBuses(busCount);
				}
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
		float targetSpeed = (speeds[speedIndex] + surge * FMath::Sin(time * UE_TWO_PI / probeSurgePeriod)) * probeKmhToSpeed;
		if (bend > 0.05f)
		{
			targetSpeed = FMath::Min(targetSpeed, FMath::Sqrt(cornerGrip * lookAhead / bend));
		}

		const float speedError = targetSpeed - speed;
		movement->SetSteeringInput(FMath::Clamp(headingError / probeFullSteerAngle, -1.0f, 1.0f));
		movement->SetThrottleInput(FMath::Clamp(speedError / probeThrottleFullError, 0.0f, 1.0f));
		movement->SetBrakeInput(FMath::Clamp((-speedError - probeBrakeDeadZone) / probeBrakeFullError, 0.0f, 1.0f));
		movement->SetHandbrakeInput(false);

		if (bLogContacts)
		{
			LogJolts(*liveWorld);
			if (!bBodiesLogged && time >= probeBodiesTime)
			{
				bBodiesLogged = true;
				LogProbeBody(*player);
				if (TActorIterator<AGNewCommoncar> enemyIterator(liveWorld); enemyIterator)
				{
					LogProbeBody(**enemyIterator);
				}
			}
		}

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
			else if (FParse::Value(*argument, TEXT("surge="), probe.surge))
			{
				probe.surge = FMath::Max(probe.surge, 0.0f);
			}
			else if (FParse::Value(*argument, TEXT("grip="), probe.cornerGrip))
			{
				probe.cornerGrip = FMath::Max(probe.cornerGrip, 100.0f);
			}
			else if (FParse::Value(*argument, TEXT("bus="), probe.busCount))
			{
				probe.busCount = FMath::Max(probe.busCount, 0);
			}
			else if (argument.Equals(TEXT("spawn"), ESearchCase::IgnoreCase))
			{
				probe.bSpawnWave = true;
			}
			else if (argument.Equals(TEXT("nofail"), ESearchCase::IgnoreCase))
			{
				probe.bKeepRacing = true;
			}
			else if (argument.Equals(TEXT("quit"), ESearchCase::IgnoreCase))
			{
				probe.bQuitWhenDone = true;
			}
			else if (argument.Equals(TEXT("contacts"), ESearchCase::IgnoreCase))
			{
				probe.bLogContacts = true;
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
		TEXT("Usage: wd.AI.ChaseProbe <km/h> [<km/h> ...] [time=<seconds>] [weave=<metres>] [surge=<km/h>] [grip=<cm/s2>] [spawn] [bus=<count>] [nofail] [contacts] [quit]. No speeds: stop."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunChaseProbe));
}

#endif
