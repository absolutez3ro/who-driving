#pragma once

#include "CoreMinimal.h"
#include "AI/Chase/GChasePack.h"
#include "AI/Chase/GChaseTrail.h"
#include "Subsystems/WorldSubsystem.h"
#include "GChaseCoordinator.generated.h"

class AActor;

// The pack of cars chasing the player car in this world. Server only: the cars' controllers do not exist on clients.
UCLASS()
class WHOS_DRIVING_API UGChaseCoordinator : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// Called by every chasing car once per frame with where it is and what it is doing.
	FGChasePackSlot Report(const AActor& car, const FGChasePackReport& report, const FGChaseProfile& profile);

	// True when car is in the chase already or the chase can take one more car.
	bool HasRoom(const AActor& car) const;

	// See FGChasePack.
	float LimitSideways(const AActor& car, float wantedAcross, const FGChaseProfile& profile) const;
	FGChaseDodge SteerAround(const AActor& car, float wantedAcross, float playerSpeed, float leftEdge, float rightEdge,
		const FGChaseProfile& profile, bool bObstaclesOnly) const;
	float GetFollowingSpeedLimit(const AActor& car) const;
	bool IsSpotFree(const AActor& car, float lead, float across, float clearance) const;

	// Called by the chasing cars with where the player car is along the road and how fast it goes. See FGChaseTrail.
	void RecordPlayer(float roadDistance, float speed, float roadLength, bool bClosedLoop)
	{
		trail.Record(roadDistance, speed, roadLength, bClosedLoop);
	}

	const FGChaseTrail& GetPlayerTrail() const
	{
		return trail;
	}

protected:
	bool DoesSupportWorldType(const EWorldType::Type worldType) const override;

private:
	FGChasePack pack;
	FGChaseTrail trail;
};
