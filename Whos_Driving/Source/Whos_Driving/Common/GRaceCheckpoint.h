// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TriggerBox.h"
#include "GRaceCheckpoint.generated.h"

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API AGRaceCheckpoint : public ATriggerBox
{
	GENERATED_BODY()
	
public:
	AGRaceCheckpoint();

protected:
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly)
	int32 checkpointIndex = 0;
	UFUNCTION()
	virtual void OnComponentBeginOverlap(UPrimitiveComponent* OverlappingComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, 
	bool bFromSweep, const FHitResult& SweepResult);
};
