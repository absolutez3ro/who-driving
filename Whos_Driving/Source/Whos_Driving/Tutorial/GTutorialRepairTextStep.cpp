// Fill out your copyright notice in the Description page of Project Settings.


#include "Tutorial/GTutorialRepairTextStep.h"
#include "GPlayerController.h"
#include "Kismet/GameplayStatics.h"

void UGTutorialRepairTextStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);
	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		OnTextStep.AddUObject(pc, &AGPlayerController::HandleTutorialRepairTextStep);
	}
	OnTextStep.Broadcast();
	CompleteStep();
}

void UGTutorialRepairTextStep::EndStep()
{
	OnTextStep.Clear();
	Super::EndStep();
}
