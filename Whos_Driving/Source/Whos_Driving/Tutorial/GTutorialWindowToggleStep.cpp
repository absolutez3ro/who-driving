// Fill out your copyright notice in the Description page of Project Settings.


#include "GTutorialWindowToggleStep.h"
#include "GPlayerController.h"
#include "GVehicleCombatComponent.h"
#include "Kismet/GameplayStatics.h"

void UGTutorialWindowToggleStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);

	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UGVehicleCombatComponent* combat = pc->GetOwnedCombat())
		{
			combat->OnWindowToggle.AddUObject(this, &UGTutorialWindowToggleStep::HandleWindowToggle);
		}
	}
}

void UGTutorialWindowToggleStep::EndStep()
{
	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UGVehicleCombatComponent* combat = pc->GetOwnedCombat())
		{
			combat->OnWindowToggle.RemoveAll(this);
		}
	}
}

void UGTutorialWindowToggleStep::HandleWindowToggle()
{
	CompleteStep();
}
