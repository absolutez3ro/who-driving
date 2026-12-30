// Fill out your copyright notice in the Description page of Project Settings.

#include "GAIControllerCommonCar.h"
#include "GNewCommoncar.h"
#include "GCommonEnemyDataAsset.h"
#include "GPlayerCar.h"
#include "Engine/DamageEvents.h"
#include "Kismet/GameplayStatics.h"
#include "GGIWhosDriving.h"
#include "Components/SplineComponent.h"
#include "AI/AGSplineActor.h"
#include "ChaosVehicleMovementComponent.h"
#include "AI/GEnemyHitscan.h"
#include "HAL/IConsoleManager.h"
#include "DrawDebugHelpers.h"

namespace
{
	TAutoConsoleVariable<int32> enemyDriverVariable(
		TEXT("wd.AI.Driver"), -1,
		TEXT("Enemy driving logic on the server. -1: as set in the enemy data asset, 0: legacy spline follower, 1: chase."));

	TAutoConsoleVariable<bool> chaseDebugVariable(
		TEXT("wd.AI.ChaseDebug"), false,
		TEXT("Shows over every enemy car what its driver is doing. Visible on the server (PIE host) only."));

	// Cars further from the player car than this are not labelled.
	constexpr float debugLabelRange = 15000.0f;
	constexpr float debugLabelHeight = 210.0f;
	constexpr float centimetersPerSecondToKmh = 0.036f;

	// More than any enemy's health: what finishes off a wrecked car.
	constexpr float wreckDamage = 1.0e9f;

#if ENABLE_DRAW_DEBUG
	void DrawChaseDebug(const AWheeledVehiclePawn& car, const AGPlayerCar& player, const FGChaseVehicleDriver* chaseDriver)
	{
		if (!chaseDebugVariable.GetValueOnGameThread() || car.GetSquaredDistanceTo(&player) > FMath::Square(debugLabelRange))
		{
			return;
		}

		const float speedKmh = static_cast<float>(car.GetVelocity().Size2D()) * centimetersPerSecondToKmh;
		const FVector labelLocation = car.GetActorLocation() + FVector(0.0, 0.0, debugLabelHeight);
		if (!chaseDriver)
		{
			DrawDebugString(car.GetWorld(), labelLocation, FString::Printf(TEXT("Legacy  %.0f km/h"), speedKmh), nullptr, FColor::Yellow, 0.0f, true);
			return;
		}

		if (!chaseDriver->IsAwake())
		{
			DrawDebugString(car.GetWorld(), labelLocation, TEXT("Parked"), nullptr, FColor::Silver, 0.0f, true);
			return;
		}

		if (chaseDriver->IsWrecked())
		{
			DrawDebugString(car.GetWorld(), labelLocation, TEXT("Wrecked"), nullptr, FColor::Magenta, 0.0f, true);
			return;
		}

		// A car that another brain decides for is marked by its turn beside the player car alone.
		const EGChaseState state = chaseDriver->GetState();
		const bool bRams = !chaseDriver->HasCustomBrain();
		const bool bHitting = bRams && (state == EGChaseState::AttackSlam || state == EGChaseState::AttackShunt || state == EGChaseState::BrakeCheck);
		const bool bLiningUp = bRams
			? state == EGChaseState::Flank || state == EGChaseState::LineUpShunt || state == EGChaseState::Block
			: chaseDriver->GetBrain().IsOnTurn();
		const FColor color = bHitting ? FColor::Red : (bLiningUp ? FColor::Orange : FColor::Cyan);
		const FGChaseSituation& situation = chaseDriver->GetSituation();
		const TCHAR* turn = situation.flankSide > 0.0f ? TEXT("  [turn: right side]") : (situation.flankSide < 0.0f ? TEXT("  [turn: left side]") : TEXT(""));
		const FString label = FString::Printf(TEXT("%s  %.0f km/h (wants %.0f%s%s)\nlead %.1f m  side %.1f m  %s column, row %d%s%s"),
			*chaseDriver->GetBrain().GetStateName(),
			speedKmh,
			chaseDriver->GetTargetSpeed() * centimetersPerSecondToKmh,
			chaseDriver->GetSpeedLimit() != EGChaseSpeedLimit::None ? TEXT(", ") : TEXT(""),
			LexToString(chaseDriver->GetSpeedLimit()),
			situation.lead * 0.01f,
			(situation.ownOffset - situation.playerOffset) * 0.01f,
			situation.formationLane >= 0 ? TEXT("right") : TEXT("left"),
			situation.formationRow + 1,
			turn,
			situation.bHasAttackSlot ? TEXT("  [attack slot]") : TEXT(""));

		DrawDebugString(car.GetWorld(), labelLocation, label, nullptr, color, 0.0f, true);
		DrawDebugLine(car.GetWorld(), car.GetActorLocation(), chaseDriver->GetAimPoint(), color, false, -1.0f, 0, 6.0f);
		DrawDebugSphere(car.GetWorld(), chaseDriver->GetAimPoint(), 40.0f, 8, color, false, -1.0f, 0, 4.0f);
	}
#endif
}

