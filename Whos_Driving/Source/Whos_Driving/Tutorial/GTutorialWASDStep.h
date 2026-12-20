// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GTutorialStep.h"
#include "GTutorialWASDStep.generated.h"

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGTutorialWASDStep : public UGTutorialStep
{
	GENERATED_BODY()

public:
	void StartStep(AGTutorialManager* manager) override;
	void EndStep() override;
private:
	UFUNCTION()
	void OnCheckpointReached(int32 checkpointIndex);
};
