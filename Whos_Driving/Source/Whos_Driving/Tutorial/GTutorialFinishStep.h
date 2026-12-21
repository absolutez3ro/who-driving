// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Tutorial/GTutorialStep.h"
#include "GTutorialFinishStep.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnFinishStep);

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGTutorialFinishStep : public UGTutorialStep
{
	GENERATED_BODY()
public:
	void StartStep(AGTutorialManager* manager) override;
	void EndStep() override;
	FOnFinishStep OnFinishStep;
private:
};
