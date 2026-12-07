// Fill out your copyright notice in the Description page of Project Settings.


#include "GTutorialManager.h"
#include "GMonologueSubsystem.h"

// Sets default values
AGTutorialManager::AGTutorialManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AGTutorialManager::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->OnWorldBeginPlay.AddUObject(this, &AGTutorialManager::StartFirstMonologue);
}

void AGTutorialManager::StartFirstMonologue()
{
	if (UGMonologueSubsystem* monologueManager = GetGameInstance()->GetSubsystem<UGMonologueSubsystem>())
	{
		monologueManager->OnMonologueFinished.AddDynamic(this, &AGTutorialManager::HandleMonologueFinished);
		monologueManager->StartMonologue(Step1Monologue);
	}
}

void AGTutorialManager::HandleMonologueFinished()
{

}



