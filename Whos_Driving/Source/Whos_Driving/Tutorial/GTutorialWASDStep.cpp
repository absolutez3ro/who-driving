// Fill out your copyright notice in the Description page of Project Settings.


#include "Tutorial/GTutorialWASDStep.h"
#include "Kismet/GameplayStatics.h"
#include "GRaceCheckpoint.h"

void UGTutorialWASDStep::StartStep(AGTutorialManager* manager)
{
	Super::StartStep(manager);

	TArray<AActor*> checkpoints;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AGRaceCheckpoint::StaticClass(), checkpoints);
	for (AActor* actor : checkpoints)
	{
		if (AGRaceCheckpoint* checkpoint = Cast<AGRaceCheckpoint>(actor))
		{
			if (checkpoint->IsCheckpointForTutorial())
			{
				checkpoint->OnCheckpointAchieve.AddDynamic(this, &UGTutorialWASDStep::OnCheckpointReached);
			}
		}
	}
}

void UGTutorialWASDStep::EndStep()
{
	TArray<AActor*> checkpoints;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AGRaceCheckpoint::StaticClass(), checkpoints);
	for (AActor* actor : checkpoints)
	{
		if (AGRaceCheckpoint* checkpoint = Cast<AGRaceCheckpoint>(actor))
		{
			if (checkpoint->IsCheckpointForTutorial())
			{
				checkpoint->OnCheckpointAchieve.RemoveAll(this);
			}
		}
	}

	Super::EndStep();
}

void UGTutorialWASDStep::OnCheckpointReached(int32 checkpointIndex)
{
	CompleteStep();
}
