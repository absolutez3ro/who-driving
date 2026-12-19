// Fill out your copyright notice in the Description page of Project Settings.


#include "GTutorialEnemyKillStep.h"
#include "GPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "GNewCommoncar.h"

void UGTutorialEnemyKillStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);

	if (AGPlayerController* pc = Cast<AGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		OnEnemyKillStep.AddUObject(pc, &AGPlayerController::HandleTutorialKillStep);
	}
	SpawnEnemy();
	GetWorld()->GetTimerManager().SetTimer(enemyTimer, [this]() {
		OnEnemyKillStep.Broadcast();
		}, tutorialShotsInterval, false);
}

void UGTutorialEnemyKillStep::EndStep()
{
	tutorialEnemy->OnDeath.RemoveAll(this);
	OnEnemyKillStep.Clear();
	Super::EndStep();
}	

void UGTutorialEnemyKillStep::SpawnEnemy()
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
		&UGTutorialEnemyKillStep::OnEnemyKill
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

void UGTutorialEnemyKillStep::OnEnemyKill(int32 scrapPrice)
{
	CompleteStep();
}
