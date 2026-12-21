// Fill out your copyright notice in the Description page of Project Settings.


#include "GTutorialSeatStep.h"
#include "GPlayerController.h"
#include "GVehicleCombatComponent.h"
#include "Kismet/GameplayStatics.h"

void UGTutorialSeatStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);

	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		OnSeatStep.AddUObject(pc, &AGPlayerController::HandleTutorialSeatStep);
		if (UGVehicleCombatComponent* combat = pc->GetOwnedCombat())
		{
			combat->OnSeatChanged.AddDynamic(this, &UGTutorialSeatStep::OnSeatChanged);
		}
	}
	AActor* actor = UGameplayStatics::GetActorOfClass(this, AGPlayerCar::StaticClass());
	if (AGPlayerCar* car = Cast<AGPlayerCar>(actor))
	{
		OnSeatStep.AddUObject(car, &AGPlayerCar::HandleTutorialSeatStep);
	}

	OnSeatStep.Broadcast();
}

void UGTutorialSeatStep::EndStep()
{
	OnSeatStep.Clear();
	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UGVehicleCombatComponent* combat = pc->GetOwnedCombat())
		{
			combat->OnSeatChanged.RemoveAll(this);
		}
	}

	Super::EndStep();
}

void UGTutorialSeatStep::OnSeatChanged()
{
	CompleteStep();
}
