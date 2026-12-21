// Fill out your copyright notice in the Description page of Project Settings.


#include "Tutorial/GTutorialAmmoBoxStep.h"
#include "GPlayerController.h"
#include "Kismet/GameplayStatics.h"

void UGTutorialAmmoBoxStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);

	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		pc->OnAmmoResupplied.AddUObject(this, &UGTutorialAmmoBoxStep::HandleAmmoBox);
	}
}

void UGTutorialAmmoBoxStep::EndStep()
{
	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		pc->OnAmmoResupplied.RemoveAll(this);
	}

	Super::EndStep();
}

void UGTutorialAmmoBoxStep::HandleAmmoBox()
{
	CompleteStep();
}


