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

// Sets default values
AGTutorialManager::AGTutorialManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AGTutorialManager::HandleRepairButton()
{
	//if (currentStep == ETutorialStep::ShopRepair)
	//{
	//	NextStep();
	//}
}

void AGTutorialManager::HandleUpgradeButton()
{
	//if (currentStep == ETutorialStep::ShopUpgrades)
	//{
	//	NextStep();
	//}
}

void AGTutorialManager::HandleFinishButton()
{
	//if (currentStep == ETutorialStep::ClickFinish)
	//{
	//	NextStep();
	//}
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
	if (UGTutorialStep* step = tutorialSteps[currentStepIndex])
	{
		currentStep = step;
		StartNewMonologue();
		currentStep->StartStep(this);
	}
}

void AGTutorialManager::StartNewMonologue()
{
	if (!currentStep->monologue)
	{
		return;
	}

	if (UGMonologueSubsystem* monologueManager = GetGameInstance()->GetSubsystem<UGMonologueSubsystem>())
	{
		monologueManager->StartMonologue(currentStep->monologue);
	}
}

//void AGTutorialManager::StartNewStep(ETutorialStep newStep)
//{
	//switch (newStep)
	//{
	//	case ETutorialStep::ChangeSeating:
	//	{
	//		OnStep2.Broadcast();
	//		break;
	//	}
	//	case ETutorialStep::EnemyKill:
	//	{
	//		SpawnTutorialEnemy();
	//		GetWorldTimerManager().SetTimer(enemyTimer, [this]()
	//			{
	//				OnStep3.Broadcast();
	//			}, tutorialShotsInterval, false);
	//		break;
	//	}
	//	case ETutorialStep::DoorRepair:
	//	{
	//		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Green, TEXT("DOOR REPAIR STEP"));
	//		break;
	//	}
	//	case ETutorialStep::Finish:
	//	{
	//		OnFinishStep.Broadcast();
	//	}
	//	case ETutorialStep::End:
	//	{
	//		if (UGGIWhosDriving* GI = Cast<UGGIWhosDriving>(GetGameInstance()))
	//		{
	//			if (UGSaveFileManager* SaveManager = GI->GetSaveManager())
	//			{
	//				SaveManager->MarkTutorialCompleted();
	//			}
	//		}
	//		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Purple, TEXT("TUTORIAL END"));
	//		OnTutorialEnd.Broadcast();
	//	}
	//	default:
	//		break;
	//}
// }

void AGTutorialManager::SubscribeOnDelegates()
{
	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		OnTutorialStarted.AddDynamic(pc, &AGPlayerController::HandleTutorialStarted);
	}
}

void AGTutorialManager::NextStep()
{
	if (currentStep)
	{
		currentStep->EndStep();
		currentStep = nullptr;
	}

	currentStepIndex++;
	if (!tutorialSteps.IsValidIndex(currentStepIndex))
	{
		OnTutorialEnd.Broadcast();
		return;
	}
	
	currentStep = tutorialSteps[currentStepIndex];
	StartNewMonologue();
	currentStep->StartStep(this);
}
