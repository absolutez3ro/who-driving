// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GTutorialManager.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTutorialStarted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStep2);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStep3);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnFinishStep);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTutorialEnd);

class UGMonologueDataAsset;
class AGPlayerController;
class AGPlayerCar;
class AGNewCommoncar;

UENUM(BlueprintType)
enum class ETutorialStep : uint8
{
	None,
	WASDControls,
	ChangeSeating,
	EnemyKill,
	DoorRepair,
	Finish,
	ShopRepair,
	ShopUpgrades,
	ClickFinish,
	End
};

USTRUCT(BlueprintType)
struct FTutorialStepEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ETutorialStep step;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UGMonologueDataAsset> monologue;
};


UCLASS()
class WHOS_DRIVING_API AGTutorialManager : public AActor
{
	GENERATED_BODY()
	
public:	
	AGTutorialManager();

	UFUNCTION()
	void HandleMonologueFinished();
	UFUNCTION()
	void HandleCheckpoint(int32 checkpointIndex);
	UFUNCTION()
	void HandleSeatChanged();
	UFUNCTION()
	void HandleTutorialEnemyDeath(int32 scrapPrice);
	UFUNCTION()
	void HandleSkillcheckSuccess();
	UFUNCTION(BlueprintCallable)
	void HandleRepairButton();
	UFUNCTION(BlueprintCallable)
	void HandleUpgradeButton();
	UFUNCTION(BlueprintCallable)
	void HandleFinishButton();

	UPROPERTY(BlueprintAssignable)
	FOnTutorialStarted OnTutorialStarted;
	UPROPERTY(BlueprintAssignable)
	FOnStep2 OnStep2;
	UPROPERTY(BlueprintAssignable)
	FOnStep3 OnStep3;
	UPROPERTY(BlueprintAssignable)
	FOnFinishStep OnFinishStep;
	UPROPERTY(BlueprintAssignable)
	FOnTutorialEnd OnTutorialEnd;

	UFUNCTION(BlueprintPure)
	ETutorialStep GetCurrentStep() const
	{
		return currentStep;
	}

protected:
	void BeginPlay() override;
	void StartFirstMonologue();
	void StartNewMonologue();
	void StartNewStep(ETutorialStep newStep);
	void SubscribeOnDelegates();
	
	void SpawnTutorialEnemy();

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial")
	TArray<FTutorialStepEntry> tutorialSteps;
	TObjectPtr<UGMonologueDataAsset> currentMonologue = nullptr;
	int32 currentStepIndex = 0;
	ETutorialStep currentStep = ETutorialStep::None;

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial|Enemy")
	TSubclassOf<AGNewCommoncar> tutorialEnemyClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutorial|Enemy")
	FName tutorialModule;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutorial|Enemy")
	int32 tutorialEnemyShots = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutorial|Enemy")
	float tutorialEnemyDamage = 10.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutorial|Enemy")
	float tutorialShotsInterval = 1.5f;

	TObjectPtr<AGNewCommoncar> tutorialEnemy;
	FTimerHandle enemyTimer;

private:
	void NextStep();
};
