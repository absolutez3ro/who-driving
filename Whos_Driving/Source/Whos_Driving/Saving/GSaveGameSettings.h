// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Whos_DrivingCharacter.h"
#include "GameFramework/SaveGame.h"
#include "GSaveGameSettings.generated.h"

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGSaveGameSettings : public USaveGame
{
	GENERATED_BODY()
	
public:
	UPROPERTY(BlueprintReadWrite)
	TEnumAsByte<EWindowMode::Type> fullScreen= EWindowMode::WindowedFullscreen;
	UPROPERTY(BlueprintReadWrite)
	FIntPoint windowedResolution = FIntPoint(1280, 720);
	UPROPERTY(BlueprintReadWrite)
	FIntPoint fullScreenResolution = FIntPoint(1920, 1080);
	UPROPERTY(BlueprintReadOnly)
	float sensetivity = 1.0f;
	UPROPERTY(BlueprintReadOnly)
	float masterVolume = 1.0f;
	UPROPERTY(BlueprintReadOnly)
	float musicVolume = 1.0f;
	UPROPERTY(BlueprintReadOnly)
	float sfxVolume = 1.0f;
	UPROPERTY(BlueprintReadOnly)
	int32 generalScalabilityLevel = 2;
};

