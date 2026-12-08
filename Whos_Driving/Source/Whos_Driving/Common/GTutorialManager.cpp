// Fill out your copyright notice in the Description page of Project Settings.


#include "GTutorialManager.h"
#include "GMonologueSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "GRaceCheckpoint.h"
#include "GPlayerController.h"
#include "GPlayerCar.h"
#include "GVehicleCombatComponent.h"

// Sets default values
AGTutorialManager::AGTutorialManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AGTutorialManager::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->OnWorldBeginPlay.AddUObject(this, &AGTutorialManager::StartFirstMonologue);
}

void AGTutorialManager::StartFirstMonologue()
{
	SubscribeOnDelegates();
	OnTutorialStarted.Broadcast();
	currentStep = ETutorialStep::WASDControls;
	if (UGMonologueSubsystem* monologueManager = GetGameInstance()->GetSubsystem<UGMonologueSubsystem>())
	{
		monologueManager->OnMonologueFinished.AddDynamic(this, &AGTutorialManager::HandleMonologueFinished);
		currentMonologue = tutorialSteps.FindRef(currentStep);
		monologueManager->StartMonologue(currentMonologue);
	}
}

void AGTutorialManager::SubscribeOnDelegates()
{
	TArray<AActor*> checkpoints;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AGRaceCheckpoint::StaticClass(), checkpoints);
	for (AActor* actor : checkpoints)
	{
		if (AGRaceCheckpoint* checkpoint = Cast<AGRaceCheckpoint>(actor))
		{
			if (checkpoint->IsCheckpointForTutorial())
			{
				checkpoint->OnCheckpointAchieve.AddDynamic(this, &AGTutorialManager::HandleCheckpoint);
			}
		}
	}

	AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	OnTutorialStarted.AddDynamic(pc, &AGPlayerController::HandleTutorialStarted);
	OnStep2.AddDynamic(pc, &AGPlayerController::HandleSecondTutorialStep);

	AActor* actor = UGameplayStatics::GetActorOfClass(this, AGPlayerCar::StaticClass());
	if (AGPlayerCar* car = Cast<AGPlayerCar>(actor))
	{
		OnStep2.AddDynamic(car, &AGPlayerCar::HandleSecondTutorialStep);
	}
	if (UGVehicleCombatComponent* combat = pc->GetOwnedCombat())
	{
		combat->OnSeatChanged.AddDynamic(this, &AGTutorialManager::HandleSeatChanged);
	}
}



void AGTutorialManager::StartNewMonologue()
{
	if (!currentMonologue)
	{
		return;
	}

	if (UGMonologueSubsystem* monologueManager = GetGameInstance()->GetSubsystem<UGMonologueSubsystem>())
	{
		monologueManager->StartMonologue(currentMonologue);
	}
}

void AGTutorialManager::StartNewStep(ETutorialStep newStep)
{
	switch (newStep)
	{
		case ETutorialStep::ChangeSeating:
		{
			OnStep2.Broadcast();
			break;
		}
		case ETutorialStep::EnemyKill:
			GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Purple, TEXT("ENEMY KILL STEP"));
			break;
		default:
			break;
	}
}

void AGTutorialManager::HandleMonologueFinished()
{

}

void AGTutorialManager::HandleCheckpoint(int32 checkpointIndex)
{
	if (currentStep == ETutorialStep::WASDControls)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Black, TEXT("FIRST STEP COMPLETE"));
		currentStepIndex++;
		if (TPair<ETutorialStep, TObjectPtr<UGMonologueDataAsset>>* pair = GetPairByIndex(tutorialSteps, currentStepIndex))
		{
			currentStep = pair->Key;
			currentMonologue = pair->Value;
			StartNewMonologue();
			StartNewStep(currentStep);
		}
	}
}

void AGTutorialManager::HandleSeatChanged()
{
	if (currentStep == ETutorialStep::ChangeSeating)
	{
		currentStepIndex++;
		if (TPair<ETutorialStep, TObjectPtr<UGMonologueDataAsset>>* pair = GetPairByIndex(tutorialSteps, currentStepIndex))
		{
			currentStep = pair->Key;
			currentMonologue = pair->Value;
			StartNewMonologue();
			StartNewStep(currentStep);
		}
	}
}

TPair<ETutorialStep, TObjectPtr<UGMonologueDataAsset>>* AGTutorialManager::GetPairByIndex(TMap<ETutorialStep, TObjectPtr<UGMonologueDataAsset>>& map, int32 index)
{
	if (index < 0 || index >= map.Num())
	{
		return nullptr;
	}

	int32 currentIndex = 0;
	for (auto& pair : map)
	{
		if (currentIndex == index)
		{
			return &pair;
		}
		currentIndex++;
	}
	return nullptr;
}

