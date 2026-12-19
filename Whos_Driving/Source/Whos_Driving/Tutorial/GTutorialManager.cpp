// Fill out your copyright notice in the Description page of Project Settings.


#include "GTutorialManager.h"
#include "GMonologueSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "GRaceCheckpoint.h"
#include "GPlayerController.h"
#include "GPlayerCar.h"
#include "GVehicleCombatComponent.h"
#include "GNewCommoncar.h"
#include "GGIWhosDriving.h"
#include "GSaveFileManager.h"
#include "GTutorialStep.h"
#include "GMonologueDataAsset.h"

// Sets default values
AGTutorialManager::AGTutorialManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AGTutorialManager::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->OnWorldBeginPlay.AddUObject(this, &AGTutorialManager::StartFirstStep);
}

void AGTutorialManager::StartFirstStep()
{
	SubscribeOnDelegates();
	OnTutorialStarted.Broadcast();
	if (!tutorialSteps.IsValidIndex(currentStepIndex))
	{
		OnTutorialEnd.Broadcast();
		return;
	}

	if (UGTutorialStep* step = tutorialSteps[currentStepIndex])
	{
		currentStep = step;
		StartNewMonologue();
		currentStep->StartStep(this);
	}
}

void AGTutorialManager::StartNewMonologue()
{
	bMonologuePlaying = false;
	if (!currentStep->monologue)
	{
		return;
	}

	if (UGMonologueSubsystem* monologueManager = GetGameInstance()->GetSubsystem<UGMonologueSubsystem>())
	{
		float totalDuration = 0.0f;
		for (const auto& message : currentStep->monologue->Messages)
		{
			totalDuration += message.DisplayDurationSeconds;
		}
		
		if (totalDuration > 0.0f)
		{
			bMonologuePlaying = true;
			GetWorldTimerManager().SetTimer(monologueTimerHandle, [this]()
				{
					bMonologuePlaying = false;
					if (bNextStepRequiered)
					{
						bNextStepRequiered = false;
						NextStep();
					}
				}, totalDuration, false);
		}
		monologueManager->StartMonologue(currentStep->monologue);
	}
}

void AGTutorialManager::SubscribeOnDelegates()
{
	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		OnTutorialStarted.AddDynamic(pc, &AGPlayerController::HandleTutorialStarted);
	}
}

void AGTutorialManager::NextStep()
{
	if (bMonologuePlaying)
	{
		bNextStepRequiered = true;
		return;
	}

	if (currentStep)
	{
		currentStep->EndStep();
		currentStep = nullptr;
	}

	currentStepIndex++;
	if (!tutorialSteps.IsValidIndex(currentStepIndex) || !tutorialSteps[currentStepIndex])
	{
		OnTutorialEnd.Broadcast();
		return;
	}
	
	currentStep = tutorialSteps[currentStepIndex];
	StartNewMonologue();
	currentStep->StartStep(this);
}
