// Fill out your copyright notice in the Description page of Project Settings.


#include "Core/GMonologueSubsystem.h"
#include "GMonologueDataAsset.h"

void UGMonologueSubsystem::Tick(float deltaTime)
{
	elapsedTime += GetWorld()->GetDeltaSeconds();
	if (currentMonologue != nullptr && currentMonologue->Messages.IsValidIndex(currentMessageIndex))
	{
		if (elapsedTime >= currentMonologue->Messages[currentMessageIndex].DisplayDurationSeconds)
		{
			elapsedTime = 0.0f;
			NextMessage();
		}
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

