#pragma once

#include "CoreMinimal.h"

// How fast the player car went along the stretch of road it has just driven. The cars behind it take that as proof
// of how fast the road can be driven: the player car uses the whole width of the road, so it carries more speed
// through a bend than the middle line of the road suggests. Knows nothing about the world, only road distances.
class WHOS_DRIVING_API FGChaseTrail
{
public:
	// Where the player car is along the road, cm, and how fast it goes along it, cm/s. Call it every frame; calls that
	// repeat the same place change nothing. A jump along the road or a drive backwards starts the trail anew.
	void Record(float roadDistance, float speed, float roadLength, bool bClosedLoop);

	// Speed, cm/s, the player car had at roadDistance. Negative where it has not been lately, such as ahead of it.
	float GetSpeedAt(float roadDistance, float roadLength, bool bClosedLoop) const;

	void Reset();

	int32 Num() const
	{
		return samples.Num();
	}

private:
	struct FGChaseTrailSample
	{
		// Centimetres driven since the trail began.
		float travelled = 0.0f;
		float speed = 0.0f;
	};

	// Oldest first.
	TArray<FGChaseTrailSample> samples;

	// The player car now: place on the road, distance driven since the trail began, speed.
	float headDistance = 0.0f;
	float headTravelled = 0.0f;
	float headSpeed = 0.0f;
	bool bHasHead = false;
};
