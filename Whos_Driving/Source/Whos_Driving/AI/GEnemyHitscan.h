#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "GEnemyAim.h"

class AGPlayerCar;
class AGNewCommoncar;
class UBoxComponent;
class UGCommonEnemyDataAsset;

// One server shot. Aim probes and the final ray share exactly the same collision filter.
class FGEnemyHitscan
{
public:
	FGEnemyHitscan(AActor& shooter, const FVector& origin, const UGCommonEnemyDataAsset& settings);
	void AddTarget(UBoxComponent& box, FGEnemyAimRule rule);
	bool FindAim(FVector& point) const;
	bool Trace(const FVector& direction, FHitResult& hit) const;

	// A tutorial shot waits for its requested module and uses its scripted damage.
	static bool Fire(AGNewCommoncar& shooter, AGPlayerCar& car, const UGCommonEnemyDataAsset& settings,
		FName requiredModule = NAME_None, float scriptedDamage = 0.0f);

private:
	struct FTarget
	{
		UBoxComponent* Box;
		FGEnemyAimRule Rule;
	};

	void GatherTargets(AGPlayerCar& car, FName requiredModule);
	bool VisiblePoint(const UBoxComponent& box, FVector& point) const;

	UWorld* World;
	AGNewCommoncar* Weapon;
	FVector Origin;
	const UGCommonEnemyDataAsset& Settings;
	FCollisionQueryParams Query;
	TArray<FTarget, TInlineAllocator<16>> Targets;
};
