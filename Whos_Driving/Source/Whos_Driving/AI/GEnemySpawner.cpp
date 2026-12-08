// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/GEnemySpawner.h"
#include "EngineUtils.h"
#include "GGIWhosDriving.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogEnemySpawner, Log, All);

#if !UE_BUILD_SHIPPING
namespace
{
	constexpr int32 spawnerMostBusesAtOnce = 6;

	void SpawnBusesFromConsole(const TArray<FString>& arguments, UWorld* world)
	{
		TActorIterator<AGEnemySpawner> spawner(world);
		if (!world || !spawner)
		{
			UE_LOG(LogEnemySpawner, Warning, TEXT("wd.AI.SpawnBus: there is no enemy spawner on this map"));
			return;
		}

		const int32 count = arguments.IsEmpty() ? 1 : FCString::Atoi(*arguments[0]);
		spawner->SpawnBuses(FMath::Clamp(count, 1, spawnerMostBusesAtOnce));
	}

	FAutoConsoleCommandWithWorldAndArgs spawnBusCommand(
		TEXT("wd.AI.SpawnBus"),
		TEXT("Development, server only: puts BUS-IK on the road behind the player car. Usage: wd.AI.SpawnBus [count]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SpawnBusesFromConsole));
}
#endif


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
		busWaves = spawnerData->busWaves;
		collectiveHp.SetNum(waves.Num());
		maxCollectiveHp.SetNum(waves.Num());
		spawnDistance = spawnerData->spawnDistance;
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
	lastCheckpoint = waveIndex;
	int32 actualIndex = FMath::Min(waveIndex + wavesKilled, waves.Num()-1);
	collectiveHp[actualIndex]=0;
	maxCollectiveHp[actualIndex] = 0;
	int32 waveSize = 1;
	if (waves.IsValidIndex(actualIndex))
	{
		waveSize = waves[actualIndex];
	}
	else
	{
		if (waves.Num() != 0)
		{
			waveSize = waves.Last();
		}
	}
	const int32 busCount = busCarClass && busWaves.IsValidIndex(actualIndex) ? FMath::Max(busWaves[actualIndex], 0) : 0;
	const int32 total = waveSize + busCount;
	for (int32 i =0; i< waveSize; i++)
	{
		SpawnEnemy(enemyCarClass, i, total, actualIndex);
	}

	for (int32 i = 0; i < busCount; i++)
	{
		SpawnEnemy(busCarClass, waveSize + i, total, actualIndex);
	}
}

void AGEnemySpawner::SpawnBuses(int32 count)
{
	if (!HasAuthority() || !busCarClass)
	{
		UE_LOG(LogEnemySpawner, Warning, TEXT("BUS-IK is spawned on the server, by a spawner that has its Bus Car Class set"));
		return;
	}

	for (int32 i = 0; i < count; i++)
	{
		SpawnEnemy(busCarClass, i, count, INDEX_NONE);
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