void AGAIControllerCommonCar::BeginPlay()
{
	Super::BeginPlay();

	splineOwnerRef = Cast<AAGSplineActor>(UGameplayStatics::GetActorOfClass(GetWorld(), AAGSplineActor::StaticClass()));
	if (splineOwnerRef)
	{
		UE_LOG(LogTemp, Log, TEXT("YES ROAD SPLINE ON MAP"));
		splineComponent = splineOwnerRef->FindComponentByClass<USplineComponent>();
		if (!splineComponent) {
			UE_LOG(LogTemp, Error, TEXT("NO SPLINE FOUND IN ROAD SPLINE"));
		}
		else {
			UE_LOG(LogTemp, Log, TEXT("SPLINE FOUND IN ROAD SPLINE"));
		}
	}else
	{
		UE_LOG(LogTemp, Error, TEXT("NO ROAD SPLINE ON MAP"));
	}
	// It is more memory efficient to copy them, surprisingly.
	TObjectPtr<UGGIWhosDriving> GI = GetWorld()->GetGameInstance<UGGIWhosDriving>();
	commonCarData = commonCarDataCoop;
	commonData = commonDataCoop;
	if (GI)
	{
		if (GI->singlePlayer)
		{
			commonCarData = commonCarDataSingle;
			commonData = commonDataSingle;
			UE_LOG(LogTemp, Error, TEXT("SWITCHING TO SINGLEPLAYER DA in ai controller"));
		}
	}
	if (commonCarData)
		{
		//movement
		followPlayer = commonCarData->followPlayer;
		lookAheadDistance = commonCarData->lookAheadDistance;
		lookAheadTime = commonCarData->lookAheadTime;
		maxSpeed = commonCarData->maxSpeed;
		maxSteerAngle = commonCarData->maxSteerAngle;
		steerInterpSpeed = commonCarData->steerInterpSpeed;
		cornerSlowdown = commonCarData->cornerSlowdown;
		stopDistance = commonCarData->stopDistance;
		if (commonData)
		{
			roadWidth = commonData->roadWidth;
		}
		playerSpeedThershhold = commonCarData->playerSpeedThershhold;
		allowedDistanceFromPlayer = commonCarData->allowedDistanceFromPlayer;
		//combat
		fireRate = commonCarData->GetShotInterval();
	}
	else 
	{
		UE_LOG(LogTemp, Error, TEXT("NO COMMON CAR DATA ASSET PROVIDED"));
	}
	SetPlayerRef();
}

void AGAIControllerCommonCar::SetPlayerRef()
{
	playerCarRef = Cast<AGPlayerCar>(UGameplayStatics::GetActorOfClass(GetWorld(), AGPlayerCar::StaticClass()));
	playerSearchDelay = 0.5f;
}

