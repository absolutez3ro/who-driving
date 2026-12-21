// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GTutorialStep.h"
#include "GTutorialSeatStep.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnSeatStep);

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGTutorialSeatStep : public UGTutorialStep
{
	GENERATED_BODY()
	
public:
	void StartStep(AGTutorialManager* manager) override;
	void EndStep() override;
	FOnSeatStep OnSeatStep;
private:
	UFUNCTION()
	void OnSeatChanged();
};
