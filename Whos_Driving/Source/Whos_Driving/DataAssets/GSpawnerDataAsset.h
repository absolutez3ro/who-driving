// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GSpawnerDataAsset.generated.h"

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGSpawnerDataAsset : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<int32> waves;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float spawnDistance=500.0f;
	
};
