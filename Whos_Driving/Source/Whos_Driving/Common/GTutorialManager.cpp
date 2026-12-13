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

// Sets default values
AGTutorialManager::AGTutorialManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AGTutorialManager::HandleMonologueFinished()
{

}

void AGTutorialManager::HandleCheckpoint(int32 checkpointIndex)
{
	if (currentStep == ETutorialStep::WASDControls)
	{
		NextStep();
	}
}

void AGTutorialManager::HandleSeatChanged()
{
	if (currentStep == ETutorialStep::ChangeSeating)
	{
		NextStep();
	}
}

void AGTutorialManager::HandleTutorialEnemyDeath(int32 scrapPrice)
{
	if (currentStep == ETutorialStep::EnemyKill)
	{
		NextStep();
	}
}

void AGTutorialManager::HandleSkillcheckSuccess()
{
	if (currentStep == ETutorialStep::DoorRepair)
	{
		NextStep();
	}
}

void AGTutorialManager::HandleRepairButton()
{
	if (currentStep == ETutorialStep::ShopRepair)
	{
		NextStep();
	}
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
	if (TPair<ETutorialStep, TObjectPtr<UGMonologueDataAsset>>* pair = GetPairByIndex(tutorialSteps, 0))
	{
		currentStep = pair->Key;
		currentMonologue = pair->Value;
	}
	if (UGMonologueSubsystem* monologueManager = GetGameInstance()->GetSubsystem<UGMonologueSubsystem>())
	{
		monologueManager->OnMonologueFinished.AddDynamic(this, &AGTutorialManager::HandleMonologueFinished);
		monologueManager->StartMonologue(currentMonologue);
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
		{
			SpawnTutorialEnemy();
			GetWorldTimerManager().SetTimer(enemyTimer, [this]()
				{
					OnStep3.Broadcast();
				}, tutorialShotsInterval, false);
			break;
		}
		case ETutorialStep::DoorRepair:
		{
			GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Green, TEXT("DOOR REPAIR STEP"));
			break;
		}
		case ETutorialStep::Finish:
		{
			if (UGGIWhosDriving* GI = Cast<UGGIWhosDriving>(GetGameInstance()))
			{
				if (UGSaveFileManager* SaveManager = GI->GetSaveManager())
				{
					SaveManager->MarkTutorialCompleted();
				}
			}
			OnFinishStep.Broadcast();
		}
		default:
			break;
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

	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		OnTutorialStarted.AddDynamic(pc, &AGPlayerController::HandleTutorialStarted);
		OnStep2.AddDynamic(pc, &AGPlayerController::HandleSecondTutorialStep);
		OnStep3.AddDynamic(pc, &AGPlayerController::HandleThirdTutorialStep);
		OnFinishStep.AddDynamic(pc, &AGPlayerController::HandleFinishTutorialStep);
		pc->OnSkillCheckSuccess.AddDynamic(this, &AGTutorialManager::HandleSkillcheckSuccess);

		if (UGVehicleCombatComponent* combat = pc->GetOwnedCombat())
		{
			combat->OnSeatChanged.AddDynamic(this, &AGTutorialManager::HandleSeatChanged);
		}
	}

	AActor* actor = UGameplayStatics::GetActorOfClass(this, AGPlayerCar::StaticClass());
	if (AGPlayerCar* car = Cast<AGPlayerCar>(actor))
	{
		OnStep2.AddDynamic(car, &AGPlayerCar::HandleSecondTutorialStep);
	}
}



void AGTutorialManager::SpawnTutorialEnemy()
{
	AGPlayerCar* playerCar = Cast<AGPlayerCar>(UGameplayStatics::GetActorOfClass(this, AGPlayerCar::StaticClass()));
	if (!playerCar || !tutorialEnemyClass)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Red, TEXT("Tutorial enemy spawn failed"));
		return;
	}

	const FVector spawnLocation = playerCar->GetActorLocation() + playerCar->GetActorForwardVector() * 600.0f + playerCar->GetActorRightVector() * 500.0f;
	const FRotator spawnRotation = (playerCar->GetActorLocation() - spawnLocation).Rotation();
	const FTransform spawnTransform(spawnRotation, spawnLocation);
	AGNewCommoncar* enemy = GetWorld()->SpawnActorDeferred<AGNewCommoncar>(tutorialEnemyClass, spawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!enemy)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Red, TEXT("Tutorial enemy spawn failed on step 2"));
		return;
	}

	enemy->bTutorialEnemy = true;
	enemy->tutorialTargetModule = tutorialModule;
	enemy->tutorialShotCount = tutorialEnemyShots;
	enemy->tutorialDamage = tutorialEnemyDamage;
	enemy->tutorialShotInterval = tutorialShotsInterval;

	enemy->OnDeath.AddDynamic(
		this,
		&AGTutorialManager::HandleTutorialEnemyDeath
	);

	tutorialEnemy = enemy;
	UGameplayStatics::FinishSpawningActor(enemy, spawnTransform);
	if (!enemy->GetController())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Tutorial] No controller after FinishSpawningActor. Spawning default controller"));

		enemy->SpawnDefaultController();
	}
}

void AGTutorialManager::NextStep()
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

