// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GTutorialManager.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTutorialStarted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStep2);

class UGMonologueDataAsset;

UENUM(BlueprintType)
enum class ETutorialStep : uint8
{
	None,
	WASDControls,
	ChangeSeating,
	EnemyKill,
	DoorRepair,
	Finish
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

	UPROPERTY(BlueprintAssignable)
	FOnTutorialStarted OnTutorialStarted;

	UPROPERTY(BlueprintAssignable)
	FOnStep2 OnStep2;

protected:
	void BeginPlay() override;
	void StartFirstMonologue();
	void StartNewMonologue();
	void StartNewStep(ETutorialStep newStep);
	void SubscribeOnDelegates();

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutorial")
	TMap<ETutorialStep, TObjectPtr<UGMonologueDataAsset>> tutorialSteps; 
	TObjectPtr<UGMonologueDataAsset> currentMonologue = nullptr;
	int32 currentStepIndex = 0;
	ETutorialStep currentStep = ETutorialStep::None;

private:
	TPair<ETutorialStep, TObjectPtr<UGMonologueDataAsset>>* GetPairByIndex(TMap<ETutorialStep, TObjectPtr<UGMonologueDataAsset>>& map, int32 index);
};
