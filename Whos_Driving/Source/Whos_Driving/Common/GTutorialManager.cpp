// Fill out your copyright notice in the Description page of Project Settings.


#include "GTutorialManager.h"
#include "GMonologueSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "GRaceCheckpoint.h"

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
	if (UGMonologueSubsystem* monologueManager = GetGameInstance()->GetSubsystem<UGMonologueSubsystem>())
	{
		monologueManager->OnMonologueFinished.AddDynamic(this, &AGTutorialManager::HandleMonologueFinished);
		monologueManager->StartMonologue(Step1Monologue);
	}
}

void AGTutorialManager::HandleMonologueFinished()
{

}

void AGTutorialManager::HandleCheckpoint(int32 checkpointIndex)
{
	if (tutorialSteps[currentStepIndex] == ETutorialStep::WASDControls)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Black, TEXT("FIRST STEP COMPLETE"));
		currentStepIndex++;
	}
}


