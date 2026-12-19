// Fill out your copyright notice in the Description page of Project Settings.


#include "GTutorialStep.h"
#include "GTutorialManager.h"

void UGTutorialStep::StartStep(AGTutorialManager* manager)
{
	tutorialManager = manager;
}

void UGTutorialStep::EndStep()
{
	tutorialManager.Reset();
}

void UGTutorialStep::CompleteStep()
{
	if (tutorialManager.IsValid())
	{
		tutorialManager->NextStep();
	}
}

