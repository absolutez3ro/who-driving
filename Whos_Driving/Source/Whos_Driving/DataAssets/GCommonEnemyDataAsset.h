// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AI/Chase/GChaseTypes.h"
#include "GEnemyAim.h"
#include "GCommonEnemyDataAsset.generated.h"

UCLASS()
class WHOS_DRIVING_API UGCommonEnemyDataAsset : public UDataAsset
{
	GENERATED_BODY()
public:
	// Seconds between two shots: FireRate, or one second when FireRate is not set.
	float GetShotInterval() const;

	// Default aim weight for a module category.
	float GetTargetWeight(EGEnemyShotTarget target) const;

	FGEnemyAimRule ModuleAim(FName id, EGEnemyShotTarget group) const;
	FGEnemyAimRule PlayerAim(int32 seat) const;

	// True when a target at that place is close enough to shoot at from the other one.
	bool IsInHitRange(const FVector& from, const FVector& target) const;

	// Which driving logic this enemy runs. Legacy is the old spline follower set up under "movement".
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driving")
	EGEnemyDriver Driver = EGEnemyDriver::Chase;

	// How this enemy keeps pace with the player car and attacks it.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driving", meta = (EditCondition = "Driver == EGEnemyDriver::Chase"))
	FGChaseProfile Chase;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "movement")
	float lookAheadDistance = 800.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "movement")
	float lookAheadTime = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "movement")
	float maxSpeed = 1500.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "movement")
	float maxSteerAngle = 35.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "movement")
	float steerInterpSpeed = 15.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "movement")
	float cornerSlowdown = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "movement")
	float stopDistance = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "movement")
	bool followPlayer = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "movement")
	float playerSpeedThershhold = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "movement")
	float allowedDistanceFromPlayer;
	// How far the enemy shoots, cm.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "combat")
	float hitRange = 50000.0f;
	// Seconds between two shots.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "combat")
	float FireRate;
	// Probability of aiming precisely. Even an inaccurate ray may hit a different exposed part.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Aim", meta = (ClampMin = "0", ClampMax = "1", DisplayName = "Precise Shot Chance"))
	float HitChance;

	// Half angle for shots that are not precise.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Aim", meta = (ClampMin = "0", ClampMax = "90", Units = "deg"))
	float SpreadDegrees = 7.0f;

	// Centre is always tested first. Extra probes are fractions of the local box half extents.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Aim")
	TArray<FVector> ExtraAimPoints = { FVector(0, 0, 0.75), FVector(0, 0, -0.75) };

	// Replaces the category weight for a particular combat box module ID.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Aim")
	TMap<FName, FGEnemyAimRule> ModuleAimOverrides;

	// Default rule for each living player, regardless of how many body hitboxes they have.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Aim")
	FGEnemyAimRule CrewAim;

	// Current seat index, or -1 on foot. Rules follow the seat when players swap.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Aim")
	TMap<int32, FGEnemyAimRule> SeatAimOverrides;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Aim", meta = (ClampMin = "0"))
	float OtherModuleWeight = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "combat")
	float MinDamage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "combat")
	float MaxDamage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "combat")
	float WheelWeight;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "combat")
	float DoorWeight;
	// Serialized for old assets only. An unassigned chassis hit is cover.
	UPROPERTY()
	float BaseHealthWeight;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "combat")
	float SteeringWeight;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "combat")
	float EngineWeight;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "combat")
	float ElectronicsWeight;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> HitSound;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> MissSound;
};
