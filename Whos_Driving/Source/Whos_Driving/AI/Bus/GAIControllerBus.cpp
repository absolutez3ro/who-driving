#include "AI/Bus/GAIControllerBus.h"

#include "AI/Bus/GBusCar.h"
#include "GBusEnemyDataAsset.h"
#include "GPlayerCar.h"

DEFINE_LOG_CATEGORY_STATIC(LogBus, Log, All);

namespace
{
	// No burst is faster than this, whatever the data asset says.
	constexpr float busShortestShotInterval = 0.03f;

	// Shots made up for in one frame after a hitch.
	constexpr int32 busMostShotsPerFrame = 4;
}

AGAIControllerBus::AGAIControllerBus()
{
	chaseDriver.SetBrain(&busBrain);
}

void AGAIControllerBus::SetUpBus(const AGBusCar& bus)
{
	bBusSetUp = true;

	const UGBusEnemyDataAsset* busData = Cast<UGBusEnemyDataAsset>(commonCarData);
	if (!busData)
	{
		UE_LOG(LogBus, Error, TEXT("%s: the data asset of a bus controller has to be a GBusEnemyDataAsset; default values are used"), *GetName());
		busData = GetDefault<UGBusEnemyDataAsset>();
	}

	busProfile = busData->MakeChaseProfile();
	busBrain.SetCycle(busData->MakeCycle(bus.GetDeployTime()));
}

const FGChaseProfile& AGAIControllerBus::GetChaseProfile() const
{
	return bBusSetUp ? busProfile : Super::GetChaseProfile();
}

void AGAIControllerBus::StartShootDelay()
{
}

void AGAIControllerBus::Tick(float deltaSeconds)
{
	AGBusCar* bus = Cast<AGBusCar>(GetPawn());
	if (bus && !bBusSetUp && HasAuthority())
	{
		SetUpBus(*bus);
	}

	// Drives the car and, with it, the brain. Whenever the chase is off, the driver resets the brain and the gun goes in.
	Super::Tick(deltaSeconds);

	if (!bus || !HasAuthority())
	{
		return;
	}

	// On the player car's right side the bus has it on its left.
	const bool left = busBrain.GetAttackSide() > 0.0f;
	if (!busBrain.IsFiring() || !CanContinueShooting())
	{
		bus->SetGun(busBrain.IsGunOut() ? EGBusGunState::Deployed : EGBusGunState::Stowed, left, GetPlayerCarTarget());
		shotDelay = 0.0f;
		return;
	}

	const float interval = FMath::Max(commonCarData->FireRate, busShortestShotInterval);
	shotDelay -= deltaSeconds;
	for (int32 shot = 0; shot < busMostShotsPerFrame && shotDelay <= 0.0f; ++shot)
	{
		shotDelay += interval;
		const bool fired = FireShot();
		bus->SetGun(fired ? EGBusGunState::Firing : EGBusGunState::Deployed, left, GetPlayerCarTarget());
	}

	shotDelay = FMath::Max(shotDelay, 0.0f);
}
