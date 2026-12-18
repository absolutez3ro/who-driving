// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Saving/GSaveGameSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Common/GPlayerController.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GSaveFileManager.generated.h"

class AGPlayerController;
class UGSaveGameGameplay;
UCLASS(BlueprintType)
class WHOS_DRIVING_API UGSaveFileManager : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	UPROPERTY(Transient, BlueprintReadWrite, Category = "save")
	TObjectPtr<UGSaveGameSettings> gameSettings;
	UPROPERTY(BlueprintReadWrite, Category = "save")
	FString gameSettingsSlot = "GameSettings";
	UPROPERTY(Transient, BlueprintReadWrite, Category = "save")
	TObjectPtr<UGSaveGameGameplay> gameplaySave;
	UPROPERTY(BlueprintReadWrite, Category = "save")
	FString gameplaySaveSlot = "GameGameplay";
	UFUNCTION(BlueprintCallable, Category = "save")
	void ApplySaveSettingsData();
	void Initialize(FSubsystemCollectionBase& Collection) override;
	UFUNCTION(BlueprintCallable, Category = "save")
	void SetFullScreen(TEnumAsByte<EWindowMode::Type> newMode);

	UFUNCTION(BlueprintCallable, Category = "save")
	void SetGraphicQuality(int32 newScalability);
	UFUNCTION(BlueprintPure, Category = "save")
	TArray<FIntPoint> GetResolutions();
	UFUNCTION(BlueprintCallable, Category = "save")
	void SetResolution(FIntPoint newRes);
	UFUNCTION(BlueprintCallable, Category = "save")
	void SetSensetivity(float newSensetivity);

	UFUNCTION(BlueprintCallable, Category = "save")
	void SetMasterVolume(float newMasterVolume);
	UFUNCTION(BlueprintCallable, Category = "save")
	void SetMusicVolume(float newMusicVolume);
	UFUNCTION(BlueprintCallable, Category = "save")
	void SetSFXVolume(float newSFXVolume);
	UFUNCTION(BlueprintCallable, Category = "save")
	void MarkTutorialCompleted();
private:
	void LoadGameSettingsData();
	void SaveGameSettingsData();
	void LoadGameGameplayData();
	void SaveGameGameplayData();

};
