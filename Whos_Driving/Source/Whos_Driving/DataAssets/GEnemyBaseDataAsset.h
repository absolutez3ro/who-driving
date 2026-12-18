// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GEnemyBaseDataAsset.generated.h"

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGEnemyBaseDataAsset : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Base")
	float MaxHp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Base")
	int32 normalEnemyDropMin;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Base")
	int32 normalEnemyDropMax;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Base")
	USkeletalMesh* Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "movement")
	float roadWidth = 5.0f;

	// How far the centre of mass of the car body is moved down while the car is in the chase. The tyres of a chasing car hold several g
	// sideways; with its weight where the vehicle setup has it, a shove from the side trips the car over them and it rolls.
	// With the weight low it slides instead. A wrecked car gets its weight back and tumbles. 0: the body stays as it is.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "0", Units = "cm"))
	float CenterOfMassDrop = 52.0f;
	UPROPERTY(EditAnywhere, Category = "Damage|Ram")
	float ramMinSpeed = 500.0f;
	UPROPERTY(EditAnywhere, Category = "Damage|Ram")
	float ramBaseDamage = 50.0f;

	UPROPERTY(EditAnywhere, Category = "Damage|Ram")
	float speedDamageMultiplyerMaximum = 2.0f;
};
