// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/GEnemySpawner.h"
#include "EngineUtils.h"
#include "GGIWhosDriving.h"
#include "HAL/IConsoleManager.h"



void AGEnemySpawner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGEnemySpawner, collectiveHp);
	DOREPLIFETIME(AGEnemySpawner, maxCollectiveHp);
	DOREPLIFETIME(AGEnemySpawner, wavesKilled);
	DOREPLIFETIME(AGEnemySpawner, lastCheckpoint);
}

// Called when the game starts or when spawned
void AGEnemySpawner::BeginPlay()
{
	wavesKilled = 0;
	lastCheckpoint = 0;
	Super::BeginPlay();
	TObjectPtr<UGGIWhosDriving> GI = GetWorld()->GetGameInstance<UGGIWhosDriving>();
	commonCarData = commonCarDataCoop;
	spawnerData = spawnerDataCoop;
	if (GI)
	{
		if (GI->singlePlayer)
		{
			commonCarData = commonCarDataSingle;
			spawnerData = spawnerDataSingle;
			UE_LOG(LogTemp, Error, TEXT("SWITCHING TO SINGLEPLAYER DA in enemy spawner"));
		}
	}
	if (spawnerData)
	{
		waves = spawnerData->waves;
		collectiveHp.SetNum(waves.Num());
		maxCollectiveHp.SetNum(waves.Num());
		spawnDistance = spawnerData->spawnDistance;
		commonCarPrice = spawnerData->commonCarPrice;
		busPrice = spawnerData->busPrice;
		presenceTable = spawnerData->presenceTable;
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("NO SPAWNER DATA"));
	}
	if (commonCarData)
	{
		roadWidth = commonCarData->roadWidth;
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("NO commonCar DATA"));
	}
	splineOwnerRef = Cast<AAGSplineActor>(UGameplayStatics::GetActorOfClass(GetWorld(), AAGSplineActor::StaticClass()));
	if (splineOwnerRef)
	{
		UE_LOG(LogTemp, Log, TEXT("YES ROAD SPLINE ON MAP"));
		splineComponent = splineOwnerRef->FindComponentByClass<USplineComponent>();
		if (!splineComponent) {
			UE_LOG(LogTemp, Error, TEXT("NO SPLINE FOUND IN ROAD SPLINE"));
		}
		else {
			UE_LOG(LogTemp, Log, TEXT("SPLINE FOUND IN ROAD SPLINE"));
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("NO ROAD SPLINE ON MAP"));
	}
	GetPlayerCarRef();
}

void AGEnemySpawner::GetPlayerCarRef()
{
	AActor* foundCar = UGameplayStatics::GetActorOfClass(GetWorld(), AGPlayerCar::StaticClass());
	AGPlayerCar* carReference = Cast<AGPlayerCar>(foundCar);

	if (carReference)
	{
		playerCarRef = carReference;
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Actor not found"));
	}
}

FTransform AGEnemySpawner::FindTransformToSpawn(int32 ind, int32 total)
{
	const FTransform defaultSpawnTransform(
		FRotator::ZeroRotator,          // identity rotation
		FVector::ZeroVector,  // location
		FVector::OneVector);
	if (!playerCarRef) 
	{
		GetPlayerCarRef();
	}
	if (!playerCarRef)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red, FString::Printf(TEXT("NO Car ref IN ENEMY SPAWNER")));
		return defaultSpawnTransform;
	}
	if (!splineComponent)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red, FString::Printf(TEXT("NO SPLINE IN ENEMY SPAWNER")));
		return defaultSpawnTransform;
	}


	const FVector playerLoc = playerCarRef->GetActorLocation();
	float playerDist = splineComponent->GetDistanceAlongSplineAtLocation(playerLoc, ESplineCoordinateSpace::World);
	FVector behindPlayer = splineComponent->GetLocationAtDistanceAlongSpline(playerDist - spawnDistance, ESplineCoordinateSpace::World);
	//GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, FString::Printf(TEXT("Behind player in %f, %f, %f"), behindPlayer.X, behindPlayer.Y, behindPlayer.Z));
	//GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, FString::Printf(TEXT("playerDist - spawnDistance %f"), playerDist - spawnDistance));

	// get dir and project onto X:Y plane
	FVector splineDirBehindPlayer = splineComponent->GetDirectionAtDistanceAlongSpline(playerDist - spawnDistance, ESplineCoordinateSpace::World);
	splineDirBehindPlayer = FVector::VectorPlaneProject(splineDirBehindPlayer, FVector::UpVector).GetSafeNormal();
	const FVector rightBehindPlayer = FVector::CrossProduct(FVector::UpVector, splineDirBehindPlayer).GetSafeNormal();

	// horizontal divergence

	// 3 is aproximate width of a car i can't be f***** to put it in DA
	float aproximateCarWidth = 3.0f;
	ind = FMath::Min(ind, total);
	float spawnAreaLength = (roadWidth * 2 - (total - 1) * aproximateCarWidth) / total;
	float spawnAreaLeftPoint = -roadWidth + spawnAreaLength * ind;
	float spawnAreaRightPoint = -roadWidth + spawnAreaLength * (ind+1)+ aproximateCarWidth*ind;
	float divergence = FMath::FRandRange(spawnAreaLeftPoint, spawnAreaRightPoint);
	FVector spawnPoint = behindPlayer + divergence * rightBehindPlayer;
	FRotator Rot = FRotationMatrix::MakeFromXZ(splineDirBehindPlayer, FVector::UpVector).Rotator();

	const FTransform spawnTransform(
		Rot,          // identity rotation
		spawnPoint,  // location
		FVector::OneVector);
	return spawnTransform;
}

