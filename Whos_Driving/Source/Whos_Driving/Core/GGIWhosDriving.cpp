// Fill out your copyright notice in the Description page of Project Settings.


#include "GGIWhosDriving.h"
#include "GGameState.h"
#include "GPlayerCar.h"
#include "GEconomicDataAsset.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GPlayerController.h"
#include "Engine/NetDriver.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "GVehicleModuleComponent.h"
#include "Widgets/SViewport.h"
#include "GAudioManagerSubsystem.h"



bool UGGIWhosDriving::IsSteamClientRunning() const
{
#if PLATFORM_WINDOWS
	return FPlatformProcess::IsApplicationRunning(TEXT("steam.exe"));
#else
	return false;
#endif
}


void UGGIWhosDriving::Init()
{
	Super::Init();
	LoadEconomicData();
	LoadGameSettingsData();
	ApplySaveSettingsData();
	
	if (GEngine)
	{
		GEngine->OnNetworkFailure().AddUObject(this, &UGGIWhosDriving::HandleNetworkFailure);
		GEngine->OnTravelFailure().AddUObject(this, &UGGIWhosDriving::HandleTravelFailure);
	}
	if (IsSteamClientRunning()){
		if (IOnlineSubsystem* steamSubsystem = IOnlineSubsystem::Get(FName(TEXT("Steam"))))
		{
			IOnlineSessionPtr sessionInterface = steamSubsystem->GetSessionInterface();
			if (sessionInterface.IsValid())
			{
				inviteAcceptedDelegateHandle = sessionInterface->AddOnSessionUserInviteAcceptedDelegate_Handle(FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &UGGIWhosDriving::OnSessionUserInviteAccepted));
			}
			else
			{
				useSteam = false;
				GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("SESSION INTERFACE INVALID")));
			}
		}
		else
		{
			useSteam = false;
			GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Yellow, FString::Printf(TEXT("WARNING. No online subsystem steam found. You CAN'T accept invites/host steam sessions.")));
		}
	}
	else
	{
		useSteam = false;
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Yellow, FString::Printf(TEXT("WARNING. Steam not running. You CAN'T accept invites/host steam sessions.")));
	}

	if (UGAudioManagerSubsystem* audioManager = GetSubsystem<UGAudioManagerSubsystem>())
	{
		audioManager->ConfigureMixer(soundMix, masterClass, musicClass, SFXClass);
		audioManager->SetMusicAssets(menuMusic, chaseMusic);
	}
	ConfigureGameNetDriver();
}

void UGGIWhosDriving::Shutdown()
{
	if (IsSteamClientRunning())
	{
		if (IOnlineSubsystem* steamSubsystem = IOnlineSubsystem::Get(FName(TEXT("Steam"))))
		{
			IOnlineSessionPtr sessionInterface = steamSubsystem->GetSessionInterface();
			if (sessionInterface.IsValid())
			{
				sessionInterface->ClearOnSessionUserInviteAcceptedDelegate_Handle(inviteAcceptedDelegateHandle);
			}
		}
	}
	Super::Shutdown();
}

void UGGIWhosDriving::LoadGameSettingsData()
{
	if(UGameplayStatics::DoesSaveGameExist(gameSettingsSlot, 0))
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

void UGGIWhosDriving::SaveGameSettingsData()
{
	UGameplayStatics::SaveGameToSlot(gameSettings, gameSettingsSlot, 0);
}

void UGGIWhosDriving::ApplySaveSettingsData()
{

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT("Applying change"));
	}
	UGameUserSettings* settings = UGameUserSettings::GetGameUserSettings();
	settings->SetFullscreenMode(gameSettings->fullScreen);
	settings->ApplySettings(false);
	SaveGameSettingsData();
}

// configuration bullsh

