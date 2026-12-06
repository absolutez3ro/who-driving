// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Actor.h"
#include "Components/SplineComponent.h"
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

	TObjectPtr<AAGSplineActor> splineOwnerRef;
	TObjectPtr<USplineComponent> splineComponent;
	UPROPERTY(EditAnywhere, Category = "Spawner")
	TSubclassOf<AGNewCommoncar> enemyCarClass;
	void BeginPlay() override;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGSpawnerDataAsset> spawnerData;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGEnemyBaseDataAsset> commonCarData;
	UFUNCTION(Server,Reliable)
	void SpawnWave(int32 waveIndex);
private:
	void SpawnEnemy(int32 ind, int32 total);
	TArray<int32> waves;
	float spawnDistance = 500.0f;
	float roadWidth;
	FTransform FindTransformToSpawn(int32 ind, int32 total);
	AGPlayerCar* playerCarRef;
	//UPROPERTY(ReplicatedUsing = VALUE)
	TArray<TObjectPtr<AGNewCommoncar>> currentWave;
	//OnWave
	void GetPlayerCarRef();
};
