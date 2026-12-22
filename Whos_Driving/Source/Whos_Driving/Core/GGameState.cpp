// Fill out your copyright notice in the Description page of Project Settings.


#include "GGameState.h"
#include "Net/UnrealNetwork.h"
#include "GGIWhosDriving.h"
#include "GEconomicDataAsset.h"
#include "GameFramework/GameStateBase.h"
#include "GAudioManagerSubsystem.h"
#include "GCarDataAsset.h"

AGGameState::AGGameState()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void AGGameState::SpawnSpawner()
{
	const FTransform SpawnTransform(
		FRotator::ZeroRotator,          // identity rotation
		FVector::ZeroVector,  // location
		FVector::OneVector);            // identity scale (1, 1, 1)

	FActorSpawnParameters Params;
	Params.Name = TEXT("enemy spawner");
	Params.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Requested;  // avoid a crash if "test" is taken
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	enemySpawner = GetWorld()->SpawnActor<AGEnemySpawner>(spawnerClass, SpawnTransform, Params);
}
void AGGameState::BeginPlay()
{
	Super::BeginPlay();
	TObjectPtr<UGGIWhosDriving> GI = GetWorld()->GetGameInstance<UGGIWhosDriving>();
	carData = carDataCoop;
	levelsData = levelsDataCoop;
	if (GI)
	{
		if (GI->singlePlayer)
		{
			levelsData = levelsDataSingle;
			carData = carDataSingle;
			UE_LOG(LogTemp, Error, TEXT("SWITCHING TO SINGLEPLAYER DA in game state"));
		}
	}
	SpawnSpawner();
	if (!GetWorld() || !levelsData)
	{
		UE_LOG(LogTemp, Error,
		TEXT("GameState: World or EconomicData is nullptr"));
	}
	else
	{
		FString CurrentLevelPath = GetWorld()->GetOutermost()->GetName();
		CurrentLevelPath = UWorld::RemovePIEPrefix(CurrentLevelPath);
		UE_LOG(LogTemp, Warning, TEXT("Current Level Path: %s"), *CurrentLevelPath);
		bool bLevelFound = false;
		for (const auto& LevelData : levelsData->LevelsTimers)
		{
			const FString DataAssetLevelPath =
				LevelData.Key.ToSoftObjectPath().GetLongPackageName();

			UE_LOG(LogTemp, Warning,
				TEXT("Checking Level: %s"),
				*DataAssetLevelPath);

			if (DataAssetLevelPath == CurrentLevelPath)
			{
				timeBonusThresholdSeconds = LevelData.Value;
				bLevelFound = true;

				UE_LOG(LogTemp, Warning,
					TEXT("FOUND TIMER! Level: %s, Time: %.2f"),
					*CurrentLevelPath,
					timeBonusThresholdSeconds);

				break;
			}
		}
	}

	RaceFinished = false;

	if (carData)
	{
		minSpeedThreshold = carData->CollarActivateSpeedKmh;
		collarDetonationTime = carData->CollarTimeSeconds;
		safeTime = carData->SafeTimeSeconds;
	}
	if (!bCollarControlledByTutorial)
	{
		GetWorldTimerManager().SetTimer(safeTimer, [this]()
			{
				bIsSafeTimeEnded = true;
				GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Purple, TEXT("SAFE TIMER END"));
				OnSafeTimerEnd.Broadcast();
			}, safeTime, false);
	}

	if (UGAudioManagerSubsystem* audioManager = GetGameInstance()->GetSubsystem<UGAudioManagerSubsystem>())
	{
		audioManager->PlayChaseMusic();
	}
}


void AGGameState::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGAudioManagerSubsystem* audioManager = GetGameInstance()->GetSubsystem<UGAudioManagerSubsystem>())
	{
		audioManager->StopChaseMusic();
	}
	currentCheckpointIndex = 0;
	if (GetWorldTimerManager().IsTimerActive(collarTimer))
	{
		GetWorldTimerManager().ClearTimer(collarTimer);
	}
	if (GetWorldTimerManager().IsTimerActive(safeTimer))
	{
		GetWorldTimerManager().ClearTimer(safeTimer);
	}
	bIsFinished = false;
	Super::EndPlay(EndPlayReason);
}

void AGGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGGameState, repairParts);
	DOREPLIFETIME(AGGameState, enemyKills);
	DOREPLIFETIME(AGGameState, remainingTimeSeconds);
	DOREPLIFETIME(AGGameState, elapsedTimeSeconds);
	DOREPLIFETIME(AGGameState, bTimerRunning);
	DOREPLIFETIME(AGGameState, bHaveTime);
	DOREPLIFETIME(AGGameState, bRaceFailed);
	DOREPLIFETIME(AGGameState, failureReason);
	DOREPLIFETIME(AGGameState, bIsFinished);
	DOREPLIFETIME(AGGameState, minSpeedThreshold);
}

int32 AGGameState::GetRepairParts() const
{
	return repairParts;
}

int32 AGGameState::GetEnemyKills() const
{
	return enemyKills;
}


void AGGameState::HandleEnemyDeath(int32 scrapPrice)
{
	PlusRepairParts(scrapPrice);
	IncrementEnemiesKills();
}

void AGGameState::PlayEnemyExplosion_Implementation(FVector_NetQuantize location)
{
	if (enemyExplosionSound && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, enemyExplosionSound, location);
	}
}

void AGGameState::Multicast_OnPlayerFinish_Implementation()
{
	if (finishSound && !bRaceFailed && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySound2D(this, finishSound);
	}
	RaceFinished = true;
	const FString CurrentPackage = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("names: %s, %s"), *CurrentPackage, *lastLevel.GetLongPackageName()));
	if (CurrentPackage != lastLevel.GetLongPackageName())
	{
		UGGIWhosDriving* gameInstance = GetGameInstance<UGGIWhosDriving>();
		gameInstance->CalculateMoneyOnFinish();
		OnPlayerFinish.Broadcast(false);
	}else
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Red, TEXT("COLLAR IS ACTIVATED"));
		OnPlayerFinish.Broadcast(true);
	}
}

void AGGameState::PlusRepairParts(int32 amount)
{
	repairParts += amount;
	if (repairParts < 0)
	{
		repairParts = 0;
	}
	OnResourcesInfoUpdate.Broadcast(repairParts);
}

void AGGameState::IncrementEnemiesKills()
{
	enemyKills++;
}

void AGGameState::StartRaceTimer()
{
	if (!HasAuthority() || !bUseRaceTimer)
	{
		return;
	}

	remainingTimeSeconds = timeBonusThresholdSeconds;
	elapsedTimeSeconds = 0.0f;
	bTimerRunning = true;
	bHaveTime = true;
	SetActorTickEnabled(true);
	ForceNetUpdate();
}

void AGGameState::StopRaceTimer()
{
	if (!HasAuthority())
	{
		return;
	}

	bTimerRunning = false;
	SetActorTickEnabled(false);
	ForceNetUpdate();
}

void AGGameState::SetFinish()
{
	bIsFinished = true;
	bIsInvalidDirection = false;
	HandleCollarDisable();
}

bool AGGameState::IsTimerRunning() const
{
	return bTimerRunning;
}

void AGGameState::Tick(float deltaTime)
{
	Super::Tick(deltaTime);

	if (!HasAuthority() || !bTimerRunning || !bUseRaceTimer)
	{
		return;
	}

	elapsedTimeSeconds += deltaTime;
	remainingTimeSeconds = FMath::Max(0.0f, timeBonusThresholdSeconds - elapsedTimeSeconds);

}

void AGGameState::HandleCollarActivate()
{
	if (bIsFinished || bCollarControlledByTutorial)
	{
		return;
	}

	if (!bIsCollarActivate)
	{
		bIsCollarActivate = true;
		StartBeepLoop();
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Red, TEXT("COLLAR IS ACTIVATED"));
		if (HasAuthority() && !GetWorldTimerManager().IsTimerActive(collarTimer))
		{
			GetWorldTimerManager().SetTimer(collarTimer, [this]()
				{
					if (AWhos_DrivingGameMode* gm = GetWorld()->GetAuthGameMode<AWhos_DrivingGameMode>())
					{
						gm->CheckCollarExploded();
					}
				}, collarDetonationTime, false);
		}
	}
}

void AGGameState::StartBeepLoop()
{
	if (!HasAuthority() || !beepSound)
	{
		return;
	}

	beepElapsed = 0.0f;
	lastBeepInterval = 1.0f;
	Multicast_PlayBeep();
	GetWorldTimerManager().SetTimer(beepTimer, this, &AGGameState::OnBeepTick, 1.0f, false);
}

