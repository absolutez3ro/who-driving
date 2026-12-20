// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundBase.h"
#include "WheeledVehiclePawn.h"
#include "NiagaraSystem.h"
#include "GNewCommoncar.generated.h"

/**
 * 
 */
class UGEnemyBaseDataAsset;
class UPrimitiveComponent;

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
	TObjectPtr<UGEnemyBaseDataAsset> baseDataCoop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGEnemyBaseDataAsset> baseDataSingle;
	TObjectPtr<UGEnemyBaseDataAsset> baseData;
	bool HasRecentPlayerContact(const AActor& player) const;
	bool HasLandedRam(const AActor& player) const;

	// Speed, cm/s, of the hardest ram by the player car since the last call; 0 when it has not driven into this car.
	float TakePlayerRam();

	// Puts the weight of the body back where the vehicle setup has it; see UGEnemyBaseDataAsset::CenterOfMassDrop.
	void RestoreCenterOfMass();

	// Health left, 0..1 of full health.
	float GetHealthShare() const
	{
		return maxHp > 0.0f ? FMath::Clamp(currentHp / maxHp, 0.0f, 1.0f) : 0.0f;
	}
	float GetMaxHp() { return maxHp; }
	int32 myWaveNumber;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutorial")
	bool bTutorialEnemy = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial")
	FName tutorialTargetModule = FName("partDoor0");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutorial")
	int32 tutorialShotCount = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutorial")
	float tutorialShotInterval = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutorial")
	float tutorialDamage = 10.0f;
protected:
	void BeginPlay() override;
	void EndPlay(const EEndPlayReason::Type endPlayReason) override;
	float maxHp = 1;
	int32 normalEnemyDropMin = 0;
	int32 normalEnemyDropMax = 0;
	float currentHp = 1;

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_PlayExplosion();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effects")
	TObjectPtr<UNiagaraSystem> explosionEffect;

private:
	UFUNCTION()
	void OnChassisHit(UPrimitiveComponent* hitComponent, AActor* otherActor, UPrimitiveComponent* otherComponent,
		FVector normalImpulse, const FHitResult& hit);

	void OnCarRammed(UPrimitiveComponent* rammer, UPrimitiveComponent* target, float speed);

	void OnMeshPhysicsCreated();
	void OnBoneTransformsFinalized();
	void RestoreWheelQueryHitboxes();
	void SyncWheelQueryBodies();
	void TryAdjustInitialSpawnHeight();
	bool ApplyBodyMassProperties(float drop, bool bRestore);
	void CacheOriginalMassProperties();

	TWeakObjectPtr<AActor> lastContactCar;
	double lastContactTime = -1.0;
	bool bLandedRam = false;

	FDelegateHandle rammedHandle;
	float playerRamSpeed = 0.0f;

	// How far the centre of mass is moved down right now, cm.
	float centerOfMassDrop = 0.0f;
	float ramMinSpeed = 500.0f;
	float ramBaseDamage = 50.0f;
	float speedDamageMultiplyerMaximum = 2.0f;
	FDelegateHandle physicsCreatedHandle;
	FDelegateHandle boneTransformsFinalizedHandle;
	bool bPhysicsFixupPending = false;
	bool bInitialSpawnHeightChecked = false;
	bool bHasOriginalMassProperties = false;
	FTransform originalComLocal = FTransform::Identity;
	FVector originalInertiaTensor = FVector::ZeroVector;
};