void AGAIControllerCommonCar::Tick(float deltaSeconds)
{
	Super::Tick(deltaSeconds);
	if (bTutorialAttack)
	{
		return;
	}
	AWheeledVehiclePawn* car = Cast<AWheeledVehiclePawn>(GetPawn());
	if (!HasAuthority() || !car || !car->GetVehicleMovementComponent())
	{
		return;
	}

	if (!IsValid(playerCarRef))
	{
		playerSearchDelay -= deltaSeconds;
		if (playerSearchDelay <= 0.0f)
		{
			SetPlayerRef();
		}
	}

	if (!IsValid(playerCarRef) || !IsValid(splineComponent) || splineComponent->GetSplineLength() < 1.0f)
	{
		chaseDriver.Reset();
		StopCar();
		return;
	}

	if (!UsesChaseDriver())
	{
		chaseDriver.Reset();
		DriveAlongSpline(deltaSeconds);
#if ENABLE_DRAW_DEBUG
		DrawChaseDebug(*car, *playerCarRef, nullptr);
#endif
		return;
	}

	const AGGameState* gameState = GetWorld()->GetGameState<AGGameState>();
	if (gameState && gameState->RaceFinished)
	{
		chaseDriver.Reset();
		StopCar();
		return;
	}

	const FGChaseProfile& profile = GetChaseProfile();
	AGNewCommoncar* enemyCar = Cast<AGNewCommoncar>(car);

	chaseDriver.Drive(*car, *playerCarRef, *splineComponent, profile, enemyCar ? enemyCar->GetHealthShare() : 1.0f, deltaSeconds);
#if ENABLE_DRAW_DEBUG
	DrawChaseDebug(*car, *playerCarRef, &chaseDriver);
#endif

	// A wreck tumbles for a moment and then dies the way a shot car does, scrap for the players included.
	if (chaseDriver.IsWrecked() && chaseDriver.GetWreckTime() >= profile.WreckTime)
	{
		if (enemyCar)
		{
			enemyCar->TakeDamage(wreckDamage, FDamageEvent(), nullptr, nullptr);
		}
		else
		{
			car->Destroy();
		}
	}
}

bool AGAIControllerCommonCar::UsesChaseDriver() const
{
	const int32 forcedDriver = enemyDriverVariable.GetValueOnGameThread();
	if (forcedDriver >= 0)
	{
		return forcedDriver != 0;
	}

	return !commonCarData || commonCarData->Driver == EGEnemyDriver::Chase;
}

void AGAIControllerCommonCar::StopCar()
{
	const AWheeledVehiclePawn* car = Cast<AWheeledVehiclePawn>(GetPawn());
	UChaosVehicleMovementComponent* movement = car ? car->GetVehicleMovementComponent() : nullptr;
	if (movement)
	{
		movement->SetThrottleInput(0.0f);
		movement->SetBrakeInput(0.0f);
		movement->SetSteeringInput(0.0f);
		movement->SetHandbrakeInput(true);
	}
}

void AGAIControllerCommonCar::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	SetPlayerRef();
	AGNewCommoncar* Enemy = Cast<AGNewCommoncar>(InPawn);

	if (!Enemy)
	{
		return;
	}
	if (!Enemy->bTutorialEnemy)
	{
		StartShootDelay();
		return;
	}

	bTutorialAttack = true;

	tutorialShotsRemaining = Enemy->tutorialShotCount;
	tutorialTargetModule = Enemy->tutorialTargetModule;
	tutorialDamage = Enemy->tutorialDamage;
	tutorialShotInterval = Enemy->tutorialShotInterval;

	UE_LOG(LogTemp, Warning,
		TEXT("Tutorial attack initialized. Shots: %d, Module: %s"),
		tutorialShotsRemaining,
		*tutorialTargetModule.ToString());

	StartTutorialAttack();
}

void AGAIControllerCommonCar::StartTutorialAttack()
{
	if (!bTutorialAttack || tutorialShotsRemaining <= 0)
	{
		return;
	}

	GetWorldTimerManager().SetTimer(shootDelayHandle, this, &AGAIControllerCommonCar::TutorialShoot, tutorialShotInterval, false);
}