void UGGIWhosDriving::ConfigureGameNetDriver()
{
	if (!GEngine || useSteam)
	{
		return; // keep Steam Sockets from the ini
	}

	static const FName ipDriverClass(TEXT("/Script/OnlineSubsystemUtils.IpNetDriver"));

	for (FNetDriverDefinition& definition : GEngine->NetDriverDefinitions)
	{
		if (definition.DefName == NAME_GameNetDriver)
		{
			definition.DriverClassName = ipDriverClass;
			definition.DriverClassNameFallback = ipDriverClass;
			UE_LOG(LogTemp, Warning, TEXT("No Steam: GameNetDriver switched to IpNetDriver"));
		}
	}
}

void UGGIWhosDriving::PrintNetDriver()
{
	const FString netDriver = GetNetDriverInfo();
	GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, netDriver);
}
void UGGIWhosDriving::HandleNetworkFailure(UWorld* world, UNetDriver* netDriver, ENetworkFailure::Type failureType, const FString& errorString)
{
	GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NetworkFailure: %s | %s"), ENetworkFailure::ToString(failureType), *errorString));
}

void UGGIWhosDriving::HandleTravelFailure(UWorld* world, ETravelFailure::Type failureType, const FString& errorString)
{
	GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red,
		FString::Printf(TEXT("TravelFailure: %s | %s"), ETravelFailure::ToString(failureType), *errorString));
}

FString UGGIWhosDriving::GetNetDriverInfo() const
{
	const UWorld* world = GetWorld();
	if (!world)
	{
		return TEXT("No world");
	}

	const UNetDriver* netDriver = world->GetNetDriver();
	if (!netDriver)
	{
		return TEXT("No NetDriver (standalone / not connected)");
	}

	return FString::Printf(TEXT("Class: %s | Name: %s | Role: %s"),
		*netDriver->GetClass()->GetName(),
		*netDriver->GetName(),
		netDriver->IsServer() ? TEXT("Server") : TEXT("Client"));
}

//HOST


void UGGIWhosDriving::HostSessionLAN(FString sessionName)
{
	GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT("Trying to create session..."));
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(FName(TEXT("NULL")));
	mySessionSystem = FName(TEXT("NULL"));
	if (onlineSubsystem)
	{
		IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
		if (sessionInterface.IsValid())
		{
			// Handle to track when the session is done creating
			createSessionDelegateHandle = sessionInterface->AddOnCreateSessionCompleteDelegate_Handle(
				FOnCreateSessionCompleteDelegate::CreateUObject(this, &UGGIWhosDriving::OnCreateSessionComplete));

			FOnlineSessionSettings sessionSettings;
			sessionSettings.bIsLANMatch = true;
			sessionSettings.bShouldAdvertise = true;
			sessionSettings.NumPublicConnections = 2;
			FOnlineSessionSetting serverNameSetting;
			FOnlineSessionSetting serverTypeSetting;
			sessionName += " (LAN)";
			serverNameSetting.Data.SetValue(sessionName);
			serverTypeSetting.Data.SetValue(static_cast<int32>(ESessionType::LAN));
			// MANDATORY: This makes the setting visible to clients during search
			serverNameSetting.AdvertisementType = EOnlineDataAdvertisementType::ViaOnlineServiceAndPing;
			serverTypeSetting.AdvertisementType = EOnlineDataAdvertisementType::ViaOnlineServiceAndPing;
			// Add to the settings map using a custom FName key
			sessionSettings.Settings.Add(FName(TEXT("CUSTOM_SERVER_NAME")), serverNameSetting);
			sessionSettings.Settings.Add(FName(TEXT("CUSTOM_SERVER_TYPE")), serverTypeSetting);
			if (!sessionInterface->CreateSession(0, NAME_GameSession, sessionSettings))
			{
				sessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(createSessionDelegateHandle);
				GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Failed to start session creation request!"));
			}
		}
	}
}

