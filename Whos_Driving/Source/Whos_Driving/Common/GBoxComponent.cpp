// Fill out your copyright notice in the Description page of Project Settings.


#include "GBoxComponent.h"

UGBoxComponent::UGBoxComponent()
{
	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_GameTraceChannel5, ECR_Block);
	SetCollisionResponseToChannel(ECC_GameTraceChannel6, ECR_Block);
	SetGenerateOverlapEvents(false);
}

void UGBoxComponent::OnRegister()
{
	Super::OnRegister();
	// Existing blueprints serialize the original interaction-only collision profile.
	SetCollisionResponseToChannel(ECC_GameTraceChannel6, ECR_Block);
}

