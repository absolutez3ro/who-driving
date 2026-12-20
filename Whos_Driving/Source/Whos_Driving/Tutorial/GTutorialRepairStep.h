// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Tutorial/GTutorialStep.h"
#include "GTutorialRepairStep.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnRepairStep);
/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGTutorialRepairStep : public UGTutorialStep
{
	GENERATED_BODY()
public:
	void StartStep(AGTutorialManager* manager) override;
	void EndStep() override;
	FOnRepairStep OnRepairStep;
private:
	UFUNCTION()
	void OnSkillcheckSuccess();
};
