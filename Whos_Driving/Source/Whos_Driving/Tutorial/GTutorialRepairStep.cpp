// Fill out your copyright notice in the Description page of Project Settings.


#include "GTutorialRepairStep.h"
#include "GPlayerController.h"
#include "Kismet/GameplayStatics.h"

void UGTutorialRepairStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);

	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		pc->OnSkillCheckSuccess.AddDynamic(this, &UGTutorialRepairStep::OnSkillcheckSuccess);
		OnRepairStep.AddUObject(pc, &AGPlayerController::HandleTutorialRepairStep);
	}
	OnRepairStep.Broadcast();
}

void UGTutorialRepairStep::EndStep()
{
	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		pc->OnSkillCheckSuccess.RemoveAll(this);
	}
	OnRepairStep.Clear();
	Super::EndStep();
}

void UGTutorialRepairStep::OnSkillcheckSuccess()
{
	CompleteStep();
}

