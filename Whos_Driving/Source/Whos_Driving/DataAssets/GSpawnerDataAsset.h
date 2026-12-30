// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GSpawnerDataAsset.generated.h"

/**
 * 
 */

 // Row struct (the Data Table asset is created from it)
USTRUCT(BlueprintType)
struct FSpawnPresenceRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool commonCarPresence = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool busPresence = false;
};


UCLASS()
class WHOS_DRIVING_API UGSpawnerDataAsset : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<int32> waves;

	// Assets saved before presenceTable store fixed car and bus counts separately.
	UPROPERTY()
	TArray<int32> busWaves;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float spawnDistance=500.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 commonCarPrice = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 busPrice = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FSpawnPresenceRow> presenceTable;
};
