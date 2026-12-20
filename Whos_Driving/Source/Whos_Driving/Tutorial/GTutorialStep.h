// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GTutorialStep.generated.h"

class AGTutorialManager;
class UGMonologueDataAsset;
/**
 * 
 */
UCLASS(Abstract, DefaultToInstanced, EditInlineNew, Blueprintable)
class WHOS_DRIVING_API UGTutorialStep : public UObject
{
	GENERATED_BODY()
public:
	virtual void StartStep(AGTutorialManager* manager);
	virtual void EndStep();
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Data")
	TObjectPtr<UGMonologueDataAsset> monologue;

protected:
	UPROPERTY(Transient)
	TWeakObjectPtr<AGTutorialManager> tutorialManager;
	
	void CompleteStep();
};
