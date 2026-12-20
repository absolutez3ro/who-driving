// Fill out your copyright notice in the Description page of Project Settings.


#include "Tutorial/GTutorialShopRepairStep.h"

void UGTutorialShopRepairStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);
}

void UGTutorialShopRepairStep::EndStep()
{
	Super::EndStep();
}

void UGTutorialShopRepairStep::HandleRepairButton()
{
	CompleteStep();
}

