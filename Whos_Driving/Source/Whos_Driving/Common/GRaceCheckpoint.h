// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TriggerBox.h"
#include "GRaceCheckpoint.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCheckpointAchieve, int32, checkpointIndex);

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API AGRaceCheckpoint : public ATriggerBox
{
	GENERATED_BODY()
	
public:
	AGRaceCheckpoint();

	UPROPERTY(BlueprintAssignable)
	FOnCheckpointAchieve OnCheckpointAchieve;

	UFUNCTION(BlueprintPure)
	bool IsCheckpointForTutorial() const 
	{
		return bIsTutorialCheckpoint;
	}

protected:
	void BeginPlay() override;
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly)
	int32 checkpointIndex = 0;
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly)
	bool bIsTutorialCheckpoint = false;
	UFUNCTION()
	virtual void OnComponentBeginOverlap(UPrimitiveComponent* OverlappingComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, 
	bool bFromSweep, const FHitResult& SweepResult);
};