void AGAIControllerCommonCar::TutorialShoot()
{
	AGNewCommoncar* enemyCar = Cast<AGNewCommoncar>(GetPawn());
	if (!enemyCar)
	{
		return;
	}

	if (!bTutorialAttack || tutorialShotsRemaining <= 0)
	{
		return;
	}

	if (!IsValid(playerCarRef))
	{
		SetPlayerRef();

		if (!IsValid(playerCarRef))
		{
			UE_LOG(LogTemp, Error,
				TEXT("TutorialShoot: Player car is invalid"));

			StartTutorialAttack();
			return;
		}
	}

	if (!commonCarData || tutorialTargetModule.IsNone() ||
		playerCarRef->GetModuleDamageState(tutorialTargetModule).currentHP <= 0.0f)
	{
		return;
	}
	if (FGEnemyHitscan::Fire(*enemyCar, *playerCarRef, *commonCarData, tutorialTargetModule, tutorialDamage))
	{
		--tutorialShotsRemaining;
	}
	if (tutorialShotsRemaining > 0)
	{
		StartTutorialAttack();
	}
}

void AGAIControllerCommonCar::StartShootDelay()
{
	UE_LOG(LogTemp, Log, TEXT("shot timer started"));
	GetWorldTimerManager().SetTimer(shootDelayHandle, this, &AGAIControllerCommonCar::Shoot, fireRate, false);
}

void AGAIControllerCommonCar::Shoot_Implementation()
{
	if (CanContinueShooting())
	{
		FireShot();
		StartShootDelay();
	}
}

const FGChaseProfile& AGAIControllerCommonCar::GetChaseProfile() const
{
	static const FGChaseProfile defaultProfile;
	return commonCarData ? commonCarData->Chase : defaultProfile;
}

bool AGAIControllerCommonCar::CanContinueShooting() const
{
	const AGGameState* state = GetWorld()->GetGameState<AGGameState>();
	return IsValid(GetPawn()) && commonCarData && !chaseDriver.IsWrecked() && state && !state->RaceFinished;
}

bool AGAIControllerCommonCar::FireShot()
{
	AGNewCommoncar* enemy = Cast<AGNewCommoncar>(GetPawn());
	return IsValid(enemy) && IsValid(playerCarRef) && commonCarData &&
		FGEnemyHitscan::Fire(*enemy, *playerCarRef, *commonCarData);
}

