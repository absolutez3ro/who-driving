// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundBase.h"
#include "WheeledVehiclePawn.h"
#include "GNewCommoncar.generated.h"

/**
 * 
 */
class UGEnemyBaseDataAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGOnDeath, int32, scrapPrice);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGOnDamaged, float, damageAmount, int32, myWaveNumber);

UCLASS()
class WHOS_DRIVING_API AGNewCommoncar : public AWheeledVehiclePawn
{
	GENERATED_BODY()
public:
	// Sets default values for this character's properties

	// Called every frame
	void Tick(float deltaTime) override;

	// Applies incoming damage on the server
	float TakeDamage(float damageAmount, FDamageEvent const& damageEvent, AController* eventInstigator, AActor* damageCauser) override;

	// handles enemy death event
	void HandleDeath();

	UFUNCTION(NetMulticast, Unreliable)
	void PlayShotSound(USoundBase* HitSound);

	UFUNCTION(NetMulticast, Unreliable)
	void PlayMissSound(USoundBase* MissSound);

	// Cosmetic side of a shot (muzzle flash, sound, tracer); damage is applied by the AI controller
	//UFUNCTION(NetMulticast, Unreliable)
	//void MulticastShotFired(FVector target, bool bHit);

	//UFUNCTION(BlueprintImplementableEvent, Category = "Combat")
	//void OnShotFired(FVector target, bool bHit);

	UPROPERTY(BlueprintAssignable, Category = "Game Events")
	FGOnDeath OnDeath;

	UPROPERTY(BlueprintAssignable, Category = "Game Events")
	FGOnDamaged OnDamaged;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGEnemyBaseDataAsset> baseData;
	float GetMaxHp() { return maxHp; }
	int32 myWaveNumber;
protected:
	void BeginPlay() override;
	float maxHp = 1;
	int32 normalEnemyDropMin = 0;
	int32 normalEnemyDropMax = 0;
	float currentHp = 1;
};