void AGGameState::OnBeepTick()
{
	if (!bIsCollarActivate)
	{
		GetWorldTimerManager().ClearTimer(beepTimer);
		return;
	}

	beepElapsed += lastBeepInterval;
	Multicast_PlayBeep();
	float alpha = FMath::Clamp(beepElapsed / collarDetonationTime, 0.0f, 1.0f);
	lastBeepInterval = FMath::Lerp(1.0f, 0.1f, alpha);
	GetWorldTimerManager().SetTimer(beepTimer, this, &AGGameState::OnBeepTick, lastBeepInterval, false);
}

void AGGameState::StopBeepLoop()
{
	GetWorldTimerManager().ClearTimer(beepTimer);
}

void AGGameState::Multicast_PlayBeep_Implementation()
{
	if (beepSound)
	{
		UGameplayStatics::PlaySound2D(this, beepSound);
	}
}
void AGGameState::HandleCollarDisable()
{
	if (bIsInvalidDirection)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(collarTimer);
	bIsCollarActivate = false;
	StopBeepLoop();
	GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Purple, TEXT("COLLAR IS DISABLED"));
}

void AGGameState::HandleNewCheckpoint(int32 checkpointIndex)
{
	if (bCollarControlledByTutorial)
	{
		currentCheckpointIndex = checkpointIndex;
		bIsInvalidDirection = false;
		return;
	}

	if (currentCheckpointIndex > checkpointIndex)
	{
		bIsInvalidDirection = true;
		HandleCollarActivate();
	}
	else
	{
		bIsInvalidDirection = false;
	}
	currentCheckpointIndex = checkpointIndex;
	if(!enemySpawner)
	{
		SpawnSpawner();
	}
	if (!enemySpawner)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, FString::Printf(TEXT("NO SPAWNER")));
		return;
	}
	enemySpawner->SpawnWave_Implementation(checkpointIndex);
}
 
FText AGGameState::GetCurrentTimeText() const
{
	const int32 totalSeconds = FMath::CeilToInt(elapsedTimeSeconds);
	const int32 minutes = totalSeconds / 60;
	const int32 seconds = totalSeconds % 60;
	return FText::FromString(FString::Printf(TEXT("%02d:%02d"), minutes, seconds));
}

FText AGGameState::GetBonusTimeText() const
{
	const int32 totalSeconds = FMath::CeilToInt(timeBonusThresholdSeconds);
	const int32 minutes = totalSeconds / 60;
	const int32 seconds = totalSeconds % 60;
	return FText::FromString(FString::Printf(TEXT("%02d:%02d"), minutes, seconds));
}

void AGGameState::ActivateTutorialCollar()
{
	if (!bIsTutorial)
	{
		return;
	}
	GetWorldTimerManager().SetTimer(tutorialTimer, [this]()
		{
			bIsInvalidDirection = false;
			bCollarControlledByTutorial = false;
			bIsSafeTimeEnded = true;
			OnSafeTimerEnd.Broadcast();
			//HandleCollarActivate();
		}, 3.0f, false);
}

void AGGameState::SetRaceFailed(EGRaceFailureReason reason)
{
	if (!HasAuthority() || bRaceFailed)
	{
		return;
	}

	bRaceFailed = true;
	failureReason = reason;
	OnRep_RaceFailed();
	ForceNetUpdate();
}

void AGGameState::OnRep_RaceFailed()
{
	if (bRaceFailed)
	{
		if (failureSound && GetNetMode() != NM_DedicatedServer)
		{
			UGameplayStatics::PlaySound2D(this, failureSound);
		}
		OnRaceFailed.Broadcast(failureReason);
		RaceFinished = true;
	}
}

void AGGameState::ClearRaceFailed()
{
	if (!HasAuthority() || !bRaceFailed)
	{
		return;
	}
	bRaceFailed = false;
	failureReason = EGRaceFailureReason::None;
	OnRaceFailedCleared.Broadcast();
	ForceNetUpdate();
}

bool AGGameState::IsRaceFailed() const
{
	return bRaceFailed;
}

EGRaceFailureReason AGGameState::GetFailureReason() const
{
	return failureReason;
}