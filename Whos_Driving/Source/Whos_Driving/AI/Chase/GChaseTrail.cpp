#include "AI/Chase/GChaseTrail.h"

#include "Algo/BinarySearch.h"

namespace
{
	// Centimetres of road between two samples, and how much road the trail covers.
	constexpr float sampleSpacing = 300.0f;
	constexpr float trailLength = 40000.0f;

	// The player car was moved rather than driven when it covers this much road between two calls, or goes back this far.
	constexpr float jumpAhead = 5000.0f;
	constexpr float jumpBack = 1000.0f;

	// Centimetres along the road from one place to another; the short way round on a closed loop.
	float GetGap(float fromDistance, float toDistance, float roadLength, bool bClosedLoop)
	{
		const float gap = toDistance - fromDistance;
		if (bClosedLoop && FMath::Abs(gap) > roadLength * 0.5f)
		{
			return gap - FMath::Sign(gap) * roadLength;
		}

		return gap;
	}
}

void FGChaseTrail::Reset()
{
	*this = FGChaseTrail();
}

void FGChaseTrail::Record(float roadDistance, float speed, float roadLength, bool bClosedLoop)
{
	const float advance = bHasHead ? GetGap(headDistance, roadDistance, roadLength, bClosedLoop) : 0.0f;
	if (!bHasHead || advance > jumpAhead || advance < -jumpBack)
	{
		Reset();
		bHasHead = true;
		headDistance = roadDistance;
		headSpeed = speed;
		samples.Add({ 0.0f, speed });
		return;
	}

	if (advance <= 0.0f)
	{
		// Standing still, or the second call of a frame.
		return;
	}

	headDistance = roadDistance;
	headTravelled += advance;
	headSpeed = speed;

	if (headTravelled - samples.Last().travelled >= sampleSpacing)
	{
		samples.Add({ headTravelled, speed });

		int32 outdated = 0;
		while (outdated < samples.Num() - 1 && samples[outdated].travelled < headTravelled - trailLength)
		{
			++outdated;
		}

		if (outdated > 0)
		{
			samples.RemoveAt(0, outdated);
		}
	}
}

float FGChaseTrail::GetSpeedAt(float roadDistance, float roadLength, bool bClosedLoop) const
{
	if (!bHasHead)
	{
		return -1.0f;
	}

	// How far behind the player car that place is.
	const float behind = GetGap(roadDistance, headDistance, roadLength, bClosedLoop);
	const float travelled = headTravelled - behind;
	if (behind < 0.0f || travelled < samples[0].travelled)
	{
		return -1.0f;
	}

	// Between the newest sample and the player car itself.
	const FGChaseTrailSample& newest = samples.Last();
	if (travelled >= newest.travelled)
	{
		const float span = headTravelled - newest.travelled;
		return span > 1.0f ? FMath::Lerp(newest.speed, headSpeed, (travelled - newest.travelled) / span) : headSpeed;
	}

	// The first sample past that place; the one before it exists because of the checks above.
	const int32 next = Algo::UpperBoundBy(samples, travelled, &FGChaseTrailSample::travelled);
	const FGChaseTrailSample& before = samples[next - 1];
	const FGChaseTrailSample& after = samples[next];
	const float span = after.travelled - before.travelled;
	return span > 1.0f ? FMath::Lerp(before.speed, after.speed, (travelled - before.travelled) / span) : after.speed;
}
