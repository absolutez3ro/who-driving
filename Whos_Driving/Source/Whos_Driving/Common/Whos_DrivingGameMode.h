// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GVehicleMovementComponent.h"
#include "GPlayerCar.h"
#include "Whos_DrivingGameMode.generated.h"

class AGPlayerController;
class AGMovingFog;
UENUM(BlueprintType)
enum class EGRaceFailureReason : uint8
{
	None,
	VehicleDestroyed,
	AllPlayersKnockedOut,
	CollarExploded
};

/**
 *  Simple GameMode for a first person game
 */
UCLASS(abstract)
class AWhos_DrivingGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AWhos_DrivingGameMode();
	void BeginPlay() override;
	void HandleStartingNewPlayer_Implementation(APlayerController* newPlayer) override;

	void RegisterParticipant(AGPlayerController* pc);
	void UnregisterParticipant(AGPlayerController* pc);

	UFUNCTION(BlueprintCallable, Category = "Race")
	void ReportFailure(EGRaceFailureReason reason);

	UFUNCTION(BlueprintCallable, Category = "Race")
	void CheckAllPlayersKnockedOut();

	UFUNCTION(BlueprintCallable, Category = "Race")
	void CheckVehicleDestroyed();

	UFUNCTION(BlueprintCallable, Category = "Race")
	void CheckCollarExploded();

	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Car")
	TSubclassOf<AGPlayerCar> carClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fog")
	TSubclassOf<AGMovingFog> fogClass;
	UPROPERTY(EditDefaultsOnly, Category = "Travel")
	TSoftObjectPtr<UWorld> shopLevel;
	void OnLevelEnd();
	UFUNCTION()
	void OnRaceFinished(bool lastLevel);
	void RestartCurrentLevel();
protected:
	void Logout(AController* exitingController) override;

private:
	void SpawnCar();
	void SpawnPlayer(APlayerController* newPlayer);
	void SpawnFog();
	UPROPERTY()
	TSet<TWeakObjectPtr<AGPlayerController>> participants;

	bool bFailureAccepted = false;
	TObjectPtr<AGPlayerCar> car;
	TObjectPtr<AGMovingFog> fog;
};