void UGGIWhosDriving::HostSessionSteam(FString sessionName, bool openUIAfter)
{
	GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT("Trying to create session..."));
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(FName(TEXT("Steam")));
	mySessionSystem = FName(TEXT("Steam"));
	if (onlineSubsystem)
	{
		IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
		if (sessionInterface.IsValid())
		{
			// Handle to track when the session is done creating
			createSessionDelegateHandle = sessionInterface->AddOnCreateSessionCompleteDelegate_Handle(
				FOnCreateSessionCompleteDelegate::CreateUObject(this, &UGGIWhosDriving::OnCreateSessionComplete));



			FOnlineSessionSettings sessionSettings;
			sessionSettings.bIsLANMatch = false;
			sessionSettings.bShouldAdvertise = true;
			sessionSettings.bUsesPresence = true;   // Required for Steam listen servers
			sessionSettings.bUseLobbiesIfAvailable = true;   // Use Steam lobbies
			sessionSettings.bAllowJoinInProgress = true;
			sessionSettings.bAllowJoinViaPresence = true;   // Join via Steam friends list / overlay
			sessionSettings.bIsDedicated = false;
			sessionSettings.NumPublicConnections = 2;
			FOnlineSessionSetting serverNameSetting;
			FOnlineSessionSetting serverTypeSetting;
			sessionName += " (Steam)";
			serverNameSetting.Data.SetValue(sessionName);
			serverTypeSetting.Data.SetValue(static_cast<int32>(ESessionType::Steam));
			// MANDATORY: This makes the setting visible to clients during search
			serverNameSetting.AdvertisementType = EOnlineDataAdvertisementType::ViaOnlineServiceAndPing;
			serverTypeSetting.AdvertisementType = EOnlineDataAdvertisementType::ViaOnlineServiceAndPing;
			// Add to the settings map using a custom FName key
			sessionSettings.Settings.Add(FName(TEXT("CUSTOM_SERVER_NAME")), serverNameSetting);
			sessionSettings.Settings.Add(FName(TEXT("CUSTOM_SERVER_TYPE")), serverTypeSetting);

			// Steam needs the hosting player's unique net id
			bool bStarted = false;
			const ULocalPlayer* localPlayer = GetWorld() ? GetWorld()->GetFirstLocalPlayerFromController() : nullptr;
			if (!localPlayer || !localPlayer->GetPreferredUniqueNetId().IsValid())
			{
				GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("No valid local player / net id (is Steam running?)"));
				bStarted = sessionInterface->CreateSession(0, NAME_GameSession, sessionSettings);

			}
			else
			{
				bStarted = sessionInterface->CreateSession(*localPlayer->GetPreferredUniqueNetId(), NAME_GameSession, sessionSettings);
			}

			if (!bStarted)
			{
				sessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(createSessionDelegateHandle);
				GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Failed to start session creation request!"));
				openUIAfterHosting = false;
			}
			openUIAfterHosting = openUIAfter;
		}
	}
}
void UGGIWhosDriving::HandleRaceFinish()
{
	//CalculateMoneyOnFinish();
}

int32 UGGIWhosDriving::GetMoneyFromTotal() const
{
	return moneyFromTotal;
}

int32 UGGIWhosDriving::GetMoneyFromKills() const
{
	return moneyFromKills;
}

int32 UGGIWhosDriving::GetMoneyFromRepairParts() const
{
	return moneyFromRepairParts;
}

int32 UGGIWhosDriving::GetMoneyFromTime() const
{
	return moneyFromTime;
}

void UGGIWhosDriving::LoadEconomicData()
{
	enemiesKillsToMoneyConversionRate = economicData->EnemiesKillsToMoneyConversionRate;
	partsToMoneyConversionRate = economicData->PartsToMoneyConversionRate;
	timeBonusMultiplier = economicData->TimeBonusMultiplier;
}

void UGGIWhosDriving::CalculateMoneyOnFinish()
{
	AGGameState* gameState = GetWorld()->GetGameState<AGGameState>();
	moneyFromKills = 0;
	moneyFromRepairParts = 0;
	moneyFromTime = 0;
	moneyFromTotal = 0;

	moneyFromKills = gameState->GetEnemyKills() * enemiesKillsToMoneyConversionRate;
	moneyFromRepairParts = gameState->GetRepairParts() * partsToMoneyConversionRate;
	moneyFromTime = (gameState->bHaveTime) ? ceil(gameState->remainingTime) * timeBonusMultiplier : 0.0f;
	moneyFromTotal += moneyFromKills + moneyFromRepairParts + moneyFromTime;
	PlusMoney(moneyFromTotal);
}

