// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Tutorial/GTutorialStep.h"
#include "GTutorialShopUpgradeStep.generated.h"

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGTutorialShopUpgradeStep : public UGTutorialStep
{
	GENERATED_BODY()
public:
	void StartStep(AGTutorialManager* manager);
	void EndStep() override;
	UFUNCTION(BlueprintCallable)
	void HandleUpgradeButton();
};
