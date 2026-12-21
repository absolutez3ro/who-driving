// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Net/UnrealNetwork.h"
#include "GSpawnerDataAsset.h"
#include "GameFramework/Actor.h"
#include "GMovingFog.generated.h"


class AGPlayerCar;
class USplineComponent;
class AAGSplineActor;

UCLASS()
class WHOS_DRIVING_API AGMovingFog : public AActor
{
	GENERATED_BODY()
	
public:	
	TObjectPtr<AGPlayerCar> playerRef;

protected:
	AGMovingFog();
	void BeginPlay() override;

	TObjectPtr<USplineComponent> splineComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGSpawnerDataAsset> spawnerDataCoop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGSpawnerDataAsset> spawnerDataSingle;
	TObjectPtr<UGSpawnerDataAsset> spawnerData;
	float distanceFromPlayer=1000.0f;
public:	
	// Called every frame
	void Tick(float DeltaTime) override;
	UFUNCTION(Server, Reliable)
	void MoveFog();
};
