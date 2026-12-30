// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "GEnemyAim.h"
#include "GBoxComponent.generated.h"

/** Query volume linked to a registered vehicle module. */
UCLASS(ClassGroup = (Vehicle), meta = (BlueprintSpawnableComponent, DisplayName = "Vehicle Module Hitbox"))
class WHOS_DRIVING_API UGBoxComponent : public UBoxComponent
{
	GENERATED_BODY()
	
public:
	UGBoxComponent();

	// ID of the registered damage module, independent of this component's display name.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	FName moduleId = NAME_None;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	EGEnemyShotTarget AimGroup = EGEnemyShotTarget::Other;

protected:
	void OnRegister() override;
};
