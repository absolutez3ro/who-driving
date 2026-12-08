// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "GSaveGameGameplay.generated.h"

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGSaveGameGameplay : public USaveGame
{
	GENERATED_BODY()
	

public:
	UGSaveGameGameplay();

	UPROPERTY(BlueprintReadOnly, Category = "Basic")
	bool bIsFirstLaunch = true;
};
