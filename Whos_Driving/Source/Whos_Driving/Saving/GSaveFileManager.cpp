// Fill out your copyright notice in the Description page of Project Settings.


#include "Saving/GSaveFileManager.h"
#include "GGIWhosDriving.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/GameUserSettings.h"
#include "GSaveGameGameplay.h"

void UGSaveFileManager::LoadGameSettingsData()
{
	if (UGameplayStatics::DoesSaveGameExist(gameSettingsSlot, 0))
	{

		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT(" gameSettings Exists"));
		}
		gameSettings = Cast<UGSaveGameSettings>(UGameplayStatics::LoadGameFromSlot(gameSettingsSlot, 0));
	}
	else
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT("gameSettings doesn't exists"));
		}
		// hell if i know why does it need a cast
		gameSettings = Cast<UGSaveGameSettings>(UGameplayStatics::CreateSaveGameObject(UGSaveGameSettings::StaticClass()));
	}
	ApplySaveSettingsData();
}

void UGSaveFileManager::SaveGameSettingsData()
{
	UGameplayStatics::SaveGameToSlot(gameSettings, gameSettingsSlot, 0);
}

void UGSaveFileManager::ApplySaveSettingsData()
{

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT("Applying change"));
	}
	UGameUserSettings* settings = UGameUserSettings::GetGameUserSettings();
	settings->SetFullscreenMode(gameSettings->fullScreen);
	settings->SetOverallScalabilityLevel(gameSettings->generalScalabilityLevel);
	switch (gameSettings->fullScreen)
	{
	case EWindowMode::Fullscreen:
		settings->SetScreenResolution(gameSettings->fullScreenResolution);
		break;

	case EWindowMode::Windowed:
		settings->SetScreenResolution(gameSettings->windowedResolution);
		break;
	case EWindowMode::WindowedFullscreen:
		break;
	}
	settings->ApplySettings(false);
	SaveGameSettingsData();
}


void UGSaveFileManager::Initialize(FSubsystemCollectionBase& Collection)
{
	LoadGameSettingsData();
	LoadGameGameplayData();
}

void UGSaveFileManager::LoadGameGameplayData()
{
	if (UGameplayStatics::DoesSaveGameExist(gameplaySaveSlot, 0))
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Black, TEXT("Gameplay Save exist"));
		gameplaySave = Cast<UGSaveGameGameplay>(UGameplayStatics::LoadGameFromSlot(gameplaySaveSlot, 0));
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Black, TEXT("Gameplay Save doesn't exist"));
		gameplaySave = Cast<UGSaveGameGameplay>(UGameplayStatics::CreateSaveGameObject(UGSaveGameGameplay::StaticClass()));
	}

	if (UGGIWhosDriving* GI = Cast<UGGIWhosDriving>(GetGameInstance()))
	{
		GI->SetFirstLaunchFlag(gameplaySave->bIsFirstLaunch);
	}
}

void UGSaveFileManager::SaveGameGameplayData()
{
	if (!gameplaySave)
	{
		return;
	}

	UGameplayStatics::SaveGameToSlot(gameplaySave, gameplaySaveSlot, 0);
}

void UGSaveFileManager::SetFullScreen(TEnumAsByte<EWindowMode::Type> newMode)
{
	gameSettings->fullScreen = newMode;
	ApplySaveSettingsData();
}


TArray<FIntPoint> UGSaveFileManager::GetResolutions()
{
	TArray<FIntPoint> Resolutions;
	switch(gameSettings->fullScreen)
	{
	case EWindowMode::Fullscreen:
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
		break;

	case EWindowMode::Windowed:
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
		break;
	case EWindowMode::WindowedFullscreen:
		break;
	}
	return Resolutions;
}

void UGSaveFileManager::SetResolution(FIntPoint newRes)
{
	switch (gameSettings->fullScreen)
	{
	case EWindowMode::Fullscreen:
		gameSettings->fullScreenResolution= newRes;
		break;

	case EWindowMode::Windowed:
		gameSettings->windowedResolution = newRes;
		break;
	case EWindowMode::WindowedFullscreen:
		break;
	}
	ApplySaveSettingsData();
}
void UGSaveFileManager::SetSensetivity(float newSensetivity)
{
	gameSettings->sensetivity = newSensetivity;
	UGameInstance* GI = GetGameInstance();
	if (GI)
	{
		AGPlayerController* PC = Cast<AGPlayerController>(GI->GetFirstLocalPlayerController());
		if (PC)
		{
			AWhos_DrivingCharacter* character = PC->GetChar();
			character->SetSensetivity(gameSettings->sensetivity);
		}
	}
	SaveGameSettingsData();
}

void UGSaveFileManager::SetMasterVolume(float newMasterVolume)
{
	UGGIWhosDriving* GI = Cast<UGGIWhosDriving>(GetGameInstance());
	if (GI)
	{
		gameSettings->masterVolume = newMasterVolume;
		GI->GetAudioManager()->SetMasterVolume(newMasterVolume);
	}
	SaveGameSettingsData();
}

void UGSaveFileManager::SetMusicVolume(float newMusicVolume)
{
	UGGIWhosDriving* GI = Cast<UGGIWhosDriving>(GetGameInstance());
	if (GI)
	{
		gameSettings->masterVolume = newMusicVolume;
		GI->GetAudioManager()->SetMusicVolume(newMusicVolume);
	}
	SaveGameSettingsData();
}
void UGSaveFileManager::SetSFXVolume(float newSFXVolume)
{
	UGGIWhosDriving* GI = Cast<UGGIWhosDriving>(GetGameInstance());
	if (GI)
	{
		gameSettings->masterVolume = newSFXVolume;
		GI->GetAudioManager()->SetSFXVolume(newSFXVolume);
	}
	SaveGameSettingsData();
}

void UGSaveFileManager::SetGraphicQuality(int32 newScalability)
{
	gameSettings->generalScalabilityLevel = newScalability;
	ApplySaveSettingsData();
}



void UGSaveFileManager::MarkTutorialCompleted()
{
	if (!gameplaySave)
	{
		return;
	}

	gameplaySave->bIsFirstLaunch = false;
	if (UGGIWhosDriving* GI = Cast<UGGIWhosDriving>(GetGameInstance()))
	{
		GI->SetFirstLaunchFlag(false);
	}

	SaveGameGameplayData();
}