void UGGIWhosDriving::OnCreateSessionComplete(FName sessionName, bool bWasSuccessful)
{
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(mySessionSystem);
	if (onlineSubsystem)
	{
		IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
		if (sessionInterface.IsValid())
		{
			// 1. CLEAR THE DELEGATE (Crucial for cleanup)
			sessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(createSessionDelegateHandle);
		}
	}

	// 2. CHECK THE RESULT
	if (bWasSuccessful)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT("Session created!"));
		if (openUIAfterHosting) {
			ShowSteamInviteUI();
		}
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Session failed to create!"));
	}
}

//DESTROY

void UGGIWhosDriving::DestroySession()
{
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(mySessionSystem);
	if (onlineSubsystem)
	{
		IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
		if (sessionInterface.IsValid())
		{
			if (currentlyJoining) 
			{
				destroySessionDelegateHandle = sessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
					FOnDestroySessionCompleteDelegate::CreateUObject(this, &UGGIWhosDriving::OnDestroySessionBeforJoiningComplete));
			}else if(currentlyLeavingSession)
			{
				destroySessionDelegateHandle = sessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
					FOnDestroySessionCompleteDelegate::CreateUObject(this, &UGGIWhosDriving::OnDestroySessionWhileLeavingComplete));
			}
			else
			{
			destroySessionDelegateHandle = sessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
				FOnDestroySessionCompleteDelegate::CreateUObject(this, &UGGIWhosDriving::OnDestroySessionComplete));
			}

			if (!sessionInterface->DestroySession(NAME_GameSession))
			{
				if(currentlyLeavingSession)
				{
					currentlyLeavingSession = false;
					UGameplayStatics::OpenLevelBySoftObjectPtr(this, mainMenuLevel);
				}
				sessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(destroySessionDelegateHandle);
				GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("No session to destroy!"));
			}
		}
	}
}

void UGGIWhosDriving::OnDestroySessionComplete(FName sessionName, bool bWasSuccessful)
{
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(mySessionSystem);
	if (onlineSubsystem)
	{
		IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
		if (sessionInterface.IsValid())
		{
			sessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(destroySessionDelegateHandle);
		}
	}

	if (bWasSuccessful)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT("Session eliminated!"));
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Session NOT eliminated!"));
	}
}

void UGGIWhosDriving::OnDestroySessionBeforJoiningComplete(FName sessionName, bool bWasSuccessful)
{
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(mySessionSystem);
	if (onlineSubsystem)
	{
		IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
		if (sessionInterface.IsValid())
		{
			sessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(destroySessionDelegateHandle);
		}
	}
	if (bWasSuccessful)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT("Session eliminated!"));
		JoinSession(pendingInviteResult);
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Session NOT eliminated!"));
	}
}


void UGGIWhosDriving::OnDestroySessionWhileLeavingComplete(FName sessionName, bool bWasSuccessful)
{
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(mySessionSystem);
	if (onlineSubsystem)
	{
		IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
		if (sessionInterface.IsValid())
		{
			sessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(destroySessionDelegateHandle);
		}
	}
	if (bWasSuccessful)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT("Session eliminated!"));
		currentlyLeavingSession = false;
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, mainMenuLevel);
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Session NOT eliminated!"));
	}
}
//SEARCH

void UGGIWhosDriving::FindSessions()
{
	// OnComplete of find steam calls find lan and OnComplete of lan search calls OnFindSessionsComplete
	FindSteamSessions();
}

