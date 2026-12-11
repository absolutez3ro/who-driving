#pragma once

#include "CoreMinimal.h"
#include "AI/Bus/GBusBrain.h"
#include "AI/GAIControllerCommonCar.h"
#include "GAIControllerBus.generated.h"

class AGBusCar;

// Drives BUS-IK. The road following, the pack and the crashes are the chase driver's, as for the ramming cars; what the
// bus does next to the player car is decided by FGBusBrain. Its data asset has to be a UGBusEnemyDataAsset.
// While the brain says so, it shoots the way the common enemy does, one shot every FireRate seconds.
UCLASS()
class WHOS_DRIVING_API AGAIControllerBus : public AGAIControllerCommonCar
{
	GENERATED_BODY()

public:
	AGAIControllerBus();

	void Tick(float deltaSeconds) override;

	const FGBusBrain& GetBusBrain() const
	{
		return busBrain;
	}

protected:
	// The bus shoots in bursts from Tick, not on the common enemy's timer.
	void StartShootDelay() override;

	const FGChaseProfile& GetChaseProfile() const override;

private:
	void SetUpBus(const AGBusCar& bus);

	FGBusBrain busBrain;

	// The data asset's chase profile with the bus values put in.
	FGChaseProfile busProfile;
	bool bBusSetUp = false;

	// Seconds until the next shot of a burst.
	float shotDelay = 0.0f;
};
