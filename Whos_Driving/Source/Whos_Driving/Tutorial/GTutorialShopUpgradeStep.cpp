// Fill out your copyright notice in the Description page of Project Settings.


#include "Tutorial/GTutorialShopUpgradeStep.h"

void UGTutorialShopUpgradeStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);
}

void UGTutorialShopUpgradeStep::EndStep()
{
	Super::EndStep();
}

void UGTutorialShopUpgradeStep::HandleUpgradeButton()
{
	CompleteStep();
}
