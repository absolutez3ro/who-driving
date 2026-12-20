// Fill out your copyright notice in the Description page of Project Settings.


#include "Tutorial/GTutorialShopFinishStep.h"

void UGTutorialShopFinishStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);
}

void UGTutorialShopFinishStep::EndStep()
{
	Super::EndStep();
}

void UGTutorialShopFinishStep::HandleFinishButton()
{
	CompleteStep();
}
