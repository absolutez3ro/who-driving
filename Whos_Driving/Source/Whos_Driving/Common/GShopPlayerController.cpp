// Fill out your copyright notice in the Description page of Project Settings.


#include "Common/GShopPlayerController.h"
#include "Camera/CameraActor.h"
#include "EngineUtils.h"

void AGShopPlayerController::AutoManageActiveCameraTarget(AActor* suggestedTarget)
{
	// The garage camera auto-activates for player zero only. All local players need
	// the same authored view, including after a replicated pawn restart.
	if (IsLocalController())
	{
		for (TActorIterator<ACameraActor> camera(GetWorld()); camera; ++camera)
		{
			if (camera->GetAutoActivatePlayerIndex() == 0)
			{
				SetViewTarget(*camera);
				return;
			}
		}
	}
	Super::AutoManageActiveCameraTarget(suggestedTarget);
}

void AGShopPlayerController::BeginPlay()
{
	Super::BeginPlay();
	GS = GetWorld()->GetGameState<AGGSShop>();
	if (IsLocalController())
	{
		AutoManageActiveCameraTarget(GetViewTarget());
	}
}



void AGShopPlayerController::RequestRepair_Implementation(const FName& name)
{
	if (!GS) {
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NO GS")));
		return;
	}
	GS->RepairModule(name);
}
void AGShopPlayerController::RequestRepairAll_Implementation()
{
	if (!GS) {
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NO GS")));
		return;
	}
	GS->RepairAll();
}
void AGShopPlayerController::RequestLevelEnd_Implementation()
{
	if (!GS) {
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NO GS")));
		return;
	}
	GS->OnLevelEnd();
}
void AGShopPlayerController::RequestHpUpgrade_Implementation(const EGModuleType& type)
{
	if (!GS) {
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NO GS")));
		return;
	}
	GS->UpgradeModuleHp(type);
}
void AGShopPlayerController::RequestUpgradeMaxSpeed_Implementation()
{
	if (!GS) {
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NO GS")));
		return;
	}
	GS->UpgradeMaxSpeed();
}
void AGShopPlayerController::RequestUpgradeAcceleration_Implementation()
{
	if (!GS) {
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NO GS")));
		return;
	}
	GS->UpgradeAcceleration();
}

void AGShopPlayerController::RequestUpgradePistolDamage_Implementation()
{
	if (!GS) {
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NO GS")));
		return;
	}
	GS->UpgradePistolDamage();
}
void AGShopPlayerController::RequestUpgradeRifleMagazineCapacity_Implementation()
{
	if (!GS) {
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NO GS")));
		return;
	}
	GS->UpgradeRifleMagazineCapacity();
}
void AGShopPlayerController::RequestUpgradeRifleDamage_Implementation()
{
	if (!GS) {
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NO GS")));
		return;
	}
	GS->UpgradeRifleDamage();
}
void AGShopPlayerController::RequestUpgradePistolMagazineCapacity_Implementation()
{
	if (!GS) {
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NO GS")));
		return;
	}
	GS->UpgradePistolMagazineCapacity();
}