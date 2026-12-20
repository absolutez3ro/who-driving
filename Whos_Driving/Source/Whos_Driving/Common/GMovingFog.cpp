// Fill out your copyright notice in the Description page of Project Settings.


#include "Common/GMovingFog.h"
#include "AI/AGSplineActor.h"
#include "Components/SplineComponent.h"
#include "GGIWhosDriving.h"
#include "GPlayerCar.h"


AGMovingFog::AGMovingFog()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AGMovingFog::BeginPlay()
{
	Super::BeginPlay();
	TObjectPtr<AAGSplineActor>  splineRef = Cast<AAGSplineActor>(UGameplayStatics::GetActorOfClass(GetWorld(), AAGSplineActor::StaticClass()));
	if (splineRef)
	{
		UE_LOG(LogTemp, Log, TEXT("YES ROAD SPLINE ON MAP"));
		splineComponent = splineRef->FindComponentByClass<USplineComponent>();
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

	TObjectPtr<UGGIWhosDriving> GI = GetWorld()->GetGameInstance<UGGIWhosDriving>();
	spawnerData = spawnerDataCoop;
	if (GI)
	{
		if (GI->singlePlayer)
		{
			spawnerData = spawnerDataSingle;
			UE_LOG(LogTemp, Log, TEXT("SWITCHING TO SINGLEPLAYER DA in FOG"));
		}
	}
	if (spawnerData)
	{
		distanceFromPlayer = spawnerData->spawnDistance;
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("NO SPAWNER DATA"));
	}

}


// Called every frame
void AGMovingFog::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	MoveFog();
}

void AGMovingFog::MoveFog_Implementation() {
	float carDistance = splineComponent->GetDistanceAlongSplineAtLocation(playerRef->GetActorLocation(), ESplineCoordinateSpace::World);
	FVector newLoc;
	FRotator newRot;
	if (carDistance< distanceFromPlayer)
	{
		FVector splineDir = FVector::VectorPlaneProject(splineComponent->GetDirectionAtSplinePoint(0, ESplineCoordinateSpace::World), FVector::UpVector).GetSafeNormal();
		FVector splineLoc = splineComponent->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::World);
		newLoc = splineLoc - splineDir * distanceFromPlayer;
		newRot = splineDir.IsNearlyZero() ? GetActorRotation() : splineDir.Rotation();
	}
	else
	{
		newLoc = splineComponent->GetLocationAtDistanceAlongSpline(carDistance- distanceFromPlayer, ESplineCoordinateSpace::World);
		FVector splineDir = FVector::VectorPlaneProject(splineComponent->GetDirectionAtDistanceAlongSpline(carDistance-distanceFromPlayer, ESplineCoordinateSpace::World), FVector::UpVector).GetSafeNormal();
		newRot = splineDir.IsNearlyZero() ? GetActorRotation() : splineDir.Rotation();
	}
	SetActorLocation(newLoc);
	SetActorRotation(newRot);
	//GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red, FString::Printf(TEXT("newLoc: %f, %f, %f"), newLoc.X, newLoc.Y, newLoc.Z));
}