// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GTutorialManager.generated.h"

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

protected:
	void BeginPlay() override;
	void StartFirstMonologue();

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutorial")
	TArray<ETutorialStep> tutorialSteps; 
	int32 currentStepIndex = 0;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Messages")
	TObjectPtr<UGMonologueDataAsset> Step1Monologue;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Messages")
	TObjectPtr<UGMonologueDataAsset> Step2Monologue;
};
