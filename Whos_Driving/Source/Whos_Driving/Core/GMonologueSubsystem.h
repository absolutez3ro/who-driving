// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "GMonologueSubsystem.generated.h"

class UGMonologueDataAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMessageChanged, FText, newMessage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMonologueFinished);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMonologueStarted);


/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGMonologueSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()
	
public:
	void Tick(float deltaTime) override;
	TStatId GetStatId() const override 
	{
		RETURN_QUICK_DECLARE_CYCLE_STAT(UGMonologueSubsystem, STATGROUP_Tickables);
	}
	bool IsTickable() const override 
	{
		return !IsTemplate();
	}
	
	UPROPERTY(BlueprintAssignable)
	FOnMessageChanged OnMessageChanged;

	UPROPERTY(BlueprintAssignable)
	FOnMonologueFinished OnMonologueFinished;

	UPROPERTY(BlueprintAssignable)
	FOnMonologueStarted OnMonologueStarted;

	UFUNCTION(BlueprintCallable)
	void StartMonologue(UGMonologueDataAsset* monologue);

	UFUNCTION(BlueprintCallable)
	void StopMonologue();

	UFUNCTION(BlueprintCallable)
	void NextMessage();

protected:
	TObjectPtr<UGMonologueDataAsset> currentMonologue;
	int32 currentMessageIndex = 0;
	void ShowMessage();
	float elapsedTime = 0.0f;
};
