// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Whos_DrivingGameMode.h"
#include "AI/GEnemySpawner.h"
#include "GGameState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnResourcesInfoUpdate, int32, repairParts);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerFinish, bool, lastLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRaceFailed, EGRaceFailureReason, reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRaceFailedCleared);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSafeTimerEnd);
class UGEconomicDataAsset;
class UGCarDataAsset;
class USoundBase;

UCLASS()
class WHOS_DRIVING_API AGGameState : public AGameStateBase
{
	GENERATED_BODY()
	
public:
	UPROPERTY(EditAnywhere, Category = "Spawner")
	TSubclassOf<AGEnemySpawner> spawnerClass;
	UPROPERTY(EditDefaultsOnly, Category = "Progress")
	TSoftObjectPtr<UWorld> lastLevel;
	UPROPERTY(Replicated)
	bool RaceFinished = false;
	AGGameState();
	void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	int32 GetRepairParts() const;
	int32 GetEnemyKills() const;
	void PlusRepairParts(int32 amount);
	void IncrementEnemiesKills();

	UFUNCTION()
	void HandleEnemyDeath(int32 scrapPrice);

	UFUNCTION(NetMulticast, Unreliable)
	void PlayEnemyExplosion(FVector_NetQuantize location);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_OnPlayerFinish();

	UFUNCTION()
	void HandleCollarActivate();
	UFUNCTION()
	void HandleCollarDisable();

	UFUNCTION()
	void HandleNewCheckpoint(int32 checkpointIndex);

	UFUNCTION(BlueprintCallable)
	bool IsRaceFailed() const;
	UFUNCTION(BlueprintCallable)
	EGRaceFailureReason GetFailureReason() const;

	void SetRaceFailed(EGRaceFailureReason reason);
	void ClearRaceFailed();

	UPROPERTY(BlueprintAssignable)
	FOnPlayerFinish OnPlayerFinish;

	UPROPERTY(BlueprintAssignable)
	FOnResourcesInfoUpdate OnResourcesInfoUpdate;

	UPROPERTY(BlueprintAssignable)
	FOnRaceFailed OnRaceFailed;

	UPROPERTY(BlueprintAssignable)
	FOnRaceFailedCleared OnRaceFailedCleared;

	UPROPERTY(BlueprintAssignable)
	FOnSafeTimerEnd OnSafeTimerEnd;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race|Timer")
	float remainingTimeSeconds = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race|Timer")
	float elapsedTimeSeconds = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race|Timer")
	bool bTimerRunning = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race|Timer")
	bool bHaveTime = true;

	UFUNCTION(BlueprintCallable, Category = "Race|Timer")
	void StartRaceTimer();

	UFUNCTION(BlueprintCallable, Category = "Race|Timer")
	void StopRaceTimer();

	UFUNCTION(BlueprintCallable)
	void SetFinish();

	UFUNCTION(BlueprintPure, Category = "Race|Timer")
	bool IsTimerRunning() const;

	UFUNCTION(BlueprintPure, Category = "Race|Timer")
	FText GetCurrentTimeText() const;

	UFUNCTION(BlueprintPure, Category = "Race|Timer")
	FText GetBonusTimeText() const;

	UFUNCTION(BlueprintCallable, Category = "Race|Timer")
	float GetCollarSpeed() const
	{
		return minSpeedThreshold;
	}

	bool IsCollarActivated() const
	{
		return bIsCollarActivate;
	}

	bool IsSafeTimerEnd() const
	{
		return bIsSafeTimeEnded;
	}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGEconomicDataAsset> levelsDataCoop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGEconomicDataAsset> levelsDataSingle;
	TObjectPtr<UGEconomicDataAsset> levelsData;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game Rules")
	bool bIsTutorial = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game Rules")
	bool bUseRaceTimer = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game Rules")
	bool bUseSafeTimer = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game Rules")
	bool bCollarControlledByTutorial = false;

	UFUNCTION(BlueprintCallable)
	void ActivateTutorialCollar();


protected:
	void SpawnSpawner();
	void BeginPlay() override;
	void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void Tick(float deltaTime) override;

	UFUNCTION()
	void OnRep_RaceFailed();
protected:
	TObjectPtr<AGEnemySpawner> enemySpawner;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Data")
	TObjectPtr<UGCarDataAsset> carDataCoop;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Data")
	TObjectPtr<UGCarDataAsset> carDataSingle;
	TObjectPtr<UGCarDataAsset> carData;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> beepSound;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> finishSound;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> failureSound;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> enemyExplosionSound;
	FTimerHandle beepTimer;
	float beepElapsed = 0.0f;
	float lastBeepInterval = 1.0f;

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayBeep();

	void StartBeepLoop();
	void StopBeepLoop();
	void OnBeepTick();

	UPROPERTY(Replicated, BlueprintReadOnly, EditDefaultsOnly)
	int32 repairParts = 0;

	UPROPERTY(Replicated, BlueprintReadOnly)
	int32 enemyKills = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Race|Timer")
	float timeBonusThresholdSeconds = 10.0f;

	UPROPERTY(ReplicatedUsing = OnRep_RaceFailed, BlueprintReadOnly, Category = "Race")
	bool bRaceFailed = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	EGRaceFailureReason failureReason = EGRaceFailureReason::None;
	UPROPERTY(Replicated)
	bool bIsFinished = false;

	UPROPERTY(Replicated, EditDefaultsOnly, BlueprintReadOnly, Category = "Collar")
	float minSpeedThreshold = 40.0f;
	bool bIsCollarActivate = false;
	bool bIsInvalidDirection = false;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collar")
	float collarDetonationTime = 5.0f;
	FTimerHandle collarTimer;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collar")
	float safeTime = 5.0f;
	bool bIsSafeTimeEnded = false;
	FTimerHandle safeTimer;
	FTimerHandle tutorialTimer;

	int32 currentCheckpointIndex = 0;
};

	
