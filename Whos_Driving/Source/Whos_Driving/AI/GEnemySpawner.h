// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Actor.h"
#include "Components/SplineComponent.h"
#include "Net/UnrealNetwork.h"
#include "GNewCommoncar.h"
#include "GEnemyBaseDataAsset.h"
#include "GSpawnerDataAsset.h"
#include "GPlayerCar.h"
#include "AI/AGSplineActor.h"
#include "GEnemySpawner.generated.h"

UCLASS()
class WHOS_DRIVING_API AGEnemySpawner : public AActor
{
	GENERATED_BODY()
	
public:
	void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	TObjectPtr<AAGSplineActor> splineOwnerRef;
	TObjectPtr<USplineComponent> splineComponent;
	UPROPERTY(EditAnywhere, Category = "Spawner")
	TSubclassOf<AGNewCommoncar> enemyCarClass;

	// BUS-IK. Spawned by "busWaves" of the spawner data asset and by the console command wd.AI.SpawnBus.
	UPROPERTY(EditAnywhere, Category = "Spawner")
	TSubclassOf<AGNewCommoncar> busCarClass;

	// Development, server only: puts that many BUS-IK on the road behind the player car at once. They belong to no wave.
	void BeginPlay() override;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGSpawnerDataAsset> spawnerDataCoop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGSpawnerDataAsset> spawnerDataSingle;
	TObjectPtr<UGSpawnerDataAsset> spawnerData;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGEnemyBaseDataAsset> commonCarDataCoop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGEnemyBaseDataAsset> commonCarDataSingle;
	TObjectPtr<UGEnemyBaseDataAsset> commonCarData;
	UFUNCTION(Server,Reliable)
	void SpawnWave(int32 waveIndex);
	UFUNCTION(Server, Reliable)
	void HandleEnemyDamaged(float damageAmount, int32 waveNumber);
	UPROPERTY(Replicated)
	TArray<float> collectiveHp;
	UPROPERTY(Replicated)
	TArray<float> maxCollectiveHp;
	UPROPERTY(Replicated)
	int32 wavesKilled;
	UPROPERTY(Replicated)
	int32 lastCheckpoint;
private:
	// waveIndex INDEX_NONE: the car belongs to no wave.
	void SpawnEnemy(TSubclassOf<AGNewCommoncar> carClass, int32 ind, int32 total, int32 waveIndex);
	TArray<int32> waves;
	float spawnDistance = 500.0f;
	float roadWidth;
	FTransform FindTransformToSpawn(int32 ind, int32 total);
	AGPlayerCar* playerCarRef;
	//OnWave
	void GetPlayerCarRef();
	int32 commonCarPrice = 1;
	int32 busPrice = 2;
	TArray<FSpawnPresenceRow> presenceTable;
};
