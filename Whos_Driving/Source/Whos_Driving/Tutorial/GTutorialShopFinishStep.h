// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Tutorial/GTutorialStep.h"
#include "GTutorialShopFinishStep.generated.h"

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGTutorialShopFinishStep : public UGTutorialStep
{
	GENERATED_BODY()
public:
	void StartStep(AGTutorialManager* manager) override;
	void EndStep() override;
	UFUNCTION(BlueprintCallable)
	void HandleFinishButton();
};