void AGEnemySpawner::SpawnWave_Implementation(int32 waveIndex)
{
	if (waves.IsEmpty() || waveIndex < 0)
	{
		return;
	}

	lastCheckpoint = waveIndex;
	const int32 actualIndex = FMath::Min(waveIndex + wavesKilled, waves.Num() - 1);
	collectiveHp[actualIndex] = 0;
	maxCollectiveHp[actualIndex] = 0;

	// Legacy waves specify exact counts. An explicitly configured row with no
	// allowed enemies still means an empty wave.
	if (presenceTable.IsEmpty())
	{
		const int32 cars = enemyCarClass ? FMath::Max(0, waves[actualIndex]) : 0;
		const int32 buses = busCarClass && spawnerData->busWaves.IsValidIndex(actualIndex)
			? FMath::Max(0, spawnerData->busWaves[actualIndex]) : 0;
		const int32 total = cars + buses;
		for (int32 index = 0; index < total; ++index)
		{
			SpawnEnemy(index < cars ? enemyCarClass : busCarClass, index, total, actualIndex);
		}
		return;
	}

	int32 wavePoints = waves[actualIndex];
	const FSpawnPresenceRow& wavePresence = presenceTable.IsValidIndex(actualIndex)
		? presenceTable[actualIndex] : presenceTable.Last();
	TArray<TSubclassOf<AGNewCommoncar>> enemiesToSpawn;

	TArray<int32> spawnableEnemies;
	while (wavePoints >0)
	{	
		// constructing possible enemies
		spawnableEnemies.Empty();
		if (wavePresence.commonCarPresence && enemyCarClass && commonCarPrice > 0 && wavePoints >= commonCarPrice)
		{
			spawnableEnemies.Add(commonCarPrice);
		}
		if (wavePresence.busPresence && busCarClass && busPrice > 0 && wavePoints >= busPrice)
		{
			spawnableEnemies.Add(busPrice);
		}
		// randoming a price
		if (spawnableEnemies.IsEmpty())
		{
			break;
		}
		int32 enemyPrice = spawnableEnemies[FMath::RandRange(0, spawnableEnemies.Num()-1)];
		if (enemyPrice==commonCarPrice)
		{
			enemiesToSpawn.Add(enemyCarClass);
		}
		else if (enemyPrice == busPrice)
		{
			enemiesToSpawn.Add(busCarClass);
		}
		wavePoints -= enemyPrice;
	}

	const int32 total = enemiesToSpawn.Num();
	for (int32 i =0; i< total; i++)
	{
		SpawnEnemy(enemiesToSpawn[i], i, total, actualIndex);
	}
}

void AGEnemySpawner::SpawnEnemy(TSubclassOf<AGNewCommoncar> carClass, int32 ind, int32 total, int32 waveIndex)
{
	if (total<1)
	{
		return;
	}
	const FTransform SpawnTransform = FindTransformToSpawn(ind, total);

	FActorSpawnParameters Params;
	Params.Name = TEXT("enemy spawner");
	Params.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Requested;  // avoid a crash if "test" is taken
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	TObjectPtr<AGNewCommoncar> enemy = GetWorld()->SpawnActor<AGNewCommoncar>(carClass, SpawnTransform, Params);
	if (!IsValid(enemy))
	{
		return;
	}
	if (waveIndex == INDEX_NONE)
	{
		enemy->myWaveNumber = 0;
		return;
	}

	enemy->OnDamaged.AddDynamic(this, &AGEnemySpawner::HandleEnemyDamaged);
	enemy->myWaveNumber = waveIndex;
	collectiveHp[waveIndex] += enemy->GetMaxHp();
	maxCollectiveHp[waveIndex] += enemy->GetMaxHp();
}



void AGEnemySpawner::HandleEnemyDamaged_Implementation(float damageAmount, int32 waveNumber)
{
	int32 actualIndex = FMath::Min(waveNumber, waves.Num()-1);
	bool thresholdBreached = collectiveHp[actualIndex] / maxCollectiveHp[actualIndex] > 0.5 && (collectiveHp[actualIndex]- damageAmount)/maxCollectiveHp[actualIndex] <= 0.5;
	collectiveHp[actualIndex] -= damageAmount;
	if (thresholdBreached && lastCheckpoint==waveNumber)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, FString::Printf(TEXT("HALF WAVE KILLED, SPAWNING")));
		wavesKilled++;
		SpawnWave(lastCheckpoint);
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, FString::Printf(TEXT("WAVE Damaged %f/%f"), collectiveHp[actualIndex], maxCollectiveHp[actualIndex]));
	}
}
