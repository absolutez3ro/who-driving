// Fill out your copyright notice in the Description page of Project Settings.


#include "GRaceCheckpoint.h"
#include "Components/BoxComponent.h"
#include "GPlayerCar.h"

AGRaceCheckpoint::AGRaceCheckpoint()
{
	GetCollisionComponent()->SetGenerateOverlapEvents(true);
	GetCollisionComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetCollisionComponent()->SetCollisionResponseToAllChannels(ECR_Overlap);

	GetCollisionComponent()->OnComponentBeginOverlap.AddDynamic(this, &AGRaceCheckpoint::OnComponentBeginOverlap);
}

void AGRaceCheckpoint::OnComponentBeginOverlap(UPrimitiveComponent* OverlappingComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
												int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (AGPlayerCar* car = Cast<AGPlayerCar>(OtherActor))
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Black, FString::Printf(TEXT("CHECKPOINT: %d"), checkpointIndex));
	}
}