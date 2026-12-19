// Fill out your copyright notice in the Description page of Project Settings.


#include "GTutorialFinishStep.h"
#include "GPlayerController.h"
#include "Kismet/GameplayStatics.h"

void UGTutorialFinishStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);

	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		OnFinishStep.AddUObject(pc, &AGPlayerController::HandleFinishTutorialStep);
	}
	OnFinishStep.Broadcast();
}

void UGTutorialFinishStep::EndStep()
{
	OnFinishStep.Clear();
	Super::EndStep();
}
