// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GVehicleModule.h"
#include "GVehicleWheelModule.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWheelChangeState, int32, wheelIndex, EGModuleState, newState);

/**
 * 
 */
UCLASS(BlueprintType, Blueprintable)
class WHOS_DRIVING_API UGVehicleWheelModule : public UGVehicleModule
{
	GENERATED_BODY()
	
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wheel")
	int32 wheelIndex = 0;
	UPROPERTY(BlueprintAssignable)
	FOnWheelChangeState OnWheelChangeState;

protected:
	void OnDestroyed() override;
	void OnStateChanged(EGModuleState oldState, EGModuleState newState);
};
