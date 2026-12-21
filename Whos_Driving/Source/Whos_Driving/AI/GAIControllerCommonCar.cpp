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
#include "CollisionQueryParams.h"
#include "Common/Whos_DrivingCharacter.h"
#include "Vehicle/Components/GVehicleCombatComponent.h"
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
		hitChance = commonCarData->HitChance;
		minDamage = commonCarData->MinDamage;
		maxDamage = commonCarData->MaxDamage;
		for (int32 target = 0; target < static_cast<int32>(EGEnemyShotTarget::Count); ++target)
		{
			weights.Add(commonCarData->GetTargetWeight(static_cast<EGEnemyShotTarget>(target)));
		}

		// Must match the module ids created in AGPlayerCar; door ids are also the BP_GPlayerCar component names.
		// The groups are in the order of EGEnemyShotTarget, as the weights are; base health has no modules.
		moduleNames[0].Add(FName(TEXT("Wheel_0")));
		moduleNames[0].Add(FName(TEXT("Wheel_1")));
		moduleNames[0].Add(FName(TEXT("Wheel_2")));
		moduleNames[0].Add(FName(TEXT("Wheel_3")));
		moduleNames[1].Add(FName(TEXT("partDoor0")));
		moduleNames[1].Add(FName(TEXT("partDoor1")));
		moduleNames[2].Add(FName(TEXT("Steering_Wheel")));
		moduleNames[3].Add(FName(TEXT("Engine")));
		moduleNames[4].Add(FName(TEXT("Electrician")));
		hitSound = commonCarData->HitSound;
		missSound = commonCarData->MissSound;
	}
	else 
	{
		UE_LOG(LogTemp, Error, TEXT("NO COMMON CAR DATA ASSET PROVIDED"));
	}
	SetPlayerRef();

	//if (AGNewCommoncar* enemy = Cast<AGNewCommoncar>(GetPawn()))
	//{
	//	if (enemy->bTutorialEnemy)
	//	{
	//		bTutorialAttack = true;
	//		tutorialShotsRemaining = enemy->tutorialShotCount;
	//		tutorialTargetModule = enemy->tutorialTargetModule;
	//		tutorialDamage = enemy->tutorialDamage;
	//		tutorialShotInterval = enemy->tutorialShotInterval;
	//		StartTutorialAttack();
	//	}
	//	else
	//	{
	//		StartShootDelay();
	//	}
	//}
	//StartShootDelay();
}

void AGAIControllerCommonCar::SetPlayerRef()
{
	AActor* foundCar = UGameplayStatics::GetActorOfClass(GetWorld(), AGPlayerCar::StaticClass());
	// 3. Cast to your specific type
	AGPlayerCar* carReference = Cast<AGPlayerCar>(foundCar);
	playerSearchDelay = 0.5f;

	if (carReference)
	{
		playerCarRef = carReference;
	}
	else
	{
		//UE_LOG(LogTemp, Error, TEXT("Found Actor: %s"), *carReference->GetName());
	}
	playerCharacters.Empty();
	TArray<AActor*> foundPlayers;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AWhos_DrivingCharacter::StaticClass(), foundPlayers);
	for (AActor* actor : foundPlayers)
	{
		if (AWhos_DrivingCharacter* character =
			Cast<AWhos_DrivingCharacter>(actor))
		{
			playerCharacters.Add(character);
		}
	}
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

bool AGAIControllerCommonCar::TraceShot()
{
	AWheeledVehiclePawn* Vehicle = Cast<AWheeledVehiclePawn>(GetPawn());
	const FVector vehicleLoc = Vehicle->GetActorLocation()+ FVector(0.f, 0.f, 100.f);
	const FVector playerLoc = playerCarRef->GetActorLocation()+ FVector(0.f, 0.f, 100.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PawnLOS), /*bTraceComplex*/ false);
	Params.AddIgnoredActor(Vehicle);
	Params.AddIgnoredActor(playerCarRef);
	FHitResult OutHit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(OutHit, vehicleLoc, playerLoc, ECC_Visibility, Params);
	if (bHit) 
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Yellow,
			FString::Printf(TEXT("Blocked by %s"), *GetNameSafe(OutHit.GetActor())));
	}
	return bHit;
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

	const FGVehicleModuleState doorState = playerCarRef->GetModuleDamageState(tutorialTargetModule);
	if (doorState.currentHP > 0.0f)
	{
		playerCarRef->DamageModule(tutorialTargetModule, tutorialDamage);
		AnnounceShot(true, playerCarRef);
	}
	tutorialShotsRemaining--;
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
	if (FireShot())
	{
		StartShootDelay();
	}
}

void AGAIControllerCommonCar::AnnounceShot(bool bHit, const AActor* targetActor)
{
	AGNewCommoncar* enemyCar = Cast<AGNewCommoncar>(GetPawn());
	if (!enemyCar || !IsValid(targetActor))
	{
		return;
	}

	FVector targetPoint;
	FVector targetExtent;
	targetActor->GetActorBounds(false, targetPoint, targetExtent);
	if (!bHit)
	{
		const FVector shotDirection = (targetPoint - enemyCar->GetShotMuzzleLocation()).GetSafeNormal();
		FVector missSide = FVector::CrossProduct(FVector::UpVector, shotDirection).GetSafeNormal();
		if (missSide.IsNearlyZero())
		{
			missSide = enemyCar->GetActorRightVector();
		}
		const float sideSign = FMath::RandBool() ? 1.0f : -1.0f;
		targetPoint += missSide * FMath::RandRange(120.0f, 280.0f) * sideSign;
		targetPoint.Z += FMath::RandRange(50.0f, 180.0f);
	}
	enemyCar->MulticastShotFired(targetPoint);

	if (bHit)
	{
		enemyCar->PlayShotSound(hitSound);
	}
	else
	{
		enemyCar->PlayMissSound(missSound);
	}
}