void UGGIWhosDriving::FindSteamSessions()
{
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(FName(TEXT("Steam")));
	if (onlineSubsystem)
	{
		IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
		if (sessionInterface.IsValid())
		{
			// 1. CREATE AND CONFIGURE SEARCH
			SteamSessionsFound = MakeShareable(new FOnlineSessionSearch());
			SteamSessionsFound->bIsLanQuery = false;
			SteamSessionsFound->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
			SteamSessionsFound->MaxSearchResults = 10000;
			// 2. BIND DELEGATE
			findSteamSessionsDelegateHandle = sessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
				FOnFindSessionsCompleteDelegate::CreateUObject(this, &UGGIWhosDriving::OnFindSteamSessionsComplete));

			bool bStarted = false;
			const ULocalPlayer* localPlayer = GetWorld() ? GetWorld()->GetFirstLocalPlayerFromController() : nullptr;
			if (localPlayer && localPlayer->GetPreferredUniqueNetId().IsValid())
			{
				bStarted = sessionInterface->FindSessions(*localPlayer->GetPreferredUniqueNetId(), SteamSessionsFound.ToSharedRef());
			}
			else
			{
				bStarted = sessionInterface->FindSessions(0, SteamSessionsFound.ToSharedRef());
			}
			// if starting failed unbind
			if (!bStarted)
			{
				sessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(findSteamSessionsDelegateHandle);
				GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Failed to start searching for sessions!"));
			}
		}
	}
}

void UGGIWhosDriving::FindLANSessions()
{
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(FName(TEXT("NULL")));
	if (onlineSubsystem)
	{
		IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
		if (sessionInterface.IsValid())
		{
			// 1. CREATE AND CONFIGURE SEARCH
			LANSessionsFound = MakeShareable(new FOnlineSessionSearch());
			LANSessionsFound->bIsLanQuery = true;
			LANSessionsFound->MaxSearchResults = 8;
			// 2. BIND DELEGATE
			findLANSessionsDelegateHandle = sessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
				FOnFindSessionsCompleteDelegate::CreateUObject(this, &UGGIWhosDriving::OnFindSessionsComplete));
			if (!sessionInterface->FindSessions(0, LANSessionsFound.ToSharedRef()))
			{
				sessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(findLANSessionsDelegateHandle);
				GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Failed to start searching for sessions!"));
			}
		}
	}
}

void UGGIWhosDriving::OnFindSteamSessionsComplete(bool bWasSuccessful)
{
	sessionsNames.Empty();
	sessionIndices.Empty();
	sessionTypes.Empty();
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(FName(TEXT("Steam")));
	if (onlineSubsystem)
	{
		IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
		if (sessionInterface.IsValid())
		{
			sessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(findSteamSessionsDelegateHandle);
		}
	}
	if (bWasSuccessful)
	{
		int32 amount= SteamSessionsFound->SearchResults.Num();
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Green, FString::Printf(TEXT("steam sessions found: %d"), amount));
		int32 sessionIndex = 0;
		for (const FOnlineSessionSearchResult& searchResult : SteamSessionsFound->SearchResults)
		{
			FString sessionName = TEXT("random_ahh_session");
			int32 sessionType = static_cast<int32>(ESessionType::LAN);
			const FName keyName = FName(TEXT("CUSTOM_SERVER_NAME"));
			const FName keyType = FName(TEXT("CUSTOM_SERVER_TYPE"));
			// 2. Look for this key in the result's settings map
			const FOnlineSessionSetting* settingName = searchResult.Session.SessionSettings.Settings.Find(keyName);
			const FOnlineSessionSetting* settingType = searchResult.Session.SessionSettings.Settings.Find(keyType);
			if (settingName && settingType)
			{
				// 3. Extract the data into our FString variable
				settingName->Data.GetValue(sessionName);
				settingType->Data.GetValue(sessionType);
				sessionIndices.Add(sessionIndex);
				sessionsNames.Add(sessionName);
				sessionTypes.Add(sessionType);
			}
			else
			{
				bool nameOK = (settingName == nullptr);
				bool typeOK = (settingType == nullptr);
				GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, FString::Printf(TEXT("Steam Session found! settingName %d settingType %d"), nameOK, typeOK));
			}
			sessionIndex++;
		}
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Steam Sessions NOT found!"));
	}
	FindLANSessions();
}