void AGAIControllerCommonCar::DriveAlongSpline(float DeltaSeconds)
{
	AWheeledVehiclePawn* Vehicle = Cast<AWheeledVehiclePawn>(GetPawn());
	if (!Vehicle || !splineComponent)
	{
		UE_LOG(LogTemp, Log, TEXT("NO VEHICLE OR SPLINE"));
		return;
	}

	UChaosVehicleMovementComponent* Movement = Vehicle->GetVehicleMovementComponent();

	if (!Movement)
	{
		UE_LOG(LogTemp, Error, TEXT("NO Movement component"));
		return;
	}
	UChaosVehicleMovementComponent* playerMovement = playerCarRef->GetVehicleMovementComponent();

	if (!playerMovement)
	{
		UE_LOG(LogTemp, Error, TEXT("NO player Movement component"));
		return;
	}
	const FVector vehicleLoc = Vehicle->GetActorLocation();
	const float   SplineLength = splineComponent->GetSplineLength();
	const bool    bLoop = splineComponent->IsClosedLoop();
	const float   Speed = Movement->GetForwardSpeed(); // cm/s, negative when reversing

	//0. are we off the road?
	FVector ClosestPoint = splineComponent->FindLocationClosestToWorldLocation(vehicleLoc, ESplineCoordinateSpace::World);
	float DistanceToSpline = FVector::Dist(vehicleLoc, ClosestPoint);
	bool offTheRoad = DistanceToSpline > roadWidth;

	// 1. Where are we on the spline?
	float inputKey = splineComponent->FindInputKeyClosestToWorldLocation(vehicleLoc);
	const float currentDist = splineComponent->GetDistanceAlongSplineAtSplineInputKey(inputKey);

	bool endOfPath = !bLoop && currentDist >= SplineLength - stopDistance;
	const FVector playerLoc = playerCarRef->GetActorLocation();
	// Where player on the spline?
	inputKey = splineComponent->FindInputKeyClosestToWorldLocation(playerLoc);
	const float playerDist = splineComponent->GetDistanceAlongSplineAtSplineInputKey(inputKey);
	const float playerSpeed = playerMovement->GetForwardSpeed();
	bool aheadOfStoppedPlayer = (currentDist - playerDist > 0.0f) && (playerMovement->GetForwardSpeed() <= playerSpeedThershhold);
	bool TooFarAhead = (currentDist - playerDist > allowedDistanceFromPlayer);
	// 2. End of an open path: or ahead of a stopped player - stop
	if (endOfPath || ((aheadOfStoppedPlayer || TooFarAhead) && followPlayer))
	{
		Movement->SetThrottleInput(0.f);
		Movement->SetSteeringInput(0.f);
		Movement->SetBrakeInput(1.f);
		Movement->SetHandbrakeInput(Speed < 50.f); // hold it once nearly stopped
		UE_LOG(LogTemp, Error, TEXT("CAR STOPPED"));
		return;
	}
	Movement->SetHandbrakeInput(false);

	
	FVector selfForward = Vehicle->GetActorForwardVector();
	selfForward = FVector::VectorPlaneProject(selfForward, FVector::UpVector).GetSafeNormal();
	FVector desiredDirection;
	float TargetDist = currentDist + lookAheadDistance + FMath::Max(Speed, 0.f) * lookAheadTime;
	if (offTheRoad) {
		FVector returnTo = splineComponent->GetLocationAtDistanceAlongSpline(TargetDist, ESplineCoordinateSpace::World);
		FVector toSpline = returnTo - vehicleLoc;
		desiredDirection = FVector::VectorPlaneProject(toSpline, FVector::UpVector).GetSafeNormal();
		toSpline = toSpline.GetSafeNormal();
	}
	else
	{
		// 3. Pick a target point ahead of us (further ahead at higher speed)
		TargetDist = bLoop ? FMath::Fmod(TargetDist, SplineLength)
			: FMath::Min(TargetDist, SplineLength);
		FVector splineForward = splineComponent->GetDirectionAtDistanceAlongSpline(TargetDist, ESplineCoordinateSpace::World);
		desiredDirection = FVector::VectorPlaneProject(splineForward, FVector::UpVector).GetSafeNormal();

	}
	
	const float Dot = FMath::Clamp(FVector::DotProduct(selfForward, desiredDirection),	-1.f,1.f);
	const float CrossZ = FVector::CrossProduct(selfForward, desiredDirection).Z;
	const float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(CrossZ, Dot));
	
	const float DesiredSteer = FMath::Clamp(AngleDeg/ maxSteerAngle, -1.0f, 1.0f);

	currentSteer = FMath::FInterpTo(currentSteer, DesiredSteer, DeltaSeconds, steerInterpSpeed);
	//UE_LOG(LogTemp, Log, TEXT("GetSteeringInput %f"), Movement->GetSteeringInput());
	Movement->SetSteeringInput(DesiredSteer);
	//if chosing a speed to match
	float targetSpeed = 0;
	if (playerSpeed <= 0 || !followPlayer) {
		targetSpeed = maxSpeed;
	}else
	{
		targetSpeed = FMath::Min(playerSpeed, maxSpeed);
		targetSpeed = FMath::Max(playerSpeed, 0.0f);

	}
	// 5. speed control
	const float DesiredSpeed = targetSpeed * (1.f - cornerSlowdown * FMath::Abs(currentSteer));
	const float SpeedError = DesiredSpeed - Speed;
	//UE_LOG(LogTemp, Error, TEXT("catchUp %f"), catchUp);
	//UE_LOG(LogTemp, Error, TEXT("SpeedError %f"), SpeedError);
	//UE_LOG(LogTemp, Error, TEXT("playerMovement->GetForwardSpeed() %f"), playerMovement->GetForwardSpeed());
	if (SpeedError >= 0.f)
	{
		Movement->SetThrottleInput(FMath::Clamp(SpeedError, 0.f, 1.f));
		Movement->SetBrakeInput(0.f);
	}
	else
	{
		Movement->SetThrottleInput(0.f);
		Movement->SetBrakeInput(FMath::Clamp(-SpeedError, 0.f, 1.f));
	}
}
