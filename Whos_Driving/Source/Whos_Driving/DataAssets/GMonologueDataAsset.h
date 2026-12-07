// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GMonologueDataAsset.generated.h"

USTRUCT(BlueprintType)
struct FMonologueMessage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Text;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float DisplayDurationSeconds = 0.0f;
};

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGMonologueDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()
	
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FMonologueMessage> Messages;
};