void UGGIWhosDriving::OnFindSessionsComplete(bool bWasSuccessful)
{
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(FName(TEXT("NULL")));
	if (onlineSubsystem)
	{
		IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
		if (sessionInterface.IsValid())
		{
			sessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(findLANSessionsDelegateHandle);
		}
	}
	if (bWasSuccessful)
	{
		int32 amount = LANSessionsFound->SearchResults.Num();
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Green, FString::Printf(TEXT("lan sessions found: %d"), amount));

		int32 sessionIndex = 0;
		for (const FOnlineSessionSearchResult& searchResult : LANSessionsFound->SearchResults)
		{
			const FOnlineSession& Session = searchResult.Session;

			FString ownerName = Session.OwningUserName;

			FString ownerId = Session.OwningUserId.IsValid()
				? Session.OwningUserId->ToString()
				: TEXT("<INVALID>");

			FString sessionId = searchResult.GetSessionIdStr();
			GEngine->AddOnScreenDebugMessage(
				-1,
				10.f,
				FColor::Magenta,
				FString::Printf(
					TEXT("Using Online Subsystem: %s"),
					*onlineSubsystem->GetSubsystemName().ToString()
				)
			);
			GEngine->AddOnScreenDebugMessage(
				-1,
				10.f,
				FColor::Yellow,
				FString::Printf(
					TEXT("Session ID: %s | Owner: '%s' | Owner ID: %s | Valid: %d | Info Valid: %d | LAN: %d"),
					*sessionId,
					*ownerName,
					*ownerId,
					searchResult.IsValid(),
					searchResult.IsSessionInfoValid(),
					Session.SessionSettings.bIsLANMatch
				)
			);

			// Print every setting actually received.
			for (const TPair<FName, FOnlineSessionSetting>& Pair :
				Session.SessionSettings.Settings)
			{
				GEngine->AddOnScreenDebugMessage(
					-1,
					10.f,
					FColor::Cyan,
					FString::Printf(
						TEXT("Setting: %s | Value: %s | Advertisement: %d"),
						*Pair.Key.ToString(),
						*Pair.Value.Data.ToString(),
						static_cast<int32>(Pair.Value.AdvertisementType)
					)
				);
			}
			FString sessionName = TEXT("random_ahh_session");
			int32 sessionType = static_cast<int32>(ESessionType::LAN);
			const FName keyName = FName(TEXT("CUSTOM_SERVER_NAME"));
			const FName keyType = FName(TEXT("CUSTOM_SERVER_TYPE"));
			// 2. Look for this key in the result's settings map
			const FOnlineSessionSetting* settingName = searchResult.Session.SessionSettings.Settings.Find(keyName);
			const FOnlineSessionSetting* settingType = searchResult.Session.SessionSettings.Settings.Find(keyType);
			if (settingName && settingType)
			{
				// 3. Extract the data into our FString variable
				settingName->Data.GetValue(sessionName);
				settingType->Data.GetValue(sessionType);
				sessionIndices.Add(sessionIndex);
				sessionsNames.Add(sessionName);
				sessionTypes.Add(sessionType);
			}
			else
			{
				bool nameOK = (settingName == nullptr);
				bool typeOK = (settingType == nullptr);
				GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, FString::Printf(TEXT("Lan Sessions found! settingName %d settingType %d"), nameOK, typeOK));
			}
			sessionIndex++;
		}
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Sessions NOT found!"));
	}
		OnSessionsFound.Broadcast(sessionsNames, sessionTypes);
}

//JOIN