const FGChaseProfile& AGAIControllerCommonCar::GetChaseProfile() const
{
	static const FGChaseProfile defaultProfile;
	return commonCarData ? commonCarData->Chase : defaultProfile;
}

bool AGAIControllerCommonCar::FireShot()
{
	if (!IsValid(GetPawn()) || !commonCarData || chaseDriver.IsWrecked())
	{
		return false;
	}
	UE_LOG(LogTemp, Log, TEXT("Trying to shoot"));
	AGGameState* gs = GetWorld()->GetGameState<AGGameState>();
	if (!(gs))
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red, FString::Printf(TEXT("NO GS IN ENEMY AI")));
		return false;
	}
	if (gs->RaceFinished)
	{

		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red, FString::Printf(TEXT("SHOT ABORTED RACE FINISHED")));
		return false;
	}
	TArray<AActor*> availableTargets;

	if (IsValid(playerCarRef))
	{
		availableTargets.Add(playerCarRef);
	}

	for (int32 i = playerCharacters.Num() - 1; i >= 0; --i)
	{
		AWhos_DrivingCharacter* character = playerCharacters[i].Get();

		if (!IsValid(character))
		{
			playerCharacters.RemoveAt(i);
			continue;
		}

		availableTargets.Add(character);
	}

	TArray<AActor*> visibleTargets;

	const FVector enemyLocation = GetPawn()->GetActorLocation();

	for (AActor* target : availableTargets)
	{
		if (!IsValid(target))
		{
			continue;
		}

		if (!commonCarData->IsInHitRange(enemyLocation, target->GetActorLocation()))
		{
			continue;
		}
		visibleTargets.Add(target);
	}

	if (visibleTargets.Num() == 0)
	{
		UE_LOG(LogTemp, Log, TEXT("[Enemy] No visible player targets"));
		return true;
	}

	AActor* targetActor = visibleTargets[
		FMath::RandRange(0, visibleTargets.Num() - 1)
	];

	if (FMath::RandRange(0.0f, 1.0f) > hitChance)
	{
		UE_LOG(LogTemp, Log, TEXT("[Enemy] Missed"));
		AnnounceShot(false, targetActor);
		return true;
	}

	const float damage = FMath::RandRange(minDamage, maxDamage);

	if (AGPlayerCar* targetCar = Cast<AGPlayerCar>(targetActor))
	{
		const int32 baseHealthGroup = static_cast<int32>(EGEnemyShotTarget::BaseHealth);
		TArray<FName> shootableModuleNames[6];
		TArray<int32> shootableGroupIndices;

		for (int32 i = 0; i < 6; i++)
		{
			float overallHp = 0.f;

			for (int32 j = 0; j < moduleNames[i].Num(); j++)
			{
				const float moduleHp =
					targetCar->GetModuleDamageState(
						moduleNames[i][j]
					).currentHP;

				overallHp += moduleHp;

				if (moduleHp > 0.f)
				{
					shootableModuleNames[i].Add(moduleNames[i][j]);
				}
			}

			if (overallHp > 0.f)
			{
				shootableGroupIndices.Add(i);
			}
		}

		shootableGroupIndices.Add(baseHealthGroup);

		float totalWeight = 0.f;

		for (int32 groupIndex : shootableGroupIndices)
		{
			totalWeight += weights[groupIndex];
		}

		if (totalWeight <= 0.f)
		{
			return true;
		}

		const float randomWeight = FMath::RandRange(0.f, totalWeight);
		float accumulatedWeight = 0.f;
		int32 targetGroupIndex = -1;

		for (int32 groupIndex : shootableGroupIndices)
		{
			accumulatedWeight += weights[groupIndex];

			if (randomWeight <= accumulatedWeight)
			{
				targetGroupIndex = groupIndex;
				break;
			}
		}

		if (targetGroupIndex == baseHealthGroup)
		{
			//playerCarRef->TakeDamage(damage, FDamageEvent(), nullptr, this);
			UE_LOG(LogTemp, Log, TEXT("hit main hp %f"), damage);

		}
		else if (targetGroupIndex >= 0 &&
			shootableModuleNames[targetGroupIndex].Num() > 0)
		{
			const TArray<FName>& modules =
				shootableModuleNames[targetGroupIndex];

			const FName targetedModule = modules[
				FMath::RandRange(0, modules.Num() - 1)
			];

			targetCar->DamageModule(targetedModule, damage);

			UE_LOG(
				LogTemp,
				Log,
				TEXT("[Enemy] Hit module %s, damage: %f"),
				*targetedModule.ToString(),
				damage
			);
		}
	}

	else if (AWhos_DrivingCharacter* targetCharacter =
		Cast<AWhos_DrivingCharacter>(targetActor))
	{
		targetCharacter->GetCombatComponent()->ApplyDamage(damage, targetCharacter->GetController());
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Blue, TEXT("ENEMY SHOOTING AT PLAYER"));
		UE_LOG(
			LogTemp,
			Log,
			TEXT("Hit player character: %s, damage: %f"),
			*GetNameSafe(targetCharacter),
			damage
		);
	}

	AnnounceShot(true, targetActor);
	return true;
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
