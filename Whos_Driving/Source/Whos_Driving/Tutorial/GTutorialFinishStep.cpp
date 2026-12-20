// Fill out your copyright notice in the Description page of Project Settings.


#include "GTutorialFinishStep.h"
#include "GPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "GGameState.h"

void UGTutorialFinishStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);

	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		OnFinishStep.AddUObject(pc, &AGPlayerController::HandleFinishTutorialStep);
	}
	if (AGGameState* gs = Cast<AGGameState>(GetWorld()->GetGameState()))
	{
		OnFinishStep.AddUObject(gs, &AGGameState::ActivateTutorialCollar);
	}
	OnFinishStep.Broadcast();
}

void UGTutorialFinishStep::EndStep()
{
	OnFinishStep.Clear();
	Super::EndStep();
}