bool UGGIWhosDriving::JoinSession(const FOnlineSessionSearchResult& sessionToJoin)
{
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(mySessionSystem);
	if (!onlineSubsystem)
	{
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Red, TEXT("ONLINE SUBSYSTEM INVALID"));
		return false;
	}

	IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
	if (!sessionInterface.IsValid())
	{
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Red, TEXT("SESSION INTERFACE INVALID"));
		return false;
	}


	joinSessionDelegateHandle = sessionInterface->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateUObject(this, &UGGIWhosDriving::OnJoinSessionComplete));

	bool bStarted = false;
	const ULocalPlayer* localPlayer = GetWorld() ? GetWorld()->GetFirstLocalPlayerFromController() : nullptr;
	if (!localPlayer || !localPlayer->GetPreferredUniqueNetId().IsValid())
	{
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Red, TEXT("No valid local player / net id (is Steam running?)"));
		bStarted = sessionInterface->JoinSession(0, NAME_GameSession, sessionToJoin);
	}
	else
	{
		bStarted = sessionInterface->JoinSession(*localPlayer->GetPreferredUniqueNetId(), NAME_GameSession, sessionToJoin);
	}
	if (!bStarted)
	{
		sessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(joinSessionDelegateHandle);
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Session could not be joined to!"));
		currentlyJoining = false;
		return false;
	}
	GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::White, TEXT("JOINING"));
	return true;
}

bool UGGIWhosDriving::JoinSessionByIndex(int32 sessionIndex, int32 type)
{
	TSharedPtr<FOnlineSessionSearch> sessions;
	FName subsystemToUse;
	if (sessionsNames.Num()!= sessionIndices.Num() || sessionsNames.Num() != sessionTypes.Num())
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("sessionsNames, sessionsIndices and sessionsTypes do NOT have same size"));
		return false;
	}
	if (type == static_cast<int32>(ESessionType::LAN)) 
	{
		mySessionSystem = FName(TEXT("NULL"));
		sessions = LANSessionsFound;
	}
	else
	{
		mySessionSystem = FName(TEXT("Steam"));
		sessions = SteamSessionsFound;
	}
	if (sessions.IsValid())
	{
		const TArray<FOnlineSessionSearchResult>& searchResults = sessions->SearchResults;
		if (!sessionIndices.IsValidIndex(sessionIndex))
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("sessionIndex too big"));
			return false;
		}
		if (!searchResults.IsValidIndex(sessionIndices[sessionIndex]))
		{
			return false;
			GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Red, TEXT("!searchResults.IsValidIndex(sessionIndices[sessionIndex])"));
		}
		const FOnlineSessionSearchResult& sessionToJoin = searchResults[sessionIndices[sessionIndex]];
		bool success= JoinSession(sessionToJoin);
		return success;

	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Red, TEXT("SESSIONS FOUND INVALID"));
		return false;
	}
}

void UGGIWhosDriving::PlusMoney(int32 amount)
{
	moneyCount += amount;
	if (moneyCount < 0)
	{
		moneyCount = 0;
	}
	OnMoneyChanged.Broadcast(moneyCount);
}

void UGGIWhosDriving::OnJoinSessionComplete(FName sessionName, EOnJoinSessionCompleteResult::Type result)
{
	IOnlineSubsystem* onlineSubsystem = IOnlineSubsystem::Get(mySessionSystem);
	if (!onlineSubsystem)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("ONLINE SUBSISTEM INVALID!"));
		return;
	}


	IOnlineSessionPtr sessionInterface = onlineSubsystem->GetSessionInterface();
	if (sessionInterface.IsValid())
	{
		sessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(joinSessionDelegateHandle);
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("sessionInterface INVALID!"));
		return;
	}
	if (result == EOnJoinSessionCompleteResult::Success)
	{
		FString connectString;

		if (sessionInterface->GetResolvedConnectString(sessionName, connectString))
		{
			APlayerController* playerController = GetFirstLocalPlayerController();

			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Green, FString::Printf(TEXT("address to connect to: %s"), *connectString));
			if (playerController)
			{
				playerController->ClientTravel(connectString, TRAVEL_Absolute);
			}
		}
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Green, TEXT("Session joined!"));
	}
	else
	{
		currentlyJoining = false;
		OnJoiningFailed.Broadcast();
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Red, TEXT("Session NOT joined!"));
	}
}

//INVITE

