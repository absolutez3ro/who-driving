// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Tutorial/GTutorialStep.h"
#include "GTutorialEnemyKillStep.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnEnemyKillStep)

class AGNewCommoncar;
/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API UGTutorialEnemyKillStep : public UGTutorialStep
{
	GENERATED_BODY()
	
public:
	void StartStep(AGTutorialManager* manager) override;
	void EndStep() override;
	FOnEnemyKillStep OnEnemyKillStep;
protected:
	UPROPERTY(EditAnywhere, Category = "Tutorial|Enemy")
	TSubclassOf<AGNewCommoncar> tutorialEnemyClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Enemy")
	FName tutorialModule;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Enemy")
	int32 tutorialEnemyShots = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Enemy")
	float tutorialEnemyDamage = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Enemy")
	float tutorialShotsInterval = 1.5f;

	TObjectPtr<AGNewCommoncar> tutorialEnemy;
	FTimerHandle enemyTimer;

private:
	UFUNCTION()
	void OnEnemyKill(int32 scrapPrice);
	void SpawnEnemy();
};
