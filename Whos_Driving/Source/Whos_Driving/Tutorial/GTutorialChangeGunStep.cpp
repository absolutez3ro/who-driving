// Fill out your copyright notice in the Description page of Project Settings.


#include "Tutorial/GTutorialChangeGunStep.h"
#include "GPlayerController.h"
#include "GVehicleCombatComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GPlayerCar.h"
#include "GNewCommoncar.h"

void UGTutorialChangeGunStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);

	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UGVehicleCombatComponent* combat = pc->GetOwnedCombat())
		{
			combat->OnWeaponChanged.AddUObject(this, &UGTutorialChangeGunStep::HandleGunChanged);
		}
	}
}

void UGTutorialChangeGunStep::EndStep()
{
	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UGVehicleCombatComponent* combat = pc->GetOwnedCombat())
		{
			combat->OnWeaponChanged.RemoveAll(this);
		}
	}
	Super::EndStep();
}

void UGTutorialChangeGunStep::HandleGunChanged()
{
	CompleteStep();
}