void UGGIWhosDriving::OnSessionUserInviteAccepted(const bool bWasSuccessful, const int32 controllerId, FUniqueNetIdPtr userId, const FOnlineSessionSearchResult& inviteResult)
{
	GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::White, TEXT("Invite accepted"));
	if (!bWasSuccessful || !inviteResult.IsValid())
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Invite accepted, but result is invalid."));
		return;
	}
	currentlyJoining = true;
	pendingInviteResult = inviteResult;
	mySessionSystem= FName(TEXT("Steam"));
	IOnlineSubsystem* steamSubsystem = IOnlineSubsystem::Get(mySessionSystem);
	if (!steamSubsystem)
	{
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Red, TEXT("subsystem steam invalid."));
		return;
	}
	IOnlineSessionPtr sessionInterface = steamSubsystem->GetSessionInterface();
	if (!sessionInterface.IsValid())
	{
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Red, TEXT("sessionInterface is invalid."));
		return;
	}

	// Already hosting or in a session? Leave it first, then join. (on complete will continue joining)
	if (sessionInterface->GetNamedSession(NAME_GameSession) != nullptr)
	{
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Red, TEXT("Hosted session detected. Destroying..."));
		DestroySession();
	}else
	{
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::White, TEXT("No hosted session detected. Trying to join..."));
		JoinSession(pendingInviteResult);
	}
	return;
}

//STEAM UI

void UGGIWhosDriving::ShowSteamInviteUI()
{
	IOnlineSubsystem* steamSubsystem = IOnlineSubsystem::Get(FName(TEXT("Steam")));
	if (!steamSubsystem) {
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Red, TEXT("SUBSYSTEM INVALID"));
	}

	IOnlineExternalUIPtr externalUI = steamSubsystem->GetExternalUIInterface();
	if (externalUI.IsValid())
	{
		externalUI->ShowInviteUI(0, NAME_GameSession);
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Red, TEXT("UI INVALID"));
	}
}


/// Car data

void UGGIWhosDriving::SaveCarData(TArray<FGVehicleModuleState>& moduleStates, float currentHealth, float baseHealth){
	carData.moduleStates = moduleStates;
	carData.currentCarHealth = currentHealth;
	carData.baseCarHealth = baseHealth;
}

void UGGIWhosDriving::FetchCarData() {
	TObjectPtr<AGPlayerCar> carRef=Cast<AGPlayerCar>(UGameplayStatics::GetActorOfClass(GetWorld(), AGPlayerCar::StaticClass()));
	if (carRef)
	{
		SaveCarData(carRef->moduleStates, carRef->currentCarHealth, carRef->baseCarHealth);
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("FAILED TO FIND CAR IN GI")));
	}
}


FString UGGIWhosDriving::GetSteamNickname() const
{
	FString name="player";
	if (useSteam) {
		if (IOnlineSubsystem* steamSubsystem = IOnlineSubsystem::Get(FName(TEXT("Steam"))))
		{
			IOnlineIdentityPtr identity = steamSubsystem->GetIdentityInterface();
			if (identity.IsValid() && identity->GetLoginStatus(0) == ELoginStatus::LoggedIn)
			{
				const FString steamName = identity->GetPlayerNickname(0);
				if (!steamName.IsEmpty())
				{
					name = steamName;
				}
			}
		}
	}
	return name;
}


void UGGIWhosDriving::LeaveSession()
{
	currentlyLeavingSession = true;
	UWorld* World = GetWorld();
	if (!(World))
	{
		return;
	}
	if (World->GetNetMode() == NM_ListenServer)
	{
		// Host: tell every remote player to leave first
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			AGPlayerController* PC = Cast<AGPlayerController>(It->Get());
			if (PC && !PC->IsLocalController())
			{
				PC->LeaveRace();
			}
		}
		// Short delay so the RPCs are sent before the host's net driver shuts down
		FTimerHandle LeaveTimerHandle;
		World->GetTimerManager().SetTimer(LeaveTimerHandle, this, &UGGIWhosDriving::DestroySession, 0.5f, false);

	}else
	{
		DestroySession();
	}
}
