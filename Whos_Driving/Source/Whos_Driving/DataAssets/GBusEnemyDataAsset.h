#pragma once

#include "CoreMinimal.h"
#include "AI/Bus/GBusTypes.h"
#include "GCommonEnemyDataAsset.h"
#include "GBusEnemyDataAsset.generated.h"

// Behaviour of BUS-IK, the minivan that pulls up beside the player car, opens its side door and shoots.
// Its shooting uses the "combat" fields of the common enemy; FireRate is the pause between two shots of a burst, seconds.
// Its driving uses the Chase profile, with the two values below put in.
UCLASS()
class WHOS_DRIVING_API UGBusEnemyDataAsset : public UGCommonEnemyDataAsset
{
	GENERATED_BODY()

public:
	UGBusEnemyDataAsset();

	// Centre-to-centre gap the bus keeps while it runs beside the player car. Used in place of Chase > Side Clearance.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus", meta = (ClampMin = "250", Units = "cm"))
	float ParallelDistance = 400.0f;

	// How long the bus shoots with its door open, counted from the moment the gun is out.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus", meta = (ClampMin = "0.5", Units = "s"))
	float AttackDuration = 6.0f;

	// How long the bus stays away from the player car, door shut, before it comes up again.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus", meta = (ClampMin = "0", Units = "s"))
	float CooldownDuration = 5.0f;

	// How much faster than the player car the bus goes while it catches up and pulls alongside. Used in place of Chase > Catch Up Speed.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bus", meta = (ClampMin = "100", Units = "cm/s"))
	float ApproachSpeed = 1350.0f;

	// The chase profile the bus drives with: Chase with ParallelDistance and ApproachSpeed put in.
	FGChaseProfile MakeChaseProfile() const;

	// The timing of its cycle. deployTime is how long the door and the turret take to come out, seconds.
	FGBusCycle MakeCycle(float deployTime) const;
};
