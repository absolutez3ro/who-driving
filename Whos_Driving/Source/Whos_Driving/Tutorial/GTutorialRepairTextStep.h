// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Tutorial/GTutorialStep.h"
#include "GTutorialRepairTextStep.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnTextStep)
/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGTutorialRepairTextStep : public UGTutorialStep
{
	GENERATED_BODY()
public:
	void StartStep(AGTutorialManager* manager) override;
	void EndStep() override;
	FOnTextStep OnTextStep;
};
