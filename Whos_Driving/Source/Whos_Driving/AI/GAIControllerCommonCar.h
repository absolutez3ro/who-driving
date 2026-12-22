// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/AudioComponent.h"
#include "GGameState.h"
#include "Sound/SoundBase.h"
#include "GEnemyBaseDataAsset.h"
#include "AIController.h"
#include "AI/Chase/GChaseVehicleDriver.h"
#include "GAIControllerCommonCar.generated.h"

class AGNewCommoncar;
class AGPlayerCar;
class UGCommonEnemyDataAsset;
class USplineComponent;
class AAGSplineActor;
class UChaosVehicleMovementComponent;
class AWhos_DrivingCharacter;


UCLASS()
class WHOS_DRIVING_API AGAIControllerCommonCar : public AAIController
{
	GENERATED_BODY()

public:
	void BeginPlay() override;
	void Tick(float deltaSeconds) override;
	void OnPossess(APawn* InPawn) override;

	UFUNCTION(Server, Reliable)
	void Shoot();

	// True when the chase driver runs this car, false for the legacy spline follower.
	bool UsesChaseDriver() const;

	const FGChaseVehicleDriver& GetChaseDriver() const
	{
		return chaseDriver;
	}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGCommonEnemyDataAsset> commonCarDataCoop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGCommonEnemyDataAsset> commonCarDataSingle;
	TObjectPtr<UGCommonEnemyDataAsset> commonCarData;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGEnemyBaseDataAsset> commonDataCoop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGEnemyBaseDataAsset> commonDataSingle;
	TObjectPtr<UGEnemyBaseDataAsset> commonData;

	UPROPERTY(Transient)
	TObjectPtr<AAGSplineActor> splineOwnerRef;
	UPROPERTY(Transient)
	TObjectPtr<USplineComponent> splineComponent;

protected:
	// One shot at the player car or its crew, by the combat numbers of the data asset. False when this car is done shooting for good.
	bool FireShot();

	// Starts the wait for the next shot.
	virtual void StartShootDelay();

	// The chase profile this car drives with.
	virtual const FGChaseProfile& GetChaseProfile() const;

	// Keeps pace with the player car and rams it. DriveAlongSpline stays available as the legacy driver.
	FGChaseVehicleDriver chaseDriver;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> hitSound;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> missSound;

private:
	// The sound and directional tracer of a shot that hit or missed, seen by every player.
	void AnnounceShot(bool bHit, const AActor* targetActor);

	void StopCar();
	void DriveAlongSpline(float DeltaSeconds);
	void SetPlayerRef();
	bool TraceShot();
	float allowedDistanceFromPlayer;

	// Seconds between two shots.
	float fireRate = 1;
	float hitChance = 1;
	float minDamage = 1;
	float maxDamage = 1;
	TArray<float> weights;
	TArray<FName> moduleNames[6];
	FTimerHandle shootDelayHandle;
	UPROPERTY(Transient)
	TObjectPtr<AGPlayerCar> playerCarRef;

	// Seconds until the next search for the player car while there is none.
	float playerSearchDelay = 0.0f;
	TArray<TWeakObjectPtr<AWhos_DrivingCharacter>> playerCharacters;
	// Base distance ahead of the car to aim at (cm)
	float lookAheadDistance = 800.f;
	// Extra look-ahead per unit of speed (seconds). Faster = look further ahead
	float lookAheadTime = 0.4f;
	// Desired cruise speed (cm/s). 1500 = 54 km/h
	float maxSpeed = 1500.f;
	// Angle (deg) that maps to full steering lock
	float maxSteerAngle = 35.f;
	// How quickly steering input reaches its target (higher = snappier)
	float steerInterpSpeed = 15.f;
	// 0..1, how much to slow down at full steering lock
	float cornerSlowdown = 0.5f;
	// On an open spline, start stopping this far before the end (cm)
	float stopDistance = 500.f;
	float currentSteer = 0.f;
	float roadWidth = 5.0f;
	float catchUpModificator = 0.1f;
	float playerSpeedThershhold = 10.0f;
	bool followPlayer = false;

	bool bTutorialAttack = false;
	int32 tutorialShotsRemaining = 0;
	FName tutorialTargetModule = NAME_None;
	float tutorialDamage = 10.0f;
	float tutorialShotInterval = 1.5f;
	
	void StartTutorialAttack();
	void TutorialShoot();
};

