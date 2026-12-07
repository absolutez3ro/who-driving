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
class UPrimitiveComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGOnDeath, int32, scrapPrice, int32, indexInWave);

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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGEnemyBaseDataAsset> baseData;
	void SetIndexInWave(int32 ind);

	bool HasRecentPlayerContact(const AActor& player) const;
	bool HasLandedRam(const AActor& player) const;

	// Health left, 0..1 of full health.
	float GetHealthShare() const
	{
		return maxHp > 0.0f ? FMath::Clamp(currentHp / maxHp, 0.0f, 1.0f) : 0.0f;
	}
protected:
	void BeginPlay() override;
	int32 indexInWave=-1;
	float maxHp = 1;
	int32 normalEnemyDropMin = 0;
	int32 normalEnemyDropMax = 0;
	float currentHp = 1;

private:
	UFUNCTION()
	void OnChassisHit(UPrimitiveComponent* hitComponent, AActor* otherActor, UPrimitiveComponent* otherComponent,
		FVector normalImpulse, const FHitResult& hit);

	TWeakObjectPtr<AActor> lastContactCar;
	double lastContactTime = -1.0;
	bool bLandedRam = false;
};
