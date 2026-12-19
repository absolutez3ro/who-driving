// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GTutorialManager.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTutorialStarted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTutorialEnd);

class UGMonologueDataAsset;
class AGPlayerController;
class AGPlayerCar;
class AGNewCommoncar;
class UGTutorialStep;


UCLASS()
class WHOS_DRIVING_API AGTutorialManager : public AActor
{
	GENERATED_BODY()
	
public:	
	AGTutorialManager();

	UFUNCTION(BlueprintCallable)
	void HandleRepairButton();
	UFUNCTION(BlueprintCallable)
	void HandleUpgradeButton();
	UFUNCTION(BlueprintCallable)
	void HandleFinishButton();

	UPROPERTY(BlueprintAssignable)
	FOnTutorialStarted OnTutorialStarted;
	UPROPERTY(BlueprintAssignable)
	FOnTutorialEnd OnTutorialEnd;

	UFUNCTION(BlueprintPure)
	UGTutorialStep* GetCurrentStep() const
	{
		return currentStep;
	}

	void NextStep();

protected:
	void BeginPlay() override;
	void StartFirstStep();
	void StartNewMonologue();
	void SubscribeOnDelegates();

protected:
	UPROPERTY(EditAnywhere, Instanced, Category = "Tutorial")
	TArray<TObjectPtr<UGTutorialStep>> tutorialSteps;
	UPROPERTY(Transient)
	TObjectPtr<UGTutorialStep> currentStep;
	int32 currentStepIndex = 0;
private:
};
