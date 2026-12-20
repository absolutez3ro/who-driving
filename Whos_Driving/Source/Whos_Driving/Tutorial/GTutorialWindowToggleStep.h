// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Tutorial/GTutorialStep.h"
#include "GTutorialWindowToggleStep.generated.h"

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGTutorialWindowToggleStep : public UGTutorialStep
{
	GENERATED_BODY()
public:
	void StartStep(AGTutorialManager* manager) override;
	void EndStep() override;
private:
	UFUNCTION()
	void HandleWindowToggle();
};
