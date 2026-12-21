// Fill out your copyright notice in the Description page of Project Settings.


#include "Core/GMonologueSubsystem.h"
#include "GMonologueDataAsset.h"

void UGMonologueSubsystem::Tick(float deltaTime)
{
	if (!currentMonologue || !currentMonologue->Messages.IsValidIndex(currentMessageIndex))
	{
		return;
	}

	elapsedTime += deltaTime;

	const FMonologueMessage& message = currentMonologue->Messages[currentMessageIndex];

	if (elapsedTime >= message.DisplayDurationSeconds)
	{
		NextMessage();
	}
}

void UGMonologueSubsystem::StartMonologue(UGMonologueDataAsset* monologue)
{
	if (!monologue || monologue->Messages.IsEmpty())
	{
		return;
	}

	currentMonologue = monologue;
	currentMessageIndex = 0;
	elapsedTime = 0.0f;
	OnMonologueStarted.Broadcast();
	ShowMessage();
}

void UGMonologueSubsystem::ShowMessage()
{
	if (!currentMonologue || !currentMonologue->Messages.IsValidIndex(currentMessageIndex))
	{
		StopMonologue();
		return;
	}
	elapsedTime = 0.0f;
	const FMonologueMessage& message = currentMonologue->Messages[currentMessageIndex];
	OnMessageChanged.Broadcast(message.Text);
}

void UGMonologueSubsystem::StopMonologue()
{
	currentMonologue = nullptr;
	currentMessageIndex = 0;
	elapsedTime = 0.0f;
	OnMonologueFinished.Broadcast();
}

void UGMonologueSubsystem::NextMessage()
{
	currentMessageIndex++;
	ShowMessage();
}

